# SPDX-License-Identifier: GPL-3.0-or-later
"""Compile a sketch of examples/exao/ with g++ on fake board layers, and run it in a scenario.

Used by test_temps_reaction.py and test_ensoleillement.py. The fakes and the list of the options of
a scenario are in natifs/reaction-soleil/.
"""

from __future__ import annotations

import subprocess
import tempfile
from pathlib import Path

HERE = Path(__file__).resolve().parent
NATIVE = HERE / "natifs"
EXAMPLES = HERE.parents[1] / "examples" / "exao"

FLAGS = ["-std=gnu++17", "-Wall", "-Wextra", "-Werror", "-g"]
SANITIZERS = ["-fsanitize=address,undefined", "-fno-sanitize-recover=all"]
MAX_LINE = 14  # characters of a title or of a line at the bottom, whole on the two screens
LONG_OK = ("A : sans fichier",)  # question pages of releve.cpp: whole on 240 px only


class Run:
    """What a run did: (time, text) lists by kind of event, and the USB file."""

    def __init__(self, output: str) -> None:
        trace, self.file = output.split("file\n", 1)
        self.events: list[tuple[str, int, str]] = []
        for line in trace.splitlines():
            kind, time, text = line.split(" ", 2)
            self.events.append((kind, int(time), text))
        for page in self.texts("page"):
            title, _, *details = page.split("|")
            for text in (title, *details):
                assert len(text) <= MAX_LINE or text in LONG_OK, f"too long: {text!r}"

    def at(self, kind: str) -> list[tuple[int, str]]:
        return [(time, text) for name, time, text in self.events if name == kind]

    def texts(self, kind: str) -> list[str]:
        return [text for _, text in self.at(kind)]

    def rows(self) -> list[list[str]]:
        return [line.split(";") for line in self.file.split("\n")[1:] if line]

    def page_at(self, ms: int) -> str:
        return [text for time, text in self.at("page") if time <= ms][-1]


class Sketch:
    """The compiled sketch NAME."""

    def __init__(self, name: str) -> None:
        self._folder = tempfile.TemporaryDirectory()
        self._program = Path(self._folder.name) / name
        source = EXAMPLES / name
        includes = [f"-I{NATIVE / 'reaction-soleil'}", f"-I{NATIVE / 'faux'}", f"-I{source}"]
        command = ["g++", *FLAGS, *SANITIZERS, *includes, f'-DSKETCH="{source / name}.ino"']
        command += [str(source / "releve.cpp"), str(NATIVE / "reaction-soleil" / "monde.cpp")]
        command += ["-o", str(self._program)]
        build = subprocess.run(command, capture_output=True, text=True, check=False)
        if build.returncode != 0:
            raise AssertionError(build.stderr)

    def close(self) -> None:
        self._folder.cleanup()

    def run(self, *options: str, file: str | None = None) -> Run:
        arguments = list(options)
        if file is not None:
            path = Path(self._folder.name) / "file.csv"
            path.write_text(file, encoding="utf-8")
            arguments.append(f"file={path}")
        result = subprocess.run(
            [self._program, *arguments], capture_output=True, text=True, timeout=60, check=False
        )
        if result.returncode != 0:
            raise AssertionError(result.stdout[-2000:] + result.stderr)
        return Run(result.stdout)
