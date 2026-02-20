import os
import sys

import pymongo
import yaml
from bs4 import BeautifulSoup
from tqdm import tqdm


def load_config(path):
    with open(path, "r") as f:
        return yaml.safe_load(f)


def extract_text_from_html(raw_html, source_name):
    soup = BeautifulSoup(raw_html, "lxml")

    for tag in soup(["script", "style", "nav", "footer", "header", "noscript", "iframe"]):
        tag.decompose()

    title = ""
    title_tag = soup.find("title")
    if title_tag:
        title = title_tag.get_text(strip=True)

    if source_name == "semantic_scholar":
        main = soup.find("div", {"class": "fresh-paper-detail-page__header"})
        if not main:
            main = soup.find("main")
        if not main:
            main = soup
        text = main.get_text(separator=" ", strip=True)
    elif source_name == "arxiv":
        abstract_tag = soup.find("blockquote", {"class": "abstract"})
        meta_tags = soup.find_all("div", {"class": "metatable"})
        parts = []
        if abstract_tag:
            parts.append(abstract_tag.get_text(separator=" ", strip=True))
        for m in meta_tags:
            parts.append(m.get_text(separator=" ", strip=True))
        content = soup.find("div", {"id": "content"})
        if content:
            parts.append(content.get_text(separator=" ", strip=True))
        text = " ".join(parts) if parts else soup.get_text(separator=" ", strip=True)
    else:
        text = soup.get_text(separator=" ", strip=True)

    return title, text


def main(config_path, output_dir):
    cfg = load_config(config_path)
    client = pymongo.MongoClient(cfg["db"]["host"], cfg["db"]["port"])
    db = client[cfg["db"]["name"]]
    collection = db[cfg["db"]["collection"]]

    os.makedirs(output_dir, exist_ok=True)

    total_docs = collection.count_documents({})
    print(f"Total documents in DB: {total_docs}")

    total_raw_bytes = 0
    total_text_bytes = 0
    doc_count = 0

    cursor = collection.find({}, {"url": 1, "raw_html": 1, "source_name": 1})
    pbar = tqdm(cursor, total=total_docs, desc="Extracting text", unit="doc")

    for doc in pbar:
        raw_html = doc.get("raw_html", "")
        source = doc.get("source_name", "unknown")
        url = doc.get("url", "")

        total_raw_bytes += len(raw_html.encode("utf-8"))

        title, text = extract_text_from_html(raw_html, source)
        if not text.strip():
            continue

        text_bytes = len(text.encode("utf-8"))
        total_text_bytes += text_bytes

        out_path = os.path.join(output_dir, f"{doc_count:06d}.txt")
        with open(out_path, "w", encoding="utf-8") as f:
            f.write(f"{title}\n")
            f.write(f"{url}\n")
            f.write(text)

        doc_count += 1
        pbar.set_postfix(extracted=doc_count)

    pbar.close()

    print(f"\n=== Corpus Statistics ===")
    print(f"Total raw HTML size:    {total_raw_bytes / (1024*1024):.2f} MB")
    print(f"Total documents:        {total_docs}")
    print(f"Extracted documents:    {doc_count}")
    print(f"Total text size:        {total_text_bytes / (1024*1024):.2f} MB")
    if doc_count > 0:
        print(f"Avg raw doc size:       {total_raw_bytes / total_docs / 1024:.2f} KB")
        print(f"Avg text per doc:       {total_text_bytes / doc_count / 1024:.2f} KB")


if __name__ == "__main__":
    if len(sys.argv) != 3:
        print(f"Usage: {sys.argv[0]} <config.yaml> <output_dir>")
        sys.exit(1)
    main(sys.argv[1], sys.argv[2])
