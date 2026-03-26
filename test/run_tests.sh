#!/usr/bin/env bash
set -euo pipefail

ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
BUILD="$ROOT/build"

# Build server
cmake -S "$ROOT/src/server" -B "$BUILD/server" -DCMAKE_BUILD_TYPE=Debug
cmake --build "$BUILD/server"

# Build tests
cmake -S "$ROOT/test" -B "$BUILD/test" -DCMAKE_BUILD_TYPE=Debug
cmake --build "$BUILD/test"

# Run server in build/test so the DB stays isolated there
pushd "$BUILD/test" >/dev/null
../server/ws_server > server.log 2>&1 &
SERVER_PID=$!

cleanup() {
  kill "$SERVER_PID" 2>/dev/null || true
}
trap cleanup EXIT

# small wait for server to listen
sleep 1

if timeout 30s ./ws_protocol_tests; then
  echo "[OK] run_tests.sh: integration test passed"
else
  status=$?
  echo "[FAIL] run_tests.sh: integration test failed with exit code $status"
  if [[ -f server.log ]]; then
    echo "----- server.log -----"
    cat server.log
  fi
  exit "$status"
fi
popd >/dev/null