#!/usr/bin/env bash
set -euo pipefail
source "$(dirname -- "$0")/common.sh"

if (($# < 1 || $# > 2)) || [[ ! $1 =~ ^[A-Za-z][A-Za-z0-9_]*$ ]]; then
    echo 'Usage: scripts/install.sh PluginName [destination, default ~/.vst3]' >&2
    exit 2
fi
name=$1
[[ -f $plugins/$name/CMakeLists.txt ]] || die "Plugin not connected. Run: $toolchain/scripts/link-plugin.sh $name"
dest=${2:-$HOME/.vst3}
[[ $dest = /* ]] || dest=$PWD/$dest
if [[ -L $dest/$name.vst3 ]]; then
    echo "Refusing to overwrite symlink: $dest/$name.vst3" >&2
    exit 1
fi
"$toolchain/scripts/build.sh" release "$name-vst3"
cmake --install "$builds/linux-release" --component "$name" --prefix "$dest"
