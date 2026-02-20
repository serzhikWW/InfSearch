import argparse
import os
import subprocess

from fastapi import FastAPI, Request, Query
from fastapi.responses import HTMLResponse
from fastapi.templating import Jinja2Templates
import uvicorn

app = FastAPI(title="IR Search Engine")

TEMPLATES_DIR = os.path.join(os.path.dirname(__file__), "templates")
templates = Jinja2Templates(directory=TEMPLATES_DIR)

INDEX_PATH = ""
SEARCH_BIN = ""


def run_search(query, limit=50, offset=0):
    proc = subprocess.run(
        [SEARCH_BIN, INDEX_PATH, "--limit", str(limit), "--offset", str(offset)],
        input=query + "\n",
        capture_output=True,
        text=True,
        timeout=30,
    )
    lines = proc.stdout.strip().split("\n")
    results = []
    total = 0

    for line in lines:
        if line.startswith("RESULTS:"):
            parts = line.split()
            if len(parts) >= 2:
                total = int(parts[1])
        elif line.startswith("QUERY:") or line == "":
            continue
        elif "\t" in line:
            parts = line.split("\t", 1)
            title = parts[0] if parts[0] else "(no title)"
            url = parts[1] if len(parts) > 1 else ""
            results.append({"title": title, "url": url})

    return results, total


@app.get("/", response_class=HTMLResponse)
async def index_page(request: Request):
    return templates.TemplateResponse("index.html", {"request": request})


@app.get("/search", response_class=HTMLResponse)
async def search_page(
    request: Request,
    q: str = Query(""),
    page: int = Query(1, ge=1),
):
    per_page = 50
    if not q.strip():
        return templates.TemplateResponse("index.html", {"request": request})

    offset = (page - 1) * per_page
    results, total = run_search(q, limit=per_page, offset=offset)

    has_next = (offset + per_page) < total
    has_prev = page > 1

    return templates.TemplateResponse("results.html", {
        "request": request,
        "query": q,
        "results": results,
        "total": total,
        "page": page,
        "per_page": per_page,
        "has_next": has_next,
        "has_prev": has_prev,
    })


def main():
    global INDEX_PATH, SEARCH_BIN

    parser = argparse.ArgumentParser(description="IR Search Web Server")
    parser.add_argument("--index", required=True, help="Path to .sidx index file")
    parser.add_argument("--port", type=int, default=8080)
    parser.add_argument("--search-bin", default="./cpp/search", help="Path to search binary")
    args = parser.parse_args()

    INDEX_PATH = os.path.abspath(args.index)
    SEARCH_BIN = os.path.abspath(args.search_bin)

    if not os.path.exists(INDEX_PATH):
        print(f"Index file not found: {INDEX_PATH}")
        return
    if not os.path.exists(SEARCH_BIN):
        print(f"Search binary not found: {SEARCH_BIN}")
        return

    print(f"Starting server on http://localhost:{args.port}")
    print(f"Index: {INDEX_PATH}")
    print(f"Search binary: {SEARCH_BIN}")
    uvicorn.run(app, host="0.0.0.0", port=args.port)


if __name__ == "__main__":
    main()
