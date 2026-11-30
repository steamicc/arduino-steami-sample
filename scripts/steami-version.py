#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
"""Choose the STeaMi version to pin in versions.json.

Usage:

    python3 scripts/steami-version.py --released vX.Y.Z [--search FILE]
                                      [--outils FILE] [--write]
                                      [--versions PATH]

--released is the tag of the latest published release of the library: it only
tells whether there is anything new, without asking the Library Manager.
--search is the output of `arduino-cli lib search STeaMi --format json`: the
version to pin is the newest X.Y.Z of the available_versions of the "STeaMi"
library (compared as numbers, 0.10.0 > 0.9.0; pre-releases and any other form
are ignored), even when it is not the latest release: the sample only pins a
version that users can install from the Arduino Library Manager. It prints
lines ready for $GITHUB_OUTPUT:

    state=<up-to-date|new|wait|bump>
    version=X.Y.Z

up-to-date: nothing newer than the pinned version (never go back): the
            released version without --search, else neither the released
            version nor any listed one;
new:        the released version is newer, and no search result to say what
            the Library Manager has;
wait:       the released version is newer, but the Library Manager lists
            nothing newer than the pinned version yet;
bump:       the Library Manager lists a newer version; version= is that
            version, the newest listed one. With --write, only the value of
            "STeaMi" is changed in versions.json (the rest of the file stays
            as it is), and the tool versions of --outils.

version= is the version to pin on bump, the released version otherwise.

--outils is the outils.json of arduino-steami-lib at the tag of the version to
pin, when that tag has one (the older tags have none): the tool versions the library
compiles its examples with. On bump, three of them go with STeaMi, in the same
write: "core" takes "stm32duino", "STM32duinoBLE" takes "STM32duinoBLE" and
"arduino-cli" takes "arduino-cli" (the other keys are not used here). Each
tool whose version changes adds a line after version=:

    tool=<key of versions.json> <pinned version> <new version>

A file that misses one of these three keys or gives anything else than X.Y.Z
for one of them is an error, checked before anything is written.
"""

from __future__ import annotations

import argparse
import importlib.util
import json
import re
import sys
from pathlib import Path

HERE = Path(__file__).resolve().parent
KEY = "STeaMi"
# Key of versions.json <- key of outils.json in arduino-steami-lib.
TOOLS = {"core": "stm32duino", "STM32duinoBLE": "STM32duinoBLE", "arduino-cli": "arduino-cli"}


def _load_versions_module():
    spec = importlib.util.spec_from_file_location("versions", HERE / "versions.py")
    module = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(module)
    return module


def triplet(text: str) -> tuple[int, int, int]:
    """Return (major, minor, patch) of "X.Y.Z" or "vX.Y.Z"; ValueError otherwise."""
    match = re.fullmatch(r"v?(\d+)\.(\d+)\.(\d+)", text.strip())
    if not match:
        raise ValueError(f"not a version X.Y.Z: {text!r}")
    return tuple(int(part) for part in match.groups())  # type: ignore[return-value]


def available_versions(search: dict) -> list[str]:
    """Return the available_versions of the library named exactly "STeaMi"."""
    for library in search.get("libraries", []):
        if library.get("name") == KEY:
            if "available_versions" not in library:
                raise ValueError(f'no "available_versions" for "{KEY}" in the search output')
            return list(library["available_versions"])
    raise ValueError(f'library "{KEY}" not found in the search output')


def newest(available: list[str]) -> str | None:
    """Return the newest X.Y.Z of available (as numbers), None if there is none."""
    stable = []
    for version in available:
        try:
            stable.append((triplet(version), version.strip().removeprefix("v")))
        except ValueError:
            continue
    return max(stable)[1] if stable else None


def decide(released: str, pinned: str, available: list[str] | None) -> tuple[str, str]:
    """Return (state, version): see the docstring of the module."""
    version = released.strip().removeprefix("v")
    if available is not None:
        listed = newest(available)
        if listed is not None and triplet(listed) > triplet(pinned):
            return "bump", listed
    if triplet(released) <= triplet(pinned):
        return "up-to-date", version
    return ("new" if available is None else "wait"), version


def appliquer_outils(versions: dict, outils: dict | None) -> dict:
    """Return versions with the tool versions of outils.json (None: unchanged).

    ValueError when outils misses one of the keys of TOOLS or gives anything
    else than X.Y.Z for one of them.
    """
    result = dict(versions)
    if outils is None:
        return result
    if not isinstance(outils, dict):
        raise ValueError("outils.json is not a JSON object")
    for key, source in TOOLS.items():
        if source not in outils:
            raise ValueError(f'"{source}" not found in outils.json')
        value = outils[source]
        if not isinstance(value, str) or not re.fullmatch(r"\d+\.\d+\.\d+", value):
            raise ValueError(f'"{source}" in outils.json is not a version X.Y.Z: {value!r}')
        result[key] = value
    return result


def write_versions(path: Path, changes: dict[str, str]) -> None:
    """Replace the value of each key of changes, and nothing else, in versions.json."""
    text = path.read_text(encoding="utf-8")
    for key, value in changes.items():
        pattern = re.compile(r'("' + re.escape(key) + r'"\s*:\s*")[^"]*(")')
        text, count = pattern.subn(lambda m, value=value: m.group(1) + value + m.group(2), text)
        if count != 1:
            raise ValueError(f'"{key}" not found exactly once in {path}')
    path.write_text(text, encoding="utf-8")


def load_outils(path: Path) -> dict:
    """Return the content of outils.json; ValueError when it is not JSON."""
    try:
        return json.loads(path.read_text(encoding="utf-8"))
    except json.JSONDecodeError as error:
        raise ValueError(f"outils.json ({path}) is not JSON: {error}") from error


def main(argv: list[str]) -> int:
    versions = _load_versions_module()
    parser = argparse.ArgumentParser(description=__doc__.split("\n")[0])
    parser.add_argument("--released", required=True, help="tag of the published release")
    parser.add_argument("--search", type=Path, help="arduino-cli lib search JSON output")
    parser.add_argument(
        "--outils", type=Path, help="outils.json of arduino-steami-lib at the tag to pin"
    )
    parser.add_argument("--write", action="store_true", help="write the version on bump")
    parser.add_argument("--versions", type=Path, default=versions.VERSIONS_FILE)
    args = parser.parse_args(argv)

    try:
        triplet(args.released)
        current = versions.load(args.versions)
        pinned = current[KEY]
        outils = None
        if args.outils is not None:
            outils = load_outils(args.outils)
        # Checked whatever the state: a wrong file fails loudly at once.
        with_tools = appliquer_outils(current, outils)
        available = None
        if args.search is not None:
            available = available_versions(json.loads(args.search.read_text(encoding="utf-8")))
        state, version = decide(args.released, pinned, available)
        tools = []
        if state == "bump":
            changes = {KEY: version}
            for key in TOOLS:
                if with_tools.get(key) != current.get(key):
                    changes[key] = with_tools[key]
                    tools.append(f"tool={key} {current.get(key)} {with_tools[key]}")
            if args.write:
                write_versions(args.versions, changes)
    except (ValueError, KeyError, OSError) as error:
        print(f"error: {error}", file=sys.stderr)
        return 2

    print(f"state={state}")
    print(f"version={version}")
    for line in tools:
        print(line)
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
