#!/usr/bin/env bash
# probe-camera.sh — Compile (if needed) and run obsbot-sdk-probe with resolved libdev.so
set -euo pipefail

SCRIPT_DIR=$(CDPATH= cd -- "$(dirname -- "$0")/.." && pwd)
cd "$SCRIPT_DIR"

# Locate SDK library and include paths
SDK_ROOT=""
for candidate in \
    "$SCRIPT_DIR/sdk/libdev_2.1.0.10" \
    "$SCRIPT_DIR/sdk-probe/libdev_2.1.0.10" \
    "$SCRIPT_DIR/sdk/libdev_v2.1.0_8" \
    "$SCRIPT_DIR/sdk"; do
    if [ -f "$candidate/linux/x86_64-release/libdev.so" ]; then
        SDK_ROOT="$candidate"
        break
    fi
done

if [ -z "$SDK_ROOT" ]; then
    echo "✖ Error: Could not locate libdev.so in sdk/ or sdk-probe/." >&2
    exit 2
fi

SDK_LIB="$SDK_ROOT/linux/x86_64-release"
PROBE_DIR="$SCRIPT_DIR/sdk-probe"
PROBE_BIN="$PROBE_DIR/obsbot-sdk-probe"

# Compile probe binary if missing or if main.cpp is newer
if [ ! -f "$PROBE_BIN" ] || [ "$PROBE_DIR/main.cpp" -nt "$PROBE_BIN" ]; then
    echo ">> Compiling sdk-probe..."
    make -C "$PROBE_DIR" SDK_ROOT="$SDK_ROOT" clean all >/dev/null
fi

echo ">> Probing OBSBOT camera hardware..."
export LD_LIBRARY_PATH="$SDK_LIB:${LD_LIBRARY_PATH:-}"

LOG_FILE="/tmp/obsbot-probe.log"
# Default to --wait-ms 5000 if not specified
ARGS=("$@")
if [[ ! " ${ARGS[*]:-} " =~ " --wait-ms " ]]; then
    ARGS=("--wait-ms" "5000" "${ARGS[@]}")
fi

set +e
"$PROBE_BIN" "${ARGS[@]}" > "$LOG_FILE" 2>&1
RC=$?
set -e

if [ "$RC" -eq 0 ]; then
    echo "✔ Probe successful! Device summary:"
    awk '/Found [0-9]+ OBSBOT device/{p=1} p{print} /Tiny 3 detected:/{p=0}' "$LOG_FILE"
    exit 0
else
    echo "✖ Probe completed with rc=$RC. Log output:" >&2
    cat "$LOG_FILE" >&2
    exit "$RC"
fi
