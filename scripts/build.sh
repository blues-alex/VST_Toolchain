#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")/.."

usage() {
    cat <<'EOF'
Usage: scripts/build.sh [debug|release|relwithdebinfo|windows-release] [target ...]
Default: release, all VST3 plugins and Linux tests.
Targets: TemplateGain-vst3, TemplateGain-standalone, clean, ...
EOF
}

case ${1:-release} in
    debug|release|relwithdebinfo) preset=linux-${1:-release} ;;
    windows-release)
        preset=windows-release
        if ! command -v x86_64-w64-mingw32-g++ >/dev/null; then
            echo 'Windows preset requires MinGW-w64 (Manjaro: mingw-w64-gcc).' >&2
            exit 1
        fi ;;
    -h|--help) usage; exit 0 ;;
    *) usage >&2; exit 2 ;;
esac
if (($#)); then shift; fi
if (($# == 0)); then set -- all; fi

cmake --preset "$preset"
cmake --build --preset "$preset" --target "$@"
echo "Output: $PWD/build/$preset/bin/"
