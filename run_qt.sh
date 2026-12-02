#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")"
exec ./qt_cpp/build/codeforge-qt "$@"
