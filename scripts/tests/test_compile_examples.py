# SPDX-License-Identifier: GPL-3.0-or-later
"""Tests for scripts/compile-examples.sh, with a fake arduino-cli and a fake git
on the PATH."""

from __future__ import annotations

import json
import os
import subprocess
from pathlib import Path

import pytest

ROOT = Path(__file__).resolve().parents[2]
SCRIPT = ROOT / "scripts" / "compile-examples.sh"
VERSIONS = json.loads((ROOT / "versions.json").read_text(encoding="utf-8"))

# Records its arguments, writes <sketch>.ino.bin in --build-path with the content
# of the .ino file, leaves a library object there, fails when the sketch folder
# holds a file named FAIL.
FAKE_ARDUINO_CLI = """#!/usr/bin/env bash
echo "$*" >> "$FAKE_LOG"
case "$1" in
  core)
    if [ "$2" = "list" ]; then exit 0; fi
    exit 0 ;;
  lib)
    if [ "$2" = "update-index" ]; then touch "$FAKE_LOG.indexed"; exit 0; fi
    if [ -n "$FAKE_STALE_INDEX" ] && [ "$2" = "install" ] && [ ! -e "$FAKE_LOG.indexed" ]; then
      echo "Error: library not found" >&2; exit 1
    fi
    exit 0 ;;
  compile)
    out=""; sketch=""
    args=("$@")
    for ((i = 1; i < ${#args[@]}; i++)); do
      if [ "${args[$i]}" = "--build-path" ]; then out="${args[$((i + 1))]}"; fi
    done
    sketch="${args[$((${#args[@]} - 1))]}"
    if [ -e "$sketch/FAIL" ]; then
      echo "$sketch/$(basename "$sketch").ino:3:1: error: broken" >&2
      exit 1
    fi
    if [ -e "$out/sketch" ]; then echo "error: files of the previous sketch" >&2; exit 1; fi
    mkdir -p "$out/sketch" "$out/libraries"
    if [ -e "$out/libraries/kept" ]; then echo "reused" >> "$FAKE_LOG"; fi
    touch "$out/libraries/kept"
    cp "$sketch/$(basename "$sketch").ino" "$out/$(basename "$sketch").ino.bin"
    exit 0 ;;
esac
exit 0
"""

# Records its arguments, knows no commit until it is fetched, and gives the
# library.properties of the version FAKE_STEAMI on checkout.
FAKE_GIT = """#!/usr/bin/env bash
echo "git $*" >> "$FAKE_LOG"
dir="$ARDUINO_USER_DIR/libraries/STeaMi"
case "$*" in
  init*) mkdir -p "$dir" ;;
  *" cat-file "*) [ -e "$dir/fetched" ] ;;
  *" fetch "*) touch "$dir/fetched" ;;
  *" checkout "*) echo "version=$FAKE_STEAMI" > "$dir/library.properties" ;;
esac
"""


@pytest.fixture
def env(tmp_path: Path):
    fakebin = tmp_path / "fakebin"
    fakebin.mkdir()
    cli = fakebin / "arduino-cli"
    cli.write_text(FAKE_ARDUINO_CLI, encoding="utf-8")
    cli.chmod(0o755)
    git = fakebin / "git"
    git.write_text(FAKE_GIT, encoding="utf-8")
    git.chmod(0o755)
    log = tmp_path / "cli.log"
    environment = dict(os.environ)
    environment["PATH"] = f"{fakebin}:{environment['PATH']}"
    environment["FAKE_LOG"] = str(log)
    environment["FAKE_STEAMI"] = VERSIONS["STeaMi"]
    environment["ARDUINO_USER_DIR"] = str(tmp_path / "arduino")
    return environment, log, tmp_path


def sketch(examples: Path, group: str, name: str, ino: str | None = None) -> Path:
    folder = examples / group / name
    folder.mkdir(parents=True)
    (folder / f"{ino or name}.ino").write_text(f"// {name}\nvoid setup() {{}}\nvoid loop() {{}}\n")
    return folder


def run(env, examples: Path, out: Path, *extra: str) -> subprocess.CompletedProcess:
    environment, _, _ = env
    return subprocess.run(
        ["bash", str(SCRIPT), str(out), "--examples", str(examples), *extra],
        capture_output=True,
        text=True,
        env=environment,
    )


def test_one_sketch_gives_one_bin(env) -> None:
    _, _, tmp = env
    examples = tmp / "examples"
    sketch(examples, "io", "leds-boutons")
    result = run(env, examples, tmp / "out")
    assert result.returncode == 0, result.stdout + result.stderr
    assert (tmp / "out" / "io" / "leds-boutons.bin").read_text().startswith("// leds-boutons\n")
    assert "PASS io/leds-boutons" in result.stdout


def test_every_sketch_is_compiled(env) -> None:
    _, _, tmp = env
    examples = tmp / "examples"
    sketch(examples, "io", "leds-boutons")
    sketch(examples, "io", "melodie")
    result = run(env, examples, tmp / "out")
    assert result.returncode == 0, result.stdout + result.stderr
    assert (tmp / "out" / "io" / "melodie.bin").is_file()
    assert "Total: 2 | Passed: 2 | Failed: 0" in result.stdout


def test_versions_come_from_versions_json(env) -> None:
    _, log, tmp = env
    examples = tmp / "examples"
    sketch(examples, "io", "leds-boutons")
    assert run(env, examples, tmp / "out").returncode == 0
    calls = log.read_text()
    assert f"STMicroelectronics:stm32@{VERSIONS['core']}" in calls
    assert f"STM32duinoBLE@{VERSIONS['STM32duinoBLE']}" in calls
    assert f"steamicc/arduino-steami.git {VERSIONS['STeaMi_commit']}" in calls
    assert VERSIONS["core_url"] in calls
    assert f"--fqbn {VERSIONS['fqbn']}" in calls


def test_only_the_ble_library_comes_from_the_library_manager(env) -> None:
    """The Library Manager may not list the pinned STeaMi yet."""
    _, log, tmp = env
    examples = tmp / "examples"
    sketch(examples, "io", "leds-boutons")
    assert run(env, examples, tmp / "out").returncode == 0
    installs = [line for line in log.read_text().splitlines() if line.startswith("lib install")]
    assert installs == [f"lib install STM32duinoBLE@{VERSIONS['STM32duinoBLE']}"]


def test_steami_is_fetched_once(env) -> None:
    _, log, tmp = env
    examples = tmp / "examples"
    sketch(examples, "io", "leds-boutons")
    for _ in range(2):
        assert run(env, examples, tmp / "out").returncode == 0
    assert log.read_text().count(" fetch ") == 1


def test_a_commit_of_another_version_is_an_error(env) -> None:
    environment, _, tmp = env
    environment["FAKE_STEAMI"] = "0.0.1"
    examples = tmp / "examples"
    sketch(examples, "io", "leds-boutons")
    result = run(env, examples, tmp / "out")
    assert result.returncode != 0
    assert "pin-steami.py" in result.stderr


def test_misnamed_ino_fails_and_names_the_folder(env) -> None:
    _, _, tmp = env
    examples = tmp / "examples"
    sketch(examples, "io", "leds-boutons", ino="Autre")
    result = run(env, examples, tmp / "out")
    assert result.returncode != 0
    assert "io/leds-boutons" in result.stdout + result.stderr
    assert not (tmp / "out" / "io" / "leds-boutons.bin").exists()


@pytest.mark.parametrize(
    ("group", "name"),
    [
        ("ECRAN", "EcranJauge"),  # old GROUP/Name format
        ("ecran", "Jauge"),
        ("ecran", "jauge_2"),
        ("ecran", "-jauge"),
        ("ecran", "jauge--2"),
    ],
)
def test_invalid_id_fails(env, group: str, name: str) -> None:
    _, _, tmp = env
    examples = tmp / "examples"
    sketch(examples, group, name)
    result = run(env, examples, tmp / "out")
    assert result.returncode != 0
    assert f"FAIL {group}/{name}" in result.stdout
    assert "not a valid id" in result.stdout + result.stderr


def test_kebab_case_id_is_accepted(env) -> None:
    _, _, tmp = env
    examples = tmp / "examples"
    sketch(examples, "ecran", "jauge")
    result = run(env, examples, tmp / "out", "--only", "ecran/jauge")
    assert result.returncode == 0, result.stdout + result.stderr
    assert (tmp / "out" / "ecran" / "jauge.bin").is_file()


# ECRAN/EcranJauge is a deliberately old-format id (the format that was removed).
def test_old_format_id_is_refused_by_only(env) -> None:
    _, _, tmp = env
    examples = tmp / "examples"
    sketch(examples, "ECRAN", "EcranJauge")
    result = run(env, examples, tmp / "out", "--only", "ECRAN/EcranJauge")
    assert result.returncode != 0
    assert "FAIL ECRAN/EcranJauge" in result.stdout


def test_compilation_error_fails_and_names_the_sketch(env) -> None:
    _, _, tmp = env
    examples = tmp / "examples"
    sketch(examples, "io", "leds-boutons")
    broken = sketch(examples, "io", "melodie")
    (broken / "FAIL").write_text("")
    result = run(env, examples, tmp / "out")
    assert result.returncode != 0
    assert "FAIL io/melodie" in result.stdout
    assert "broken" in result.stdout
    # The message names the file of the repository, not its copy.
    assert f"{broken}/melodie.ino:3:1" in result.stdout
    assert "Failed: 1" in result.stdout


def test_stale_bin_is_not_kept_when_compilation_fails(env) -> None:
    _, _, tmp = env
    examples = tmp / "examples"
    broken = sketch(examples, "io", "melodie")
    (broken / "FAIL").write_text("")
    stale = tmp / "out" / "io" / "melodie.bin"
    stale.parent.mkdir(parents=True)
    stale.write_text("old")
    assert run(env, examples, tmp / "out").returncode != 0
    assert not stale.exists()


def test_no_sketch_is_an_error(env) -> None:
    _, _, tmp = env
    (tmp / "examples").mkdir()
    result = run(env, tmp / "examples", tmp / "out")
    assert result.returncode != 0
    assert "no sketch" in result.stdout + result.stderr


def test_lib_install_is_retried_after_updating_a_stale_index(env) -> None:
    environment, log, tmp = env
    environment["FAKE_STALE_INDEX"] = "1"
    examples = tmp / "examples"
    sketch(examples, "io", "leds-boutons")
    result = run(env, examples, tmp / "out")
    assert result.returncode == 0, result.stdout + result.stderr
    lines = [line for line in log.read_text().splitlines() if line.startswith("lib ")]
    ble = f"lib install STM32duinoBLE@{VERSIONS['STM32duinoBLE']}"
    assert lines[:3] == [ble, "lib update-index", ble]


def test_only_compiles_the_listed_sketches(env) -> None:
    _, _, tmp = env
    examples = tmp / "examples"
    sketch(examples, "io", "leds-boutons")
    sketch(examples, "io", "melodie")
    out = tmp / "out"
    result = run(env, examples, out, "--only", "io/melodie")
    assert result.returncode == 0, result.stdout + result.stderr
    assert (out / "io" / "melodie.bin").is_file()
    assert not (out / "io" / "leds-boutons.bin").exists()
    assert "Total: 1 | Passed: 1 | Failed: 0" in result.stdout


def test_only_is_repeatable(env) -> None:
    _, _, tmp = env
    examples = tmp / "examples"
    sketch(examples, "io", "leds-boutons")
    sketch(examples, "io", "melodie")
    result = run(env, examples, tmp / "out", "--only", "io/melodie", "--only", "io/leds-boutons")
    assert result.returncode == 0, result.stdout + result.stderr
    assert "Total: 2 | Passed: 2 | Failed: 0" in result.stdout


def test_only_unknown_sketch_fails(env) -> None:
    _, _, tmp = env
    examples = tmp / "examples"
    sketch(examples, "io", "melodie")
    result = run(env, examples, tmp / "out", "--only", "NOPE/Rien")
    assert result.returncode != 0
    assert "FAIL NOPE/Rien" in result.stdout


def test_shard_splits_sketches_across_workers(env) -> None:
    _, _, tmp = env
    examples = tmp / "examples"
    for name in ("a", "b", "c", "d", "e"):
        sketch(examples, "io", name)
    out = tmp / "out"
    r1 = run(env, examples, out, "--shard", "1/2")
    r2 = run(env, examples, out, "--shard", "2/2")
    assert r1.returncode == 0, r1.stdout + r1.stderr
    assert r2.returncode == 0, r2.stdout + r2.stderr
    assert "Total: 3 | Passed: 3 | Failed: 0" in r1.stdout
    assert "Total: 2 | Passed: 2 | Failed: 0" in r2.stdout
    for name in ("a", "b", "c", "d", "e"):
        assert (out / "io" / f"{name}.bin").is_file()


def test_invalid_shard_is_rejected(env) -> None:
    _, _, tmp = env
    examples = tmp / "examples"
    sketch(examples, "io", "a")
    assert run(env, examples, tmp / "out", "--shard", "0/2").returncode == 2
    assert run(env, examples, tmp / "out", "--shard", "3/2").returncode == 2
    assert run(env, examples, tmp / "out", "--shard", "nope").returncode == 2


def test_sketches_of_a_group_share_the_libraries_and_keep_their_own_binary(env) -> None:
    _, log, tmp = env
    examples = tmp / "examples"
    for name in ("a", "b", "c"):
        sketch(examples, "io", name)
    out = tmp / "out"
    assert run(env, examples, out).returncode == 0
    assert log.read_text().splitlines().count("reused") == 2
    for name in ("a", "b", "c"):
        assert (out / "io" / f"{name}.bin").read_text().startswith(f"// {name}\n")


def test_shards_cover_every_sketch_once(env) -> None:
    _, _, tmp = env
    examples = tmp / "examples"
    names = [f"s{i}" for i in range(7)]
    for name in names:
        sketch(examples, "io", name)
    done: list[str] = []
    for k in range(1, 5):
        result = run(env, examples, tmp / "out", "--shard", f"{k}/4")
        assert result.returncode == 0, result.stdout + result.stderr
        done += [line[8:] for line in result.stdout.splitlines() if line.startswith("PASS io/")]
    assert sorted(done) == names
