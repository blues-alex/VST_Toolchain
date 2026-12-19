#!/usr/bin/env bash
set -euo pipefail
export LC_ALL=C
source "$(dirname -- "$0")/common.sh"

if (($# != 2)); then
    echo 'Usage: scripts/new-plugin.sh MyEffect Me01 (name and unique four-character ID)' >&2
    exit 2
fi
name=$1
id=$2
check_plugin_name "$name"
dest=$sources/$name
link=$plugins/$name
if [[ -e $link || -L $link || -e $dest || -L $dest ]]; then
    echo "Plugin directory or link already exists: $name" >&2
    exit 1
fi
check_plugin_id "$id" "$dest"
template=$plugins/TemplateGain
files=(CMakeLists.txt DistrhoPluginInfo.h Plugin.cpp Parameters.hpp UI.cpp)
for file in "${files[@]}"; do
    [[ -f $template/$file ]] || die "Missing template file: $template/$file"
done
mkdir -p "$sources"
mkdir "$dest"
for file in "${files[@]}"; do
    sed -e "s/TemplateGain/$name/g" -e "s/\(DISTRHO_PLUGIN_UNIQUE_ID[[:space:]]*\)Tg01/\1$id/" \
        "$template/$file" > "$dest/$file"
done
git -C "$dest" init -b main
link_plugin "$dest"
echo "Created $dest. Edit DistrhoPluginInfo.h, then run: ./scripts/build.sh debug $name-vst3"
