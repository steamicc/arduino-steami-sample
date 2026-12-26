# SPDX-License-Identifier: GPL-3.0-or-later
"""Run the sketches of examples/exao/ that read two Jacdac modules of the same kind.

The whole .ino is compiled with g++ on the fakes of natifs/deux-modules/ (virtual clock, screen,
buttons, Jacdac modules) and on the real releve.cpp. The worlds are those of the tests of the twin
programs, in micropython-steami-sample (test_isolation_maquette.py and test_panneau_oriente.py).
"""

from __future__ import annotations

import atexit
import functools
import shutil
import subprocess
import tempfile
from pathlib import Path

HERE = Path(__file__).resolve().parent
NATIVE = HERE / "natifs"
EXAO = HERE.parents[1] / "examples" / "exao"

FLAGS = ["-std=gnu++17", "-Wall", "-Wextra", "-Werror", "-g"]
SANITIZERS = ["-fsanitize=address,undefined", "-fno-sanitize-recover=all"]

HAS_COMPILER = shutil.which("g++") is not None
FOREVER = 1 << 40
MAX_BYTES = 16000  # the real limit of releve.cpp
MAX_LINE = 14  # characters per title or subtitle line: whole on 240 px and on 128 px
LONG_OK = ("A : sans fichier",)  # question page of releve.cpp: whole on 240 px only


@functools.cache
def program(sketch: str, *defines: str) -> Path:
    """Compile examples/exao/<sketch>/ once."""
    folder = Path(tempfile.mkdtemp(prefix="exao-"))
    atexit.register(shutil.rmtree, folder, ignore_errors=True)
    source = EXAO / sketch
    includes = [f"-I{NATIVE / 'deux-modules'}", f"-I{NATIVE / 'faux'}", f"-I{source}"]
    command = ["g++", *FLAGS, *SANITIZERS, *includes, *[f"-D{name}" for name in defines]]
    command += [f'-DSKETCH="{source / sketch}.ino"']
    command += [str(NATIVE / "deux-modules" / "programme.cpp"), str(source / "releve.cpp")]
    command += ["-o", str(folder / "programme")]
    build = subprocess.run(command, capture_output=True, text=True, check=False)
    assert build.returncode == 0, build.stderr
    return folder / "programme"


def execute(path: Path, args: list[str], text: str) -> str:
    result = subprocess.run(
        [path, *args], input=text.encode(), capture_output=True, timeout=60, check=False
    )
    assert result.returncode == 0, result.stdout.decode()[-2000:] + result.stderr.decode()
    return result.stdout.decode()


def flat(pairs) -> str:
    return " ".join(str(value) for pair in pairs for value in pair)


class World:
    """What both sketches share. Times in ms since the power-up; periods are (from, to)."""

    def __init__(self, presses=(), limit_ms=60000) -> None:
        self.presses = sorted(presses)  # (ms, button)
        self.limit_ms = limit_ms
        self.before_wrap = 20000  # millis() passes its limit that long after the power-up
        self.write_ms = self.read_ms = self.show_ms = 0
        self.held_b = ()
        self.disk = True
        self.fails = ()  # the writes are refused
        self.good_reads = None  # sector reads before the errors
        self.lines = []  # the file, before then after the run

    def settings(self) -> list[str]:
        """One setting of programme.cpp per line; a sketch adds its modules."""
        text = [
            f"limit {self.limit_ms}",
            f"before_wrap {self.before_wrap}",
            f"write {self.write_ms}",
            f"read {self.read_ms}",
            f"show {self.show_ms}",
            f"held_b {flat(self.held_b)}",
            f"refused {flat(self.fails)}",
        ]
        for button in ("A", "B", "LEFT", "RIGHT"):
            times = " ".join(str(at) for at, name in self.presses if name == button)
            text.append(f"press {button} {times}")
        if self.good_reads is not None:
            text.append(f"good_reads {self.good_reads}")
        if not self.disk:
            text.append("no_disk")
        return text

    def run(self, path: Path):
        text = self.settings()
        if self.lines:
            text += ["file", *self.lines]
        head, _, rest = execute(path, [], "\n".join(text) + "\n").partition("\nconsole\n")
        self.console, _, content = rest.partition("file\n")
        self.lines = content.splitlines()
        self.events = {}  # kind -> [(time, texts)]
        for line in head.splitlines():
            kind, time, *texts = line.split("\t")
            self.events.setdefault(kind, []).append((int(time), texts))
        self.pages = self.events["page"]
        for _, (title, _value, *details) in self.pages:
            for shown in (title, *details):
                assert len(shown) <= MAX_LINE or shown in LONG_OK, f"too long: {shown!r}"
        self.asleep = self.events["asleep"][0][0]
        self.sectors = self.events["sectors"][0][0]
        self.name = self.events["name"][0][1][0]
        return self

    def data(self) -> str:
        return "".join(line + "\n" for line in self.lines)

    def rows(self) -> list[list[str]]:
        return [line.split(";") for line in self.lines[1:] if line]

    def page_at(self, ms: int) -> list[str]:
        return [texts for at, texts in self.pages if at <= ms][-1]
