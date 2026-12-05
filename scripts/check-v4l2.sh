#!/usr/bin/env bash
# check-v4l2.sh — Audit V4L2 devices and v4l2loopback virtual camera readiness.
set -euo pipefail

SYS_V4L="/sys/class/video4linux"

echo "=== V4L2 Subsystem Audit ==="

if [ ! -d "$SYS_V4L" ]; then
    echo "✖ Error: /sys/class/video4linux not found (no V4L2 support in kernel)" >&2
    exit 2
fi

PHYSICAL_NODES=()
VIRTUAL_NODES=()

for dev in "$SYS_V4L"/video*; do
    [ -d "$dev" ] || continue
    NODE_NAME=$(basename "$dev")
    CARD_NAME=$(cat "$dev/name" 2>/dev/null || echo "Unknown")

    if echo "$CARD_NAME" | grep -iq "OBSBOT"; then
        if echo "$CARD_NAME" | grep -iq "Virtual"; then
            VIRTUAL_NODES+=("/dev/$NODE_NAME ($CARD_NAME)")
        else
            PHYSICAL_NODES+=("/dev/$NODE_NAME ($CARD_NAME)")
        fi
    elif echo "$CARD_NAME" | grep -iq "Loopback"; then
        VIRTUAL_NODES+=("/dev/$NODE_NAME ($CARD_NAME)")
    fi
done

echo ">> Physical OBSBOT Camera Nodes:"
if [ ${#PHYSICAL_NODES[@]} -gt 0 ]; then
    for n in "${PHYSICAL_NODES[@]}"; do
        echo "   • $n"
    done
else
    echo "   (none found — camera unplugged or busy)"
fi

echo ">> Virtual Loopback Nodes:"
if [ ${#VIRTUAL_NODES[@]} -gt 0 ]; then
    for n in "${VIRTUAL_NODES[@]}"; do
        echo "   • $n"
    done
else
    echo "   (none found)"
fi

# Check kernel module status
LOOPBACK_LOADED=false
if lsmod 2>/dev/null | grep -q "^v4l2loopback\b"; then
    LOOPBACK_LOADED=true
fi

EXCLUSIVE_CAPS="unknown"
if [ -f "/sys/module/v4l2loopback/parameters/exclusive_caps" ]; then
    EXCLUSIVE_CAPS=$(cat "/sys/module/v4l2loopback/parameters/exclusive_caps" 2>/dev/null || echo "unknown")
fi

echo ">> Kernel Module Status:"
echo "   • v4l2loopback loaded: $LOOPBACK_LOADED"
if [ "$LOOPBACK_LOADED" = "true" ]; then
    echo "   • exclusive_caps:      $EXCLUSIVE_CAPS"
fi

# Determine readiness
if [ ${#VIRTUAL_NODES[@]} -gt 0 ] && [ "$LOOPBACK_LOADED" = "true" ]; then
    if [ "$EXCLUSIVE_CAPS" = "1" ] || [ "$EXCLUSIVE_CAPS" = "Y" ]; then
        echo "✔ Virtual camera sink is READY with exclusive_caps=1."
        exit 0
    else
        echo "⚠ Virtual camera exists but exclusive_caps is '$EXCLUSIVE_CAPS' (WebRTC/Chrome may require exclusive_caps=1)."
        exit 0
    fi
else
    echo "✖ v4l2loopback virtual camera is NOT ready."
    echo "  To initialize it for Zoom, Teams, Meet, and Chrome, run:"
    echo "  sudo modprobe v4l2loopback video_nr=10 card_label=\"OBSBOT Virtual Camera\" exclusive_caps=1"
    exit 1
fi
