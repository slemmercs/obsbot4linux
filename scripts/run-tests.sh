#!/usr/bin/env bash
# run-tests.sh — Run OBSBOT4Linux unit tests (Docker isolated by default, or --host).
set -euo pipefail

SCRIPT_DIR=$(CDPATH= cd -- "$(dirname -- "$0")/.." && pwd)
cd "$SCRIPT_DIR"

RUN_ON_HOST=false
VERBOSE=false
LOG_FILE="/tmp/obsbot-ctest.log"

for arg in "$@"; do
    case "$arg" in
        --host)
            RUN_ON_HOST=true
            ;;
        --verbose|-v)
            VERBOSE=true
            ;;
        --help|-h)
            echo "Usage: $0 [--host] [--verbose]"
            echo "  Default: Runs tests inside the Docker builder container (glibc 2.39 / Ubuntu 24.04)"
            echo "  --host : Runs tests directly on the host using system Qt 6 dev packages"
            exit 0
            ;;
        *)
            echo "Unknown argument: $arg" >&2
            echo "Usage: $0 [--host] [--verbose]" >&2
            exit 1
            ;;
    esac
done

if [ "$RUN_ON_HOST" = "true" ]; then
    echo ">> Running unit tests natively on host..."
    BUILD_DIR="$SCRIPT_DIR/build-tests-host"
    mkdir -p "$BUILD_DIR"

    CMAKE_CMD="cmake -S qt -B \"$BUILD_DIR\" -DCMAKE_BUILD_TYPE=Debug -DBUILD_TESTS=ON"
    BUILD_CMD="cmake --build \"$BUILD_DIR\" -j$(nproc)"
    TEST_CMD="ctest --test-dir \"$BUILD_DIR\" --output-on-failure"

    if [ "$VERBOSE" = "true" ]; then
        eval "$CMAKE_CMD"
        eval "$BUILD_CMD"
        eval "$TEST_CMD"
    else
        {
            eval "$CMAKE_CMD"
            eval "$BUILD_CMD"
            eval "$TEST_CMD"
        } > "$LOG_FILE" 2>&1 || {
            echo "✖ Unit tests FAILED! Failing output:" >&2
            tail -n 35 "$LOG_FILE" >&2
            exit 1
        }
        echo "✔ Unit tests PASSED (Host)"
        grep -E "(Test #|Passed|tests passed)" "$LOG_FILE" | tail -n 5 || true
    fi
else
    echo ">> Running unit tests inside Docker builder container..."
    # Ensure builder image exists
    if ! docker image inspect obsbot4linux-builder >/dev/null 2>&1; then
        echo ">> Building obsbot4linux-builder container image..."
        docker build -q -t obsbot4linux-builder -f Dockerfile.build . >/dev/null
    fi

    DOCKER_CMD="docker run --rm -u $(id -u):$(id -g) -v \"$SCRIPT_DIR\":/workspace -w /workspace obsbot4linux-builder bash -c '
        set -euo pipefail
        mkdir -p build-tests-docker
        cmake -S qt -B build-tests-docker -DCMAKE_BUILD_TYPE=Debug -DBUILD_TESTS=ON >/dev/null
        cmake --build build-tests-docker -j\$(nproc) >/dev/null
        ctest --test-dir build-tests-docker --output-on-failure
    '"

    if [ "$VERBOSE" = "true" ]; then
        eval "$DOCKER_CMD"
    else
        if eval "$DOCKER_CMD" > "$LOG_FILE" 2>&1; then
            echo "✔ Unit tests PASSED (Docker)"
            grep -E "(Test #|Passed|tests passed)" "$LOG_FILE" | tail -n 5 || true
        else
            echo "✖ Unit tests FAILED! Last 35 lines of ctest log:" >&2
            tail -n 35 "$LOG_FILE" >&2
            exit 1
        fi
    fi
fi
