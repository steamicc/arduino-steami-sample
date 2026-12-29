#!/usr/bin/env bash
# SPDX-License-Identifier: GPL-3.0-or-later
#
# Compile every sketch of examples/ with arduino-cli, for the STeaMi board.
#
# Requires arduino-cli, git and python3 on the PATH. The STM32 core,
# STM32duinoBLE and the STeaMi library are installed at the versions of
# versions.json (the only place that names them) when they are missing. The
# libraries go to build/arduino (ARDUINO_USER_DIR changes it), never to the
# sketchbook of the user.
#
# The binary of each sketch is copied to DIR/<page>/<example>.bin (input of
# scripts/build-examples-archive.py). Every sketch is compiled, or only the
# ones given with --only (repeatable); each one that does not compile, or that
# does not exist, is named as "FAIL page/example" with the end of its log, and
# the script then exits with a non-zero code.
#
# Each sketch is copied to a folder that always has the same name and built in
# the build folder of its group (scripts/group-sketches.py): arduino-cli then
# reuses the core and the libraries left by the previous sketch of the group,
# instead of detecting their includes and building them again for every sketch.
# --shard K/N compiles the K-th of N slices of the sketches sorted by group, so
# that few groups are split between two runners.
#
# Usage:
#   scripts/compile-examples.sh DIR [--examples EXAMPLES_DIR] [--only page/example]... [--shard K/N]

set -euo pipefail

script_dir="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
examples_dir="$script_dir/../examples"

usage="Usage: $0 DIR [--examples EXAMPLES_DIR] [--only page/example]... [--shard K/N]"
if [ "$#" -lt 1 ]; then
    echo "$usage" >&2
    exit 2
fi
out_arg="$1"
shift
only=()
shard_index=0
shard_total=0
while [ "$#" -gt 0 ]; do
    case "$1" in
        --examples)
            [ "$#" -ge 2 ] || { echo "$usage" >&2; exit 2; }
            examples_dir="$2"
            shift 2
            ;;
        --only)
            [ "$#" -ge 2 ] || { echo "$usage" >&2; exit 2; }
            only+=("$2")
            shift 2
            ;;
        --shard)
            [ "$#" -ge 2 ] || { echo "$usage" >&2; exit 2; }
            if [[ ! "$2" =~ ^([1-9][0-9]*)/([1-9][0-9]*)$ ]]; then
                echo "error: invalid --shard '$2' (expected K/N with 1 <= K <= N)" >&2
                exit 2
            fi
            shard_index="${BASH_REMATCH[1]}"
            shard_total="${BASH_REMATCH[2]}"
            if [ "$shard_index" -gt "$shard_total" ]; then
                echo "error: invalid --shard '$2' (K must be <= N)" >&2
                exit 2
            fi
            shift 2
            ;;
        *)
            echo "$usage" >&2
            exit 2
            ;;
    esac
done
if [ ! -d "$examples_dir" ]; then
    echo "error: $examples_dir is not a directory" >&2
    exit 2
fi
examples_dir="$(cd "$examples_dir" && pwd)"
mkdir -p "$out_arg"
out_dir="$(cd "$out_arg" && pwd)"

user_dir="${ARDUINO_USER_DIR:-$script_dir/../build/arduino}"
mkdir -p "$user_dir/libraries"
user_dir="$(cd "$user_dir" && pwd)"
export ARDUINO_DIRECTORIES_USER="$user_dir"

version() { python3 "$script_dir/versions.py" "$1"; }
fqbn="$(version fqbn)"
core="$(version core)"
core_url="$(version core_url)"

# Core and libraries at the pinned versions. The index is refreshed only when
# the core is missing, so a warm run needs no network.
if ! arduino-cli core list 2>/dev/null | grep -q "STMicroelectronics:stm32 *${core}"; then
    arduino-cli core update-index --additional-urls "$core_url"
fi
# An install that fails (version missing from a stale index) is retried once
# after refreshing the index.
install_core() { arduino-cli core install "STMicroelectronics:stm32@${core}" --additional-urls "$core_url"; }
if ! install_core; then
    arduino-cli core update-index --additional-urls "$core_url"
    install_core
fi
lib_install() {
    if ! arduino-cli lib install "$@"; then
        arduino-cli lib update-index
        arduino-cli lib install "$@"
    fi
}
# STM32duinoBLE comes from the Arduino Library Manager: arduino-cli downloads
# the library index on the first lib install.
lib_install "STM32duinoBLE@$(version STM32duinoBLE)"

# STeaMi comes from its package repository, the one the Library Manager
# indexes one to two hours after a release. The files are the same, and git
# checks them against the pinned commit.
steami="$(version STeaMi)"
steami_commit="$(version STeaMi_commit)"
steami_dir="$user_dir/libraries/STeaMi"
steami_git() { git --git-dir="$steami_dir/.git" --work-tree="$steami_dir" "$@"; }
if ! steami_git cat-file -e "$steami_commit^{commit}" 2>/dev/null; then
    rm -rf "${steami_dir:?}"
    git init --quiet "$steami_dir"
    for wait in 5 15 0; do
        if steami_git fetch --quiet --depth 1 https://github.com/steamicc/arduino-steami.git "$steami_commit"; then
            break
        fi
        [ "$wait" -gt 0 ] || { echo "error: cannot fetch STeaMi $steami ($steami_commit)" >&2; exit 1; }
        sleep "$wait"
    done
fi
steami_git -c advice.detachedHead=false checkout --quiet --force "$steami_commit"
if ! grep -qxF "version=$steami" "$steami_dir/library.properties"; then
    echo "error: $steami_commit is not STeaMi $steami: run scripts/pin-steami.py" >&2
    exit 1
fi

total=0
passed=0
failed=0
log="$(mktemp)"
work_dir="$(mktemp -d)"
ccache_bin=""
trap 'rm -rf "$log" "$work_dir" "${ccache_bin:-}"' EXIT

# When ccache is installed and the real STM32 ARM toolchain is present, wrap
# arm-none-eabi-gcc and arm-none-eabi-g++ via --build-property compiler.path.
# The groups share most library objects: ccache avoids compiling them again
# for each group, while preserving the exact flags and include paths.
extra_compile_args=()
if command -v ccache >/dev/null 2>&1; then
    arduino_data="${ARDUINO_DIRECTORIES_DATA:-$HOME/.arduino15}"
    real_compiler_bin=""
    for candidate in "$arduino_data"/packages/STMicroelectronics/tools/xpack-arm-none-eabi-gcc/*/bin; do
        if [ -x "$candidate/arm-none-eabi-g++" ]; then
            real_compiler_bin="$candidate"
        fi
    done
    if [ -n "$real_compiler_bin" ]; then
        ccache_bin="$(mktemp -d)"
        for tool in "$real_compiler_bin"/*; do
            ln -s "$tool" "$ccache_bin/$(basename "$tool")"
        done
        for cc in arm-none-eabi-gcc arm-none-eabi-g++; do
            rm -f "$ccache_bin/$cc"
            cat >"$ccache_bin/$cc" <<EOF
#!/usr/bin/env bash
exec ccache "$real_compiler_bin/$cc" "\$@"
EOF
            chmod +x "$ccache_bin/$cc"
        done
        export CCACHE_DIR="${CCACHE_DIR:-$HOME/.cache/ccache}"
        export CCACHE_MAXSIZE="${CCACHE_MAXSIZE:-1G}"
        extra_compile_args+=(--build-property "compiler.path=$ccache_bin/")
        echo "Using ccache wrapper for $real_compiler_bin"
    fi
fi

# Compile one sketch (id = page/example) of a group and keep its binary as
# $out_dir/page/example.bin.
compile_sketch() {
    local id="$1"
    # arduino-cli links the objects one by one when their paths fit in a command
    # line, and through archives otherwise, which gives another binary. A path as
    # long as its default one (~/.cache/arduino/sketches/<md5>) keeps the binary
    # that a plain "arduino-cli compile" gives.
    local build_dir
    build_dir="$work_dir/arduino/sketches/$(printf '%s' "$2" | md5sum | cut -d ' ' -f 1)"
    local name="${id#*/}"
    # arduino-cli reuses a build folder only for a sketch of the same name.
    local staged="$work_dir/sketch"
    local stem="sketch"
    rm -f "$out_dir/$id.bin" # never keep a binary from an earlier run
    if [[ ! "$id" =~ ^[a-z0-9]+(-[a-z0-9]+)*/[a-z0-9]+(-[a-z0-9]+)*$ ]]; then
        echo "error: $id is not a valid id (page/example, both in lower case kebab case: letters, digits, single -)" >"$log"
        return 1
    fi
    if [ ! -f "$examples_dir/$id/$name.ino" ]; then
        echo "error: $id has no $name.ino: the sketch file must have the name of its folder" >"$log"
        return 1
    fi
    # The files of the previous sketch must not reach this one: only the core
    # and the libraries are kept.
    rm -rf "${staged:?}" "${build_dir:?}/sketch" "${build_dir:?}"/sketch.ino.*
    mkdir -p "$build_dir" "$out_dir/${id%/*}"
    if [[ "$2" == alone-* ]]; then
        # Shares nothing: compiled in place, under its own name.
        staged="$examples_dir/$id"
        stem="$name"
    else
        cp -r "$examples_dir/$id" "$staged"
        mv "$staged/$name.ino" "$staged/sketch.ino"
    fi
    if ! arduino-cli compile --fqbn "$fqbn" ${extra_compile_args[@]+"${extra_compile_args[@]}"} \
        --build-path "$build_dir" "$staged" >"$log" 2>&1; then
        # Name the file of the repository, not its copy.
        sed -i -e "s|$staged/$stem\.ino|$examples_dir/$id/$name.ino|g" \
            -e "s|$staged/|$examples_dir/$id/|g" "$log"
        return 1
    fi
    cp "$build_dir/$stem.ino.bin" "$out_dir/$id.bin" >>"$log" 2>&1
}

# Compile one sketch and report it.
run_sketch() {
    local id="$1"
    total=$((total + 1))
    if compile_sketch "$id" "$2"; then
        passed=$((passed + 1))
        echo "PASS $id"
    else
        failed=$((failed + 1))
        echo "FAIL $id"
        tail -n 15 "$log" | sed 's/^/    /'
    fi
}

sketches=()
if [ "${#only[@]}" -gt 0 ]; then
    sketches=("${only[@]}")
else
    while IFS= read -r folder; do
        [ -n "$folder" ] || continue
        sketches+=("${folder#"$examples_dir"/}")
    done < <(find "$examples_dir" -mindepth 2 -maxdepth 2 -type d | sort)
fi

if [ "${#sketches[@]}" -eq 0 ]; then
    echo "error: no sketch found in $examples_dir" >&2
    exit 1
fi

# The libraries installed above first, then the ones of the core.
data_dir="$(arduino-cli config get directories.data 2>/dev/null || true)"
data_dir="$(head -n 1 <<<"${data_dir:-$HOME/.arduino15}")"
grouped="$(printf '%s\n' "${sketches[@]}" | python3 "$script_dir/group-sketches.py" --examples "$examples_dir" \
    "$user_dir/libraries" "$data_dir/packages/STMicroelectronics/hardware/stm32/$core/libraries")"

idx=0
count="${#sketches[@]}"
while IFS=$'\t' read -r group id; do
    slice=$((shard_total > 0 ? idx * shard_total / count + 1 : 0))
    idx=$((idx + 1))
    if [ "$slice" -ne "$shard_index" ]; then
        continue
    fi
    run_sketch "$id" "$group" </dev/null
done <<<"$grouped"

echo "Total: $total | Passed: $passed | Failed: $failed"
[ "$failed" -eq 0 ]
