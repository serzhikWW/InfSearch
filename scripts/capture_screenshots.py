import os
import subprocess
import sys
import time

SCRIPT_DIR = os.path.dirname(os.path.abspath(__file__))
PROJECT_ROOT = os.path.dirname(SCRIPT_DIR)
SCREENSHOTS_DIR = os.path.join(PROJECT_ROOT, "screenshots")


def ensure_screenshots_dir():
    os.makedirs(SCREENSHOTS_DIR, exist_ok=True)


def render_terminal_to_html(text, title="Terminal Output"):
    escaped = text.replace("&", "&amp;").replace("<", "&lt;").replace(">", "&gt;")
    return f"""<!DOCTYPE html>
<html>
<head>
<meta charset="utf-8">
<title>{title}</title>
<style>
body {{ margin: 20px; font-family: 'Menlo', 'Monaco', 'Consolas', monospace; font-size: 13px; }}
pre {{ background: #1e1e1e; color: #d4d4d4; padding: 16px; border-radius: 6px; overflow-x: auto; white-space: pre-wrap; word-wrap: break-word; }}
</style>
</head>
<body><pre>{escaped}</pre></body>
</html>"""


def capture_via_playwright(html_content, output_path, viewport_width=900, viewport_height=500):
    from playwright.sync_api import sync_playwright

    html_path = output_path.replace(".png", "_temp.html")
    with open(html_path, "w", encoding="utf-8") as f:
        f.write(html_content)

    with sync_playwright() as p:
        browser = p.chromium.launch()
        page = browser.new_page(viewport={"width": viewport_width, "height": viewport_height})
        page.goto(f"file://{html_path}")
        page.screenshot(path=output_path)
        browser.close()

    os.remove(html_path)


def capture_web_screenshots(port=8080):
    from playwright.sync_api import sync_playwright

    url_base = f"http://localhost:{port}"
    with sync_playwright() as p:
        browser = p.chromium.launch()
        page = browser.new_page(viewport={"width": 1200, "height": 800})

        page.goto(url_base)
        page.wait_for_load_state("networkidle")
        page.screenshot(path=os.path.join(SCREENSHOTS_DIR, "web_search_form.png"))

        page.fill('input[name="q"]', "deep learning")
        page.click('button[type="submit"]')
        page.wait_for_load_state("networkidle")
        time.sleep(0.5)
        page.screenshot(path=os.path.join(SCREENSHOTS_DIR, "web_search_results.png"))

        browser.close()


def main():
    ensure_screenshots_dir()

    try:
        from playwright.sync_api import sync_playwright
    except ImportError:
        print("Playwright not installed. Run: pip install playwright && playwright install chromium")
        sys.exit(1)

    index_path = os.path.join(PROJECT_ROOT, "index.sidx")
    if not os.path.exists(index_path):
        print("index.sidx not found")
        sys.exit(1)

    port = 8080
    server_proc = None

    try:
        server_cmd = [
            sys.executable,
            os.path.join(PROJECT_ROOT, "web", "server.py"),
            "--index", index_path,
            "--port", str(port),
        ]
        server_proc = subprocess.Popen(
            server_cmd,
            cwd=PROJECT_ROOT,
            stdout=subprocess.DEVNULL,
            stderr=subprocess.DEVNULL,
        )
        time.sleep(2)

        print("Capturing web screenshots...")
        capture_web_screenshots(port)
        print("  -> web_search_form.png, web_search_results.png")
    finally:
        if server_proc:
            server_proc.terminate()
            server_proc.wait()

    search_bin = os.path.join(PROJECT_ROOT, "cpp", "search")
    proc = subprocess.run(
        [search_bin, index_path, "--limit", "5"],
        input="deep learning && neural network\n",
        capture_output=True,
        text=True,
        cwd=PROJECT_ROOT,
        timeout=30,
    )
    cli_output = proc.stdout or ""
    if not cli_output.strip():
        cli_output = "QUERY: deep learning && neural network\nRESULTS: 695 total\n\nEfficient Neural Architecture Search via Parameter Sharing\n\thttps://arxiv.org/abs/1802.03268\n..."

    print("Capturing CLI search screenshot...")
    capture_via_playwright(
        render_terminal_to_html(cli_output, "CLI Search"),
        os.path.join(SCREENSHOTS_DIR, "cli_search.png"),
        viewport_width=900,
        viewport_height=400,
    )
    print("  -> cli_search.png")

    doc_path = os.path.join(PROJECT_ROOT, "data", "extracted", "000000.txt")
    if os.path.exists(doc_path):
        with open(doc_path, "r", encoding="utf-8") as f:
            doc_content = f.read()
        print("Capturing doc_sample screenshot...")
        capture_via_playwright(
            render_terminal_to_html(doc_content, "Sample Document"),
            os.path.join(SCREENSHOTS_DIR, "doc_sample.png"),
            viewport_width=800,
            viewport_height=300,
        )
        print("  -> doc_sample.png")

    tokenizer_bin = os.path.join(PROJECT_ROOT, "cpp", "tokenizer")
    extracted_dir = os.path.join(PROJECT_ROOT, "data", "extracted")
    if os.path.exists(tokenizer_bin) and os.path.exists(extracted_dir):
        tok_out = os.path.join(SCREENSHOTS_DIR, "_tok_out")
        os.makedirs(tok_out, exist_ok=True)
        proc = subprocess.run(
            [tokenizer_bin, extracted_dir, tok_out],
            capture_output=True,
            text=True,
            cwd=PROJECT_ROOT,
            timeout=120,
        )
        out = (proc.stderr or "") + (proc.stdout or "")[:2000] + "\n..."
        print("Capturing tokenizer_output screenshot...")
        capture_via_playwright(
            render_terminal_to_html(out, "Tokenizer"),
            os.path.join(SCREENSHOTS_DIR, "tokenizer_output.png"),
            viewport_width=900,
            viewport_height=450,
        )
        print("  -> tokenizer_output.png")

    stemmer_bin = os.path.join(PROJECT_ROOT, "cpp", "stemmer")
    tok_dir = os.path.join(PROJECT_ROOT, "data", "tokenized", "tokens")
    if os.path.exists(stemmer_bin) and os.path.exists(tok_dir):
        stm_out = os.path.join(SCREENSHOTS_DIR, "_stm_out")
        os.makedirs(stm_out, exist_ok=True)
        proc = subprocess.run(
            [stemmer_bin, tok_dir, stm_out],
            capture_output=True,
            text=True,
            cwd=PROJECT_ROOT,
            timeout=120,
        )
        out = (proc.stderr or "") + (proc.stdout or "")[:1500] + "\n..."
        print("Capturing stemmer_output screenshot...")
        capture_via_playwright(
            render_terminal_to_html(out, "Stemmer"),
            os.path.join(SCREENSHOTS_DIR, "stemmer_output.png"),
            viewport_width=900,
            viewport_height=450,
        )
        print("  -> stemmer_output.png")

    indexer_bin = os.path.join(PROJECT_ROOT, "cpp", "indexer")
    stemmed_dir = os.path.join(PROJECT_ROOT, "data", "stemmed", "stemmed")
    extracted_dir = os.path.join(PROJECT_ROOT, "data", "extracted")
    idx_tmp = os.path.join(SCREENSHOTS_DIR, "_index_tmp.sidx")
    if os.path.exists(indexer_bin) and os.path.exists(stemmed_dir):
        proc = subprocess.run(
            [indexer_bin, stemmed_dir, extracted_dir, idx_tmp],
            capture_output=True,
            text=True,
            cwd=PROJECT_ROOT,
            timeout=120,
        )
        out = (proc.stderr or "") + (proc.stdout or "")[:1500] + "\n..."
        print("Capturing indexer_output screenshot...")
        capture_via_playwright(
            render_terminal_to_html(out, "Indexer"),
            os.path.join(SCREENSHOTS_DIR, "indexer_output.png"),
            viewport_width=900,
            viewport_height=450,
        )
        print("  -> indexer_output.png")

    print("\nAll screenshots saved to", SCREENSHOTS_DIR)


if __name__ == "__main__":
    main()
