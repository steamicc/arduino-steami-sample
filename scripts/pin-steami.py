#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
"""Pin in versions.json what goes with a version of the STeaMi library.

Usage:

    python3 scripts/pin-steami.py    # VERSION from EPINGLAGE_VERSION

Run by steamicc/epinglages (.github/epinglages.json) once "STeaMi" is written,
with EPINGLAGE_VERSION (X.Y.Z) and EPINGLAGE_NOTE (a file: its text goes to the
pull request) in the environment. To pin a version by hand, write "STeaMi" in
versions.json and run it with EPINGLAGE_VERSION. It writes:

- "STeaMi_commit": the commit of the tag vX.Y.Z of steamicc/arduino-steami, the
  repository of the Arduino package. scripts/compile-examples.sh compiles with
  the package at that commit;
- "core", "STM32duinoBLE" and "arduino-cli": the versions the library compiles
  its own examples with, from outils.json of arduino-steami-lib at the same tag.

A tag or an outils.json that cannot be read, or a version that is not X.Y.Z,
is an error and nothing is written.
"""

from __future__ import annotations

import json
import os
import re
import subprocess
import sys
import time
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
import versions

PACKAGE = "steamicc/arduino-steami"
LIBRARY = "steamicc/arduino-steami-lib"
# Key of versions.json <- key of outils.json.
TOOLS = {"core": "stm32duino", "STM32duinoBLE": "STM32duinoBLE", "arduino-cli": "arduino-cli"}
NUMBERS = re.compile(r"\d+\.\d+\.\d+")


def github(path: str) -> str:
    """Return the raw answer of the GitHub API, tried three times."""
    command = ["gh", "api", "-H", "Accept: application/vnd.github.raw+json", path]
    for wait in (5, 10, None):
        result = subprocess.run(command, capture_output=True, text=True, check=False)
        if result.returncode == 0:
            return result.stdout
        if wait is None or "HTTP 404" in result.stderr:
            break
        time.sleep(wait)
    raise ValueError(f"cannot read {path}: {result.stderr.strip()}")


def pins(version: str) -> dict[str, str]:
    """Return the values of versions.json that go with a version of STeaMi."""
    if not NUMBERS.fullmatch(version):
        raise ValueError(f"not a version X.Y.Z: {version!r}")
    commit = json.loads(github(f"repos/{PACKAGE}/commits/refs/tags/v{version}"))["sha"]
    if not re.fullmatch(r"[0-9a-f]{40}", commit):
        raise ValueError(f"not a commit: {commit!r}")
    outils = json.loads(github(f"repos/{LIBRARY}/contents/outils.json?ref=refs/tags/v{version}"))
    found = {"STeaMi_commit": commit}
    for key, source in TOOLS.items():
        value = outils.get(source)
        if not isinstance(value, str) or not NUMBERS.fullmatch(value):
            raise ValueError(f'"{source}" of outils.json is not a version X.Y.Z: {value!r}')
        found[key] = value
    return found


def main() -> int:
    version = os.environ.get("EPINGLAGE_VERSION", "")
    try:
        data = versions.load()
        if data["STeaMi"] != version:
            raise ValueError(f"versions.json pins STeaMi {data['STeaMi']}, not {version!r}")
        found = pins(version)
    except (ValueError, KeyError, AttributeError, OSError) as error:
        print(f"error: {error}", file=sys.stderr)
        return 1
    changed = [f"`{key}` {data[key]} → {found[key]}" for key in TOOLS if data[key] != found[key]]
    text = json.dumps({**data, **found}, indent=2, ensure_ascii=False) + "\n"
    versions.VERSIONS_FILE.write_text(text, encoding="utf-8")
    note = os.environ.get("EPINGLAGE_NOTE")
    if changed and note:
        with open(note, "a", encoding="utf-8") as file:
            file.write(f"Tools of the library at v{version}: {', '.join(changed)}.\n")
    return 0


if __name__ == "__main__":
    sys.exit(main())
