#!/usr/bin/env bash
# test-and-promote.sh — Gated promotion of test AppImage to stable release.
# Requires passing unit tests and a successful headless AppImage smoke check.
set -euo pipefail

SCRIPT_DIR=$(CDPATH= cd -- "$(dirname -- "$0")/.." && pwd)
cd "$SCRIPT_DIR"

echo "=== Step 1/3: Running Unit Tests ==="
./scripts/run-tests.sh

echo "=== Step 2/3: Verifying Test AppImage ==="
TEST_APPIMAGE="$SCRIPT_DIR/dist/test/OBSBOT4Linux-test.AppImage"
if [ ! -f "$TEST_APPIMAGE" ]; then
    # Try finding any test AppImage in dist/test
    TEST_APPIMAGE=$(find dist/test -name "OBSBOT4Linux-test*.AppImage" -type f -printf '%T@ %p\n' 2>/dev/null | sort -nr | head -n1 | awk '{print $2}' || true)
fi

if [ -z "$TEST_APPIMAGE" ] || [ ! -f "$TEST_APPIMAGE" ]; then
    echo "✖ Error: No test AppImage found in dist/test/" >&2
    echo "  Run ./build-in-docker.sh first before promoting." >&2
    exit 1
fi

./scripts/verify-appimage.sh "$TEST_APPIMAGE"

echo "=== Step 3/3: Promoting to Stable ==="
./promote-to-stable.sh

echo "✔ Release promotion completed successfully!"
