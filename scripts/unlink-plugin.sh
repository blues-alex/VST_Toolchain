#!/usr/bin/env bash
set -euo pipefail
export LC_ALL=C
source "$(dirname -- "$0")/common.sh"

if (($# != 1)); then
    echo 'Usage: scripts/unlink-plugin.sh PluginName' >&2
    exit 2
fi
check_plugin_name "$1"
link=$plugins/$1
[[ -L $link ]] || die "Not a symbolic link: $link"
unlink -- "$link"
echo "Unlinked: $1"
