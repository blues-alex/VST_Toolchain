#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")/.."
export LC_ALL=C

if (($# != 2)) || [[ ! $1 =~ ^[A-Za-z][A-Za-z0-9_]*$ || ! $2 =~ ^[A-Za-z][A-Za-z0-9]{3}$ ]]; then
    echo 'Usage: scripts/new-plugin.sh MyEffect Me01 (name and unique four-character ID)' >&2
    exit 2
fi
name=$1
id=$2
if grep -Eq "^#define[[:space:]]+DISTRHO_PLUGIN_UNIQUE_ID[[:space:]]+$id([[:space:]]|$)" plugins/*/DistrhoPluginInfo.h; then
    echo "Plugin ID $id is already in use." >&2
    exit 1
fi

dest=plugins/$name
if [[ ! -f plugins/TemplateGain/CMakeLists.txt ]]; then
    echo 'Missing source template: plugins/TemplateGain' >&2
    exit 1
fi
mkdir "$dest"
for file in CMakeLists.txt DistrhoPluginInfo.h Plugin.cpp Parameters.hpp UI.cpp; do
    sed -e "s/TemplateGain/$name/g" -e "s/\(DISTRHO_PLUGIN_UNIQUE_ID[[:space:]]*\)Tg01/\1$id/" \
        "plugins/TemplateGain/$file" > "$dest/$file"
done
echo "Created $dest. Edit DistrhoPluginInfo.h, then run: ./scripts/build.sh debug $name-vst3"
