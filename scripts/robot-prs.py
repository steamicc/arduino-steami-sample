#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
"""Sort the open bump pull requests of the robot around the version to pin.

Usage:

    python3 scripts/robot-prs.py --version X.Y.Z --prs FILE

Used by .github/workflows/suivre-bibliotheque.yml. --version is the version
the Library Manager lists, as chosen by scripts/steami-version.py. --prs is a
JSON list of the open pull requests of the robot, each with at least "number"
and "headRefName" (the output of `gh pr list --json number,headRefName`,
already filtered on the author). Only the branches fix/steami-X.Y.Z count
(compared as numbers, 0.10.0 > 0.9.0); any other branch is left alone.

It prints lines ready for $GITHUB_OUTPUT:

    newer=<number>       the pull request of the newest version strictly newer
                         than --version, empty if there is none: it is kept,
                         and nothing is opened nor closed (the Library Manager
                         index read by this run is older than the one that
                         gave that pull request, a CDN node not updated yet);
    same=<number>        the pull request on fix/steami-<--version>, empty if
                         there is none;
    older=<n> <n> ...    the pull requests of versions strictly older than
                         --version, the ones a pull request for --version
                         supersedes (empty when newer= is set: nothing is
                         closed then).
"""

from __future__ import annotations

import argparse
import json
import re
import sys
from pathlib import Path

BRANCH = re.compile(r"fix/steami-(\d+)\.(\d+)\.(\d+)")


def triplet(text: str) -> tuple[int, int, int]:
    """Return (major, minor, patch) of "X.Y.Z"; ValueError otherwise."""
    match = re.fullmatch(r"(\d+)\.(\d+)\.(\d+)", text.strip())
    if not match:
        raise ValueError(f"not a version X.Y.Z: {text!r}")
    return tuple(int(part) for part in match.groups())  # type: ignore[return-value]


def sort_prs(version: str, prs: list[dict]) -> dict[str, list[int]]:
    """Return {"newer": [n], "same": [n], "older": [n, ...]}: see the docstring."""
    pinned = triplet(version)
    newer: list[tuple[tuple[int, int, int], int]] = []
    same: list[int] = []
    older: list[int] = []
    for pr in prs:
        number = pr["number"]
        if not isinstance(number, int) or isinstance(number, bool):
            raise TypeError(f"not a pull request number: {number!r}")
        match = BRANCH.fullmatch(pr["headRefName"])
        if not match:
            continue
        found = tuple(int(part) for part in match.groups())
        if found > pinned:
            newer.append((found, number))
        elif found == pinned:
            same.append(number)
        else:
            older.append(number)
    if newer:
        return {"newer": [max(newer)[1]], "same": [], "older": []}
    return {"newer": [], "same": sorted(same)[:1], "older": sorted(older)}


def main(argv: list[str]) -> int:
    parser = argparse.ArgumentParser(description=__doc__.split("\n")[0])
    parser.add_argument("--version", required=True, help="version to pin, X.Y.Z")
    parser.add_argument(
        "--prs", required=True, type=Path, help="JSON list of the robot's pull requests"
    )
    args = parser.parse_args(argv)

    try:
        prs = json.loads(args.prs.read_text(encoding="utf-8"))
        if not isinstance(prs, list):
            raise TypeError("--prs is not a JSON list")
        result = sort_prs(args.version, prs)
    except (ValueError, KeyError, TypeError, OSError) as error:
        print(f"error: {error}", file=sys.stderr)
        return 2

    for key in ("newer", "same", "older"):
        print(f"{key}={' '.join(str(number) for number in result[key])}")
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
