#!/usr/bin/env bash
set -euo pipefail
source "$(dirname -- "$0")/common.sh"

mode=${1:-debug}
case $mode in
    debug|release|relwithdebinfo) ;;
    *) echo 'Usage: scripts/test.sh [debug|release|relwithdebinfo]' >&2; exit 2 ;;
esac
"$toolchain/scripts/build.sh" "$mode"
ctest --test-dir "$builds/linux-$mode" --no-tests=error --output-on-failure
