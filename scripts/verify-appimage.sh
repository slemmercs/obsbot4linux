#!/usr/bin/env bash
# verify-appimage.sh — Headless sanity check for OBSBOT4Linux AppImage.
set -euo pipefail

SCRIPT_DIR=$(CDPATH= cd -- "$(dirname -- "$0")/.." && pwd)
cd "$SCRIPT_DIR"

APPIMAGE="${1:-}"

if [ -z "$APPIMAGE" ]; then
    # Auto-detect newest AppImage in dist/test or dist/stable
    APPIMAGE=$(find dist/test dist/stable -name "*.AppImage" -type f -printf '%T@ %p\n' 2>/dev/null | sort -nr | head -n1 | awk '{print $2}' || true)
fi

if [ -z "$APPIMAGE" ] || [ ! -f "$APPIMAGE" ]; then
    echo "✖ Error: No AppImage found to verify." >&2
    echo "Usage: $0 [path/to/OBSBOT4Linux.AppImage]" >&2
    exit 1
fi

chmod +x "$APPIMAGE"

LOG_FILE="/tmp/obsbot-verify.log"
echo ">> Verifying AppImage: $APPIMAGE"

export APPIMAGE_EXTRACT_AND_RUN=1
export QT_QPA_PLATFORM=offscreen

set +e
"$APPIMAGE" --self-test --wait-ms 2000 > "$LOG_FILE" 2>&1
RC=$?
set -e

if [ "$RC" -eq 0 ]; then
    echo "✔ AppImage verification PASSED (rc=0: camera detected and operational)"
    exit 0
elif [ "$RC" -eq 3 ]; then
    echo "✔ AppImage verification PASSED (rc=3: cleanly initialized, no camera connected)"
    exit 0
elif [ "$RC" -eq 2 ]; then
    echo "✖ AppImage verification FAILED (rc=2: application self-test failed)" >&2
    tail -n 25 "$LOG_FILE" >&2
    exit 1
else
    echo "✖ AppImage verification CRASHED or failed with rc=$RC" >&2
    tail -n 35 "$LOG_FILE" >&2
    exit 1
fi
