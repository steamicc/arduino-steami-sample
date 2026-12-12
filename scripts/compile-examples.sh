#!/usr/bin/env bash
# SPDX-License-Identifier: GPL-3.0-or-later
#
# Compile every sketch of examples/ with arduino-cli, for the STeaMi board.
#
# Requires arduino-cli and python3 on the PATH. The STM32 core, STM32duinoBLE
# and the STeaMi library are installed at the versions of versions.json (the
# only place that names them) when they are missing.
#
# The binary of each sketch is copied to DIR/<page>/<example>.bin (input of
# scripts/build-examples-archive.py). Every sketch is compiled, or only the
# ones given with --only (repeatable); each one that does not compile, or that
# does not exist, is named as "FAIL page/example" with the end of its log, and
# the script then exits with a non-zero code.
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
# Both libraries come from the Arduino Library Manager: "STeaMi" is published
# there by steamicc/arduino-steami-lib (one entry per release tag). arduino-cli
# downloads the library index on the first lib install.
# STeaMi declares "depends=STM32duinoBLE (>=X.Y.Z)", a minimum version, not a
# pin: installed with its dependencies, it could replace the pinned
# STM32duinoBLE with a newer one. So STM32duinoBLE is installed first at its
# pinned version (the one of outils.json in arduino-steami-lib, followed by
# suivre-bibliotheque.yml), and STeaMi with --no-deps.
lib_install "STM32duinoBLE@$(version STM32duinoBLE)"
lib_install "STeaMi@$(version STeaMi)" --no-deps

total=0
passed=0
failed=0
log="$(mktemp)"
build_dir="$(mktemp -d)"
ccache_bin=""
trap 'rm -rf "$log" "$build_dir" "${ccache_bin:-}"' EXIT

# When ccache is installed and the real STM32 ARM toolchain is present, wrap
# arm-none-eabi-gcc and arm-none-eabi-g++ via --build-property compiler.path.
# This avoids recompiling all ~70 STeaMi + STM32duinoBLE library objects on
# every sketch while preserving exact flags and include paths per sketch.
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

# Compile one sketch (id = page/example) and keep its binary as
# $out_dir/page/example.bin.
compile_sketch() {
    local id="$1"
    local name="${id#*/}"
    rm -f "$out_dir/$id.bin" # never keep a binary from an earlier run
    if [[ ! "$id" =~ ^[a-z0-9]+(-[a-z0-9]+)*/[a-z0-9]+(-[a-z0-9]+)*$ ]]; then
        echo "error: $id is not a valid id (page/example, both in lower case kebab case: letters, digits, single -)" >"$log"
        return 1
    fi
    if [ ! -f "$examples_dir/$id/$name.ino" ]; then
        echo "error: $id has no $name.ino: the sketch file must have the name of its folder" >"$log"
        return 1
    fi
    rm -rf "${build_dir:?}"/*
    arduino-cli compile --fqbn "$fqbn" ${extra_compile_args[@]+"${extra_compile_args[@]}"} \
        --output-dir "$build_dir" "$examples_dir/$id" >"$log" 2>&1 || return 1
    mkdir -p "$out_dir/${id%/*}"
    cp "$build_dir/$name.ino.bin" "$out_dir/$id.bin" >>"$log" 2>&1
}

# Compile one sketch and report it.
run_sketch() {
    local id="$1"
    total=$((total + 1))
    if compile_sketch "$id"; then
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

for idx in "${!sketches[@]}"; do
    if [ "$shard_total" -gt 0 ] && [ $((idx % shard_total + 1)) -ne "$shard_index" ]; then
        continue
    fi
    run_sketch "${sketches[$idx]}"
done

echo "Total: $total | Passed: $passed | Failed: $failed"
[ "$failed" -eq 0 ]
