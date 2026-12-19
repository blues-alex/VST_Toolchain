#!/usr/bin/env bash
set -euo pipefail
export LC_ALL=C
source "$(dirname -- "$0")/common.sh"

usage() {
    echo 'Usage: scripts/link-plugin.sh PluginName|path/to/PluginName|--all'
}

if (($# != 1)); then usage >&2; exit 2; fi
case $1 in
    -h|--help) usage ;;
    --all)
        [[ -d $sources ]] || die "Missing plugin directory: $sources"
        for config in "$sources"/*/CMakeLists.txt; do
            [[ -f $config ]] || continue
            link_plugin "${config%/*}"
        done ;;
    */*) link_plugin "$1" ;;
    *)   link_plugin "$sources/$1" ;;
esac
