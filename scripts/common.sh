# Shared paths for the workspace. Keep the caller's cwd for explicit paths.
toolchain=$(cd -P -- "$(dirname -- "${BASH_SOURCE[0]}")/.." && pwd)
workspace=${toolchain%/*}
sources=$workspace/VST_Plugins
builds=$workspace/VST_Binaryes
plugins=$toolchain/plugins

die() {
    echo "$*" >&2
    exit 1
}

check_plugin_name() {
    [[ $1 =~ ^[A-Za-z][A-Za-z0-9_]*$ ]] || die "Invalid plugin name: $1"
    [[ $1 != TemplateGain ]] || die 'TemplateGain is reserved for the template.'
}

check_plugin_id() {
    local id=$1 source=$2 header
    [[ $id =~ ^[A-Za-z][A-Za-z0-9]{3}$ ]] || die "Invalid plugin ID: $id"
    for header in "$plugins"/*/DistrhoPluginInfo.h "$sources"/*/DistrhoPluginInfo.h; do
        [[ -f $header ]] || continue
        [[ $header -ef $source/DistrhoPluginInfo.h ]] && continue
        if grep -Eq "^([[:space:]]*)#[[:space:]]*define[[:space:]]+DISTRHO_PLUGIN_UNIQUE_ID[[:space:]]+$id([[:space:]]|$)" "$header"; then
            die "Plugin ID $id is already in use: $header"
        fi
    done
}

link_plugin() {
    local source=$1 name link id
    name=$(basename -- "$source")
    check_plugin_name "$name"
    link=$plugins/$name
    [[ -f $source/CMakeLists.txt && -f $source/DistrhoPluginInfo.h ]] ||
        die "Expected CMakeLists.txt and DistrhoPluginInfo.h in $source"
    if [[ -L $link && $link -ef $source ]]; then
        echo "Already linked: $name"
        return
    fi
    [[ ! -e $link && ! -L $link ]] || die "Refusing to replace: $link"
    id=$(awk '/^[[:space:]]*#[[:space:]]*define[[:space:]]+DISTRHO_PLUGIN_UNIQUE_ID[[:space:]]+/ {
        sub(/.*DISTRHO_PLUGIN_UNIQUE_ID[[:space:]]+/, ""); print $1; exit
    }' "$source/DistrhoPluginInfo.h")
    check_plugin_id "$id" "$source"
    ln -srT -- "$source" "$link"
    echo "Linked: $link -> $(readlink -- "$link")"
}
