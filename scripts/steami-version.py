#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
"""Choose the STeaMi version to pin in versions.json.

Usage:

    python3 scripts/steami-version.py --released vX.Y.Z [--search FILE]
                                      [--write] [--versions PATH]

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
            as it is).

version= is the version to pin on bump, the released version otherwise.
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


def write_version(path: Path, version: str) -> None:
    """Replace the value of "STeaMi", and nothing else, in versions.json."""
    text = path.read_text(encoding="utf-8")
    pattern = re.compile(r'("' + KEY + r'"\s*:\s*")[^"]*(")')
    new_text, count = pattern.subn(lambda m: m.group(1) + version + m.group(2), text)
    if count != 1:
        raise ValueError(f'"{KEY}" not found exactly once in {path}')
    path.write_text(new_text, encoding="utf-8")


def main(argv: list[str]) -> int:
    versions = _load_versions_module()
    parser = argparse.ArgumentParser(description=__doc__.split("\n")[0])
    parser.add_argument("--released", required=True, help="tag of the published release")
    parser.add_argument("--search", type=Path, help="arduino-cli lib search JSON output")
    parser.add_argument("--write", action="store_true", help="write the version on bump")
    parser.add_argument("--versions", type=Path, default=versions.VERSIONS_FILE)
    args = parser.parse_args(argv)

    try:
        triplet(args.released)
        pinned = versions.load(args.versions)[KEY]
        available = None
        if args.search is not None:
            available = available_versions(json.loads(args.search.read_text(encoding="utf-8")))
        state, version = decide(args.released, pinned, available)
        if args.write and state == "bump":
            write_version(args.versions, version)
    except (ValueError, KeyError, OSError) as error:
        print(f"error: {error}", file=sys.stderr)
        return 2

    print(f"state={state}")
    print(f"version={version}")
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
