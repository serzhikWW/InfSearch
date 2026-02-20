import json
import re
import sys
import time

import httpx
import pymongo
import yaml
from tqdm import tqdm


def load_config(path):
    with open(path, "r") as f:
        return yaml.safe_load(f)


def extract_paper_id(url):
    match = re.search(r'/paper/[^/]+/([a-f0-9]+)$', url)
    return match.group(1) if match else None


def main(config_path):
    cfg = load_config(config_path)
    client = pymongo.MongoClient(cfg["db"]["host"], cfg["db"]["port"])
    col = client[cfg["db"]["name"]][cfg["db"]["collection"]]

    ss_docs = list(col.find(
        {"source_name": "semantic_scholar", "raw_html": ""},
        {"_id": 1, "url": 1}
    ))
    print(f"Found {len(ss_docs)} SS docs with empty HTML")

    url_to_id = {}
    id_to_doc = {}
    for doc in ss_docs:
        pid = extract_paper_id(doc["url"])
        if pid:
            url_to_id[doc["url"]] = pid
            id_to_doc[pid] = doc

    paper_ids = list(url_to_id.values())
    print(f"Extracted {len(paper_ids)} paper IDs")

    api_url = "https://api.semanticscholar.org/graph/v1/paper/batch"
    fields = "title,abstract,year,venue,authors,externalIds,citationCount"
    batch_size = 500
    updated = 0
    skipped = 0

    pbar = tqdm(total=len(paper_ids), desc="Fetching SS metadata", unit="paper")

    for start in range(0, len(paper_ids), batch_size):
        batch = paper_ids[start:start + batch_size]

        for attempt in range(3):
            try:
                resp = httpx.post(
                    api_url,
                    params={"fields": fields},
                    json={"ids": batch},
                    timeout=60,
                )
                if resp.status_code == 429:
                    wait = 10 * (attempt + 1)
                    tqdm.write(f"  Rate limited, waiting {wait}s...")
                    time.sleep(wait)
                    continue
                resp.raise_for_status()
                break
            except Exception as e:
                if attempt == 2:
                    tqdm.write(f"  Failed batch at {start}: {e}")
                time.sleep(5)
        else:
            pbar.update(len(batch))
            continue

        results = resp.json()

        for i, paper in enumerate(results):
            pid = batch[i]
            if paper is None:
                skipped += 1
                pbar.update(1)
                continue

            title = paper.get("title", "") or ""
            abstract = paper.get("abstract", "") or ""
            year = paper.get("year", "")
            venue = paper.get("venue", "") or ""
            authors = ", ".join(a.get("name", "") for a in (paper.get("authors") or []))
            citations = paper.get("citationCount", 0)

            html_content = f"""<html><head><title>{title}</title></head><body>
<h1>{title}</h1>
<p class="authors">{authors}</p>
<p class="venue">{venue} {year}</p>
<p class="citations">Citations: {citations}</p>
<div class="abstract">{abstract}</div>
</body></html>"""

            doc_entry = id_to_doc.get(pid)
            if doc_entry and (title or abstract):
                col.update_one(
                    {"_id": doc_entry["_id"]},
                    {"$set": {
                        "raw_html": html_content,
                        "crawled_at": int(time.time()),
                    }}
                )
                updated += 1
            else:
                skipped += 1

            pbar.update(1)

        pbar.set_postfix(updated=updated, skipped=skipped)
        time.sleep(1.0)

    pbar.close()
    print(f"\nUpdated: {updated}, Skipped: {skipped}")

    total_empty = col.count_documents({"source_name": "semantic_scholar", "raw_html": ""})
    print(f"Remaining empty SS docs: {total_empty}")


if __name__ == "__main__":
    if len(sys.argv) != 2:
        print(f"Usage: {sys.argv[0]} <config.yaml>")
        sys.exit(1)
    main(sys.argv[1])
