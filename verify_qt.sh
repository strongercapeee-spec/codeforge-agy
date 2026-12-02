#!/usr/bin/env bash
set -euo pipefail

ROOT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
BUILD_DIR="$ROOT_DIR/qt_cpp/build"

mkdir -p "$BUILD_DIR"
cd "$BUILD_DIR"

echo "[1/3] Configuring Qt6 project..."
qmake6 ../codeforge-qt.pro QMAKE_LIBS_OPENGL=""

echo "[2/3] Building codeforge-qt..."
make -j"$(nproc)"

echo "[3/3] Running offscreen startup self-check..."
set +e
timeout 2s env QT_QPA_PLATFORM=offscreen ./codeforge-qt >/tmp/codeforge_qt_selfcheck.log 2>&1
rc=$?
set -e

if [[ $rc -ne 0 && $rc -ne 124 ]]; then
    echo "FAILED: codeforge-qt exited with code $rc"
    cat /tmp/codeforge_qt_selfcheck.log || true
    exit 1
fi

echo "OK: Build & offscreen startup self-check passed (exit=$rc)."
