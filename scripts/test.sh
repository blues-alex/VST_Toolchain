#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")/.."

mode=${1:-debug}
case $mode in
    debug|release|relwithdebinfo) ;;
    *) echo 'Usage: scripts/test.sh [debug|release|relwithdebinfo]' >&2; exit 2 ;;
esac
./scripts/build.sh "$mode"
ctest --test-dir "build/linux-$mode" --no-tests=error --output-on-failure
