#!/usr/bin/env bash
set -euo pipefail
source "$(dirname -- "$0")/common.sh"
export CMAKE_BUILD_PARALLEL_LEVEL="${CMAKE_BUILD_PARALLEL_LEVEL:-$(nproc)}"

usage() {
    cat <<'EOF'
Usage: scripts/build.sh [debug|release|relwithdebinfo|windows-release] [target ...]
       scripts/build.sh release-all [PluginName ...]
Default: release, all VST3 plugins and Linux tests.
Targets: TemplateGain-vst3, TemplateGain-standalone, clean, ...
release-all: Linux VST3 + standalone and Windows x64 VST3 for the named
             plugins (default: all connected plugins, including TemplateGain).
             Output: ../VST_Binaryes/PluginName/Linux/ (bundle + standalone)
                     ../VST_Binaryes/PluginName/Win/ (single .vst3 file)
EOF
}

require_mingw() {
    command -v x86_64-w64-mingw32-g++ >/dev/null ||
        die 'Windows preset requires MinGW-w64 (Manjaro: mingw-w64-gcc).'
}

build_preset() {
    local profile=$1
    shift
    cmake --preset "$profile"
    cmake --build --preset "$profile" --target "$@"
    echo "Output: $builds/$profile/bin/"
}

# Remove only generated files from this workspace's previous Release builds.
# Keep unrelated files, including binaries of plugins outside this invocation.
clean_release_profile() {
    local dir=$1 cache=$1/CMakeCache.txt name
    shift
    [[ -d $dir && ! -L $dir && -f $cache && ! -L $cache ]] || return 0
    grep -Fxq "CMAKE_HOME_DIRECTORY:INTERNAL=$toolchain" "$cache" &&
        grep -Fxq "CMAKE_CACHEFILE_DIR:INTERNAL=$dir" "$cache" || return 0

    if [[ -d $dir/bin && ! -L $dir/bin ]]; then
        for name in "$@"; do
            find "$dir/bin" -type f \( -path "$dir/bin/$name" \
                -o -path "$dir/bin/$name.vst3/Contents/*-linux/$name.so" \
                -o -path "$dir/bin/$name.vst3/Contents/x86_64-win/$name.vst3" \) -delete
        done
        find "$dir/bin" -depth -type d -empty -delete
    fi
    rm -rf -- "$dir"/{CMakeFiles,Testing,external,obj,plugins,tests}
    rm -f -- "$dir"/{.ninja_deps,.ninja_log,build.ninja,cmake_install.cmake,compile_commands.json,CTestTestfile.cmake,DartConfiguration.tcl,CMakeCache.txt}
    rmdir --ignore-fail-on-non-empty -- "$dir"
}

# Retire only the three files published by the previous merged layout.
clean_merged_release() {
    local dest=$1 name=$2 arch=$3
    local bundle=$dest/$name.vst3 contents=$dest/$name.vst3/Contents
    local dir
    for dir in "$bundle" "$contents" "$contents/$arch" "$contents/x86_64-win"; do
        [[ -d $dir && ! -L $dir ]] || return 0
    done
    [[ -f $contents/$arch/$name.so && -f $contents/x86_64-win/$name.vst3 ]] || return 0
    rm -f -- "$contents/$arch/$name.so" "$contents/x86_64-win/$name.vst3"
    rmdir --ignore-fail-on-non-empty -- "$contents/$arch" "$contents/x86_64-win" "$contents" "$bundle"
    if [[ -f $dest/$name && -x $dest/$name && ! -L $dest/$name ]]; then
        rm -f -- "$dest/$name"
    fi
}

release_all() (
    local config name profile linux_bin win_bin bundle linux_module win_module dir file dest
    local -a names=() vst3=() standalone=() modules=()
    local -A linux_modules=()
    local -A selected=()
    if (($# == 0)); then
        for config in "$plugins"/*/CMakeLists.txt; do
            [[ -f $config ]] || continue
            name=${config%/*}
            set -- "$@" "${name##*/}"
        done
    fi
    (($#)) || die 'No connected plugins found.'
    for name in "$@"; do
        name=${name%-vst3}
        [[ $name =~ ^[A-Za-z][A-Za-z0-9_]*$ && -f $plugins/$name/CMakeLists.txt ]] ||
            die "Unknown or disconnected plugin: $name"
        [[ ${selected[$name]+yes} ]] && continue
        selected[$name]=1
        names+=("$name")
        vst3+=("$name-vst3")
        standalone+=("$name-standalone")
    done
    require_mingw
    mkdir -p -- "$builds"
    release_tmp=$(mktemp -d -- "$builds/.release-all.XXXXXXXX")
    trap 'rm -rf -- "$release_tmp"' EXIT
    for profile in linux-release windows-release; do
        cmake --preset "$profile" -B "$release_tmp/$profile" -DBUILD_TESTING=OFF
    done
    cmake --build "$release_tmp/linux-release" --target "${vst3[@]}" "${standalone[@]}"
    cmake --build "$release_tmp/windows-release" --target "${vst3[@]}"

    # Check all three outputs for every plugin before replacing any release.
    linux_bin=$release_tmp/linux-release/bin
    win_bin=$release_tmp/windows-release/bin
    for name in "${names[@]}"; do
        bundle=$name.vst3/Contents
        modules=("$linux_bin/$bundle/"*-linux/"$name.so")
        [[ ${#modules[@]} == 1 && -s ${modules[0]} && -x $linux_bin/$name && -s $linux_bin/$name &&
           -s $win_bin/$bundle/x86_64-win/$name.vst3 ]] || die "Incomplete release: $name"
        linux_module=${modules[0]#"$linux_bin/"}
        linux_modules[$name]=$linux_module
        dest=$builds/$name
        for dir in "$dest" "$dest/Linux" "$dest/Linux/$name.vst3" "$dest/Linux/$bundle" \
                   "$dest/Linux/${linux_module%/*}" "$dest/Win"; do
            [[ ! -L $dir && ( ! -e $dir || -d $dir ) ]] || die "Invalid release directory: $dir"
        done
        for file in "$dest/Linux/$name" "$dest/Linux/$linux_module" "$dest/Win/$name.vst3"; do
            [[ ! -L $file && ( ! -e $file || -f $file ) ]] || die "Invalid release file: $file"
        done
    done
    for name in "${names[@]}"; do
        dest=$builds/$name
        linux_module=${linux_modules[$name]}
        win_module=$name.vst3/Contents/x86_64-win/$name.vst3
        mkdir -p -- "$dest/Linux/${linux_module%/*}" "$dest/Win"
        mv -fT -- "$linux_bin/$name" "$dest/Linux/$name"
        mv -fT -- "$linux_bin/$linux_module" "$dest/Linux/$linux_module"
        mv -fT -- "$win_bin/$win_module" "$dest/Win/$name.vst3"
        clean_merged_release "$dest" "$name" "$(basename -- "${linux_module%/*}")"
    done
    for profile in linux-release windows-release; do
        clean_release_profile "$builds/$profile" "${names[@]}"
    done
    for name in "${names[@]}"; do echo "Output: $builds/$name/"; done
)

cd "$toolchain"
case ${1:-release} in
    debug|release|relwithdebinfo) preset=linux-${1:-release} ;;
    windows-release) require_mingw; preset=windows-release ;;
    release-all) shift; release_all "$@"; exit 0 ;;
    -h|--help) usage; exit 0 ;;
    *) usage >&2; exit 2 ;;
esac
if (($#)); then shift; fi
if (($# == 0)); then set -- all; fi

build_preset "$preset" "$@"
