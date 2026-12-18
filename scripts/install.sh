#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")/.."

if (($# < 1 || $# > 2)) || [[ ! $1 =~ ^[A-Za-z][A-Za-z0-9_]*$ || ! -f plugins/$1/CMakeLists.txt ]]; then
    echo 'Usage: scripts/install.sh PluginName [destination, default ~/.vst3]' >&2
    exit 2
fi
name=$1
dest=${2:-$HOME/.vst3}
if [[ -L $dest/$name.vst3 ]]; then
    echo "Refusing to overwrite symlink: $dest/$name.vst3" >&2
    exit 1
fi
./scripts/build.sh release "$name-vst3"
cmake --install build/linux-release --component "$name" --prefix "$dest"
