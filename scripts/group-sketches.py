#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
"""Group the sketches that use the same libraries, in the same order.

arduino-cli keeps the compiled libraries of a build folder only while the list
of libraries, order included, stays the same: otherwise it builds them all
again ("The list of included libraries has been changed"). Sketches of one
group can therefore share a build folder (scripts/compile-examples.sh).

The order is the one in which the headers appear when the includes are followed
from the .ino file. Conditional includes are not evaluated: a wrong group costs
time, never a wrong binary, because arduino-cli does its own detection.

Usage:

    printf '%s\\n' page/example ... | \\
        python3 scripts/group-sketches.py --examples examples LIBRARIES_DIR...

LIBRARIES_DIR holds one folder per library; the first folder that has a header
wins. Prints "<group>\\t<page/example>" lines sorted by group, then by id. A
sketch that uses no library, or that does not exist, is in the group "none";
one with its own compiler options (build_opt.h, hal_conf_extra.h) or with
several source files is alone ("alone-<page>-<example>").
"""

from __future__ import annotations

import argparse
import functools
import re
import sys
from pathlib import Path

INCLUDE = re.compile(r'^[ \t]*#[ \t]*include[ \t]*[<"]([^>"\n]+)[>"]', re.MULTILINE)
SOURCES = {".c", ".cpp", ".S"}
# Files that change how the core and the libraries are compiled: arduino-cli
# does not see it, so such a sketch shares its build folder with no other.
OPTIONS = ("build_opt.h", "hal_conf_extra.h")


@functools.cache
def includes(path: Path) -> tuple[str, ...]:
    return tuple(INCLUDE.findall(path.read_text(encoding="utf-8", errors="replace")))


def headers(library_dirs: list[Path]) -> dict[str, tuple[str, Path]]:
    """Map each header, as it is included, to (library name, file)."""
    found: dict[str, tuple[str, Path]] = {}
    for library_dir in library_dirs:
        if not library_dir.is_dir():
            continue
        for library in sorted(p for p in library_dir.iterdir() if p.is_dir()):
            root = library / "src" if (library / "src").is_dir() else library
            for header in sorted(root.rglob("*.h")):
                name = header.relative_to(root).as_posix()
                found.setdefault(name, (library.name, header))
    return found


def group(sketch: Path, known: dict[str, tuple[str, Path]]) -> str:
    """Return the libraries of a sketch folder, in the order they are met."""
    order: list[str] = []
    seen: set[Path] = set()
    main = sketch / f"{sketch.name}.ino"
    if not main.is_file():
        return "none"
    # The objects of a sketch are linked in the order of their names: with several
    # sources, renaming the .ino file, as a shared build folder requires, would
    # give another binary.
    several = any(p.suffix in SOURCES for p in sketch.rglob("*"))
    if several or any((sketch / name).is_file() for name in OPTIONS):
        return f"alone-{sketch.parent.name}-{sketch.name}"

    def visit(path: Path) -> None:
        if path in seen:
            return
        seen.add(path)
        for name in includes(path):
            local = path.parent / name
            if local.is_file():
                visit(local.resolve())
            elif name in known:
                library, header = known[name]
                if library not in order:
                    order.append(library)
                visit(header.resolve())

    visit(main.resolve())
    return "-".join(order) or "none"


def main(argv: list[str]) -> int:
    parser = argparse.ArgumentParser(description=__doc__.split("\n")[0])
    parser.add_argument("--examples", required=True, type=Path)
    parser.add_argument("libraries", nargs="*", type=Path)
    args = parser.parse_args(argv[1:])
    known = headers(args.libraries)
    ids = [line.strip() for line in sys.stdin if line.strip()]
    for name, id_ in sorted((group(args.examples / i, known), i) for i in ids):
        print(f"{name}\t{id_}")
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv))
