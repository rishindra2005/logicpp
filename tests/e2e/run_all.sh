#!/usr/bin/env bash
# Shell entrypoint for LogiCPP End-to-End (E2E) Test Suite
set -e

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
PROJECT_ROOT="$(cd "${SCRIPT_DIR}/../.." && pwd)"

echo "[LOGICPP E2E] Starting End-to-End Test Suite..."
python3 "${SCRIPT_DIR}/test_runner.py" "$@"
