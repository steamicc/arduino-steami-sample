#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
"""Keep the copies of the common modules identical to their reference.

`modules/*.h` and `modules/*.cpp` hold the reference copy of the files shared by
several sketches. arduino-cli compiles the folder of a sketch only, so every
sketch that needs a module holds its own copy: any file of the same name in
`examples/` is a copy of the reference.

Usage: sync-modules.py [--check] [ROOT]    (default ROOT: the repository root)

  --check   change nothing: list the copies that differ and exit with 1.
  (none)    overwrite the differing copies with the reference.

A sketch that holds a `.cpp` without its `.h`, or the reverse, is an error in
both cases. The standard library only.
"""

from __future__ import annotations

import shutil
import sys
from pathlib import Path


def references(root: Path) -> list[Path]:
    folder = root / "modules"
    return sorted([*folder.glob("*.h"), *folder.glob("*.cpp")])


def copies(root: Path, name: str) -> list[Path]:
    return sorted((root / "examples").glob(f"*/*/{name}"))


def missing_files(root: Path) -> list[Path]:
    """The other half (.h or .cpp) of a module that a sketch holds in part."""
    missing = []
    for reference in references(root):
        for other in references(root):
            if other.stem == reference.stem and other != reference:
                for copy in copies(root, reference.name):
                    if not (copy.parent / other.name).is_file():
                        missing.append(copy.parent / other.name)
    return missing


def differing_copies(root: Path) -> list[tuple[Path, Path]]:
    """(reference, copy) for every copy whose content differs from the reference."""
    return [
        (reference, copy)
        for reference in references(root)
        for copy in copies(root, reference.name)
        if copy.read_bytes() != reference.read_bytes()
    ]


def main(argv: list[str]) -> int:
    args = argv[1:]
    check = "--check" in args
    args = [a for a in args if a != "--check"]
    if len(args) > 1:
        print("Usage: sync-modules.py [--check] [ROOT]", file=sys.stderr)
        return 2
    root = (Path(args[0]) if args else Path(__file__).resolve().parent.parent).resolve()

    missing = missing_files(root)
    for path in missing:
        print(f"{path.relative_to(root)}: missing")
    differing = differing_copies(root)
    for reference, copy in differing:
        name = copy.relative_to(root)
        if check:
            print(f"{name}: differs from {reference.relative_to(root)}")
        else:
            shutil.copyfile(reference, copy)
            print(f"{name}: updated from {reference.relative_to(root)}")
    if differing and check:
        print(
            f"{len(differing)} copy(ies) differ from modules/: edit the reference in "
            "modules/ and run `python3 scripts/sync-modules.py`.",
            file=sys.stderr,
        )
    if missing or (differing and check):
        return 1
    print("All the copies of the common modules are identical.")
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv))
