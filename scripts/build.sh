#!/bin/bash
set -e

SCRIPT_DIR="$(cd "$(dirname "$0")" && pwd)"
PROJECT_DIR="$(dirname "$SCRIPT_DIR")"

PYTHON="python3"
if [ -x /Library/Developer/CommandLineTools/usr/bin/python3 ]; then
    PYTHON="/Library/Developer/CommandLineTools/usr/bin/python3"
fi

echo "=== Installing Python dependencies ==="
$PYTHON -m pip install -r "$PROJECT_DIR/requirements.txt"

echo "=== Compiling C++ components ==="
cd "$PROJECT_DIR/cpp"
make clean
make all

echo "=== Build complete ==="
echo "Binaries: cpp/tokenizer, cpp/stemmer, cpp/indexer, cpp/search"
echo "Python: $PYTHON"
