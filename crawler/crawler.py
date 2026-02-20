import asyncio
import hashlib
import re
import sys
import time
import xml.etree.ElementTree as ET

import httpx
import pymongo
import yaml
from tqdm import tqdm


def load_config(path):
    with open(path, "r") as f:
        return yaml.safe_load(f)


def get_mongo_collection(cfg):
    client = pymongo.MongoClient(cfg["db"]["host"], cfg["db"]["port"])
    db = client[cfg["db"]["name"]]
    col = db[cfg["db"]["collection"]]
    col.create_index("url", unique=True)
    return col


async def fetch_xml(client, url, retries=3):
    for attempt in range(retries):
        try:
            resp = await client.get(url, timeout=120)
            resp.raise_for_status()
            return resp.text
        except Exception as e:
            if attempt == retries - 1:
                raise
            await asyncio.sleep(2 ** attempt)


async def discover_semantic_scholar_urls(client, sitemap_url, max_docs):
    print(f"[SS] Fetching sitemap index: {sitemap_url}")
    xml_text = await fetch_xml(client, sitemap_url)
    root = ET.fromstring(xml_text)
    ns = {"s": "http://www.sitemaps.org/schemas/sitemap/0.9"}

    sub_sitemaps = []
    for tag in root.findall("s:sitemap", ns):
        loc = tag.find("s:loc", ns)
        if loc is not None and loc.text:
            sub_sitemaps.append(loc.text.strip())

    print(f"[SS] Found {len(sub_sitemaps)} sub-sitemaps, will parse until we have {max_docs} URLs")

    collected = []
    pbar = tqdm(total=max_docs, desc="SS sitemap URLs", unit="url")
    for sub_url in sub_sitemaps:
        if len(collected) >= max_docs:
            break
        try:
            sub_xml = await fetch_xml(client, sub_url)
            sub_root = ET.fromstring(sub_xml)
            for url_tag in sub_root.findall("s:url", ns):
                loc = url_tag.find("s:loc", ns)
                if loc is not None and loc.text:
                    page_url = loc.text.strip()
                    if "/paper/" in page_url:
                        collected.append(page_url)
                        pbar.update(1)
                        if len(collected) >= max_docs:
                            break
        except Exception as e:
            tqdm.write(f"  [SS] Warning on {sub_url}: {e}")
        await asyncio.sleep(0.3)

    pbar.close()
    collected = collected[:max_docs]
    print(f"[SS] Collected {len(collected)} paper URLs")
    return collected


async def discover_arxiv_urls(client, list_base, categories, max_docs):
    collected_set = set()
    collected = []

    api_base = "https://export.arxiv.org/api/query"
    batch_size = 2000

    for cat in categories:
        if len(collected) >= max_docs:
            break

        per_cat = (max_docs - len(collected))
        print(f"[arXiv] Querying API for {cat}, need {per_cat} more")

        start = 0
        pbar = tqdm(total=per_cat, desc=f"arXiv {cat} URLs", unit="url")

        while len(collected) < max_docs:
            url = (f"{api_base}?search_query=cat:{cat}"
                   f"&start={start}&max_results={batch_size}"
                   f"&sortBy=submittedDate&sortOrder=descending")
            try:
                resp = await client.get(url, timeout=120, follow_redirects=True)
                resp.raise_for_status()
                xml_text = resp.text

                ids = re.findall(
                    r'<id>http://arxiv\.org/abs/([^<]+)</id>', xml_text
                )
                if not ids:
                    break

                new_in_batch = 0
                for pid in ids:
                    clean_pid = re.sub(r'v\d+$', '', pid)
                    abs_url = f"https://arxiv.org/abs/{clean_pid}"
                    if abs_url not in collected_set:
                        collected_set.add(abs_url)
                        collected.append(abs_url)
                        new_in_batch += 1
                        pbar.update(1)

                if new_in_batch == 0:
                    break
                start += batch_size

            except Exception as e:
                tqdm.write(f"  [arXiv] API error at start={start}: {e}")
                break

            await asyncio.sleep(3.0)

        pbar.close()

    collected = collected[:max_docs]
    print(f"[arXiv] Collected {len(collected)} paper URLs")
    return collected


async def download_one(client, url, semaphore, delay):
    async with semaphore:
        await asyncio.sleep(delay)
        for attempt in range(3):
            try:
                resp = await client.get(url, timeout=30, follow_redirects=True)
                if resp.status_code == 429:
                    wait = 10 * (attempt + 1)
                    await asyncio.sleep(wait)
                    continue
                resp.raise_for_status()
                html = resp.text
                content_hash = hashlib.md5(html.encode("utf-8")).hexdigest()
                return url, html, content_hash
            except Exception:
                if attempt < 2:
                    await asyncio.sleep(2 ** attempt)
        return None


async def download_batch(client, urls, source_name, collection, delay, concurrency):
    existing = set()
    for doc in collection.find({"source_name": source_name}, {"url": 1}):
        existing.add(doc["url"])

    to_download = [u for u in urls if u not in existing]
    print(f"[{source_name}] {len(urls)} total, {len(existing)} already in DB, "
          f"{len(to_download)} to download")

    if not to_download:
        return

    semaphore = asyncio.Semaphore(concurrency)
    saved = 0
    failed = 0
    batch_size = 200

    pbar = tqdm(total=len(to_download), desc=f"Downloading {source_name}", unit="page")

    for start in range(0, len(to_download), batch_size):
        batch = to_download[start : start + batch_size]
        tasks = [download_one(client, u, semaphore, delay) for u in batch]
        results = await asyncio.gather(*tasks)

        docs_to_insert = []
        for result in results:
            if result is not None:
                page_url, html, content_hash = result
                docs_to_insert.append({
                    "url": page_url,
                    "raw_html": html,
                    "source_name": source_name,
                    "crawled_at": int(time.time()),
                    "content_hash": content_hash,
                })
            else:
                failed += 1
            pbar.update(1)

        for doc in docs_to_insert:
            try:
                collection.update_one(
                    {"url": doc["url"]},
                    {"$set": doc},
                    upsert=True,
                )
                saved += 1
            except pymongo.errors.DuplicateKeyError:
                pass

        pbar.set_postfix(saved=saved, failed=failed)

    pbar.close()
    print(f"[{source_name}] Saved {saved}, failed {failed}")


async def main(config_path):
    cfg = load_config(config_path)
    collection = get_mongo_collection(cfg)

    delay = cfg["logic"]["delay"]
    concurrency = cfg["logic"]["concurrency"]
    user_agent = cfg["logic"]["user_agent"]

    headers = {"User-Agent": user_agent}

    async with httpx.AsyncClient(
        headers=headers,
        http2=True,
        limits=httpx.Limits(max_connections=concurrency + 5, max_keepalive_connections=concurrency),
    ) as client:
        for source in cfg["sources"]:
            name = source["name"]
            max_docs = source["max_docs"]

            already = collection.count_documents({"source_name": name})
            if already >= max_docs:
                print(f"[{name}] Already have {already} docs (target {max_docs}), skipping")
                continue

            remaining = max_docs - already
            print(f"[{name}] Have {already}, need {remaining} more")

            if name == "semantic_scholar":
                urls = await discover_semantic_scholar_urls(
                    client, source["sitemap_url"], remaining
                )
            elif name == "arxiv":
                urls = await discover_arxiv_urls(
                    client, source["list_base"], source["categories"], remaining
                )
            else:
                print(f"Unknown source: {name}, skipping")
                continue

            await download_batch(client, urls, name, collection, delay, concurrency)

    total = collection.count_documents({})
    print(f"\n=== Corpus stats ===")
    print(f"Total documents in DB: {total}")
    for source in cfg["sources"]:
        cnt = collection.count_documents({"source_name": source["name"]})
        print(f"  {source['name']}: {cnt}")


if __name__ == "__main__":
    if len(sys.argv) != 2:
        print(f"Usage: {sys.argv[0]} <config.yaml>")
        sys.exit(1)
    asyncio.run(main(sys.argv[1]))
