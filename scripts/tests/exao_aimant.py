# SPDX-License-Identifier: GPL-3.0-or-later
"""Run the sketches of examples/exao/ that use the Jacdac Magnet Sensor, in a simulated world.

The whole .ino is compiled with g++ on the fakes of natifs/aimant/ (virtual clock, screen, buttons,
magnet, distance sensor) and on the real releve.cpp. The worlds are those of the tests of the twin
programs, in micropython-steami-sample (scripts/tests/test_pendule.py and the others).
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
MAX_LINE = 14  # characters per title or subtitle line: whole on 240 px and on 128 px
LONG_OK = ("A : sans fichier",)  # page « Autre fichier » of releve.cpp


@functools.lru_cache(maxsize=None)
def program(sketch: str, name: str) -> Path:
    """Compile examples/exao/<sketch>/ once; `name` selects its calls in programme.cpp."""
    folder = Path(tempfile.mkdtemp(prefix="exao-"))
    atexit.register(shutil.rmtree, folder, ignore_errors=True)
    source = EXAO / sketch
    includes = [f"-I{NATIVE / 'aimant'}", f"-I{NATIVE / 'faux'}", f"-I{source}"]
    build = subprocess.run(
        [
            "g++", *FLAGS, *SANITIZERS, *includes, f"-D{name}",
            f'-DSKETCH="{source / sketch}.ino"',
            str(NATIVE / "aimant" / "programme.cpp"), str(source / "releve.cpp"),
            "-o", str(folder / "programme"),
        ],
        capture_output=True,
        text=True,
    )  # fmt: skip
    assert build.returncode == 0, build.stderr
    return folder / "programme"


def execute(path: Path, args: list[str], text: str) -> str:
    result = subprocess.run([path, *args], input=text.encode(), capture_output=True, timeout=60)
    assert result.returncode == 0, result.stdout.decode() + result.stderr.decode()
    return result.stdout.decode()


def calculate(path: Path, calls: list[str]) -> list[str]:
    """The results of the calculation functions of the sketch, one per call."""
    return execute(path, ["calcul"], "\n".join(calls) + "\n").splitlines()


class World:
    """`magnet`: arrivals of the magnet; `presses`: presses of A; `unplugged`: periods without the
    module; `distance`: function of the time giving mm, -1 without a target. Times in ms.
    """

    def __init__(self, magnet=(), presses=(100,), limit_ms=60000, unplugged=(), distance=None):
        self.magnet = magnet
        self.presses = presses
        self.limit_ms = limit_ms
        self.unplugged = unplugged
        self.distance = distance
        self.disk = True
        self.disk_fails = False
        self.chip = True
        self.never_ready = False
        self.search_ms = 600  # the first call to a module looks for the Jacdac bus
        self.write_ms = 300
        self.show_ms = (0, 100)  # before and after the date given to the page
        self.period_ms = 200  # between two measures of the distance sensor
        self.presses_b = ()
        self.held_a = self.held_b = ()  # periods; held from before the start, it is not a press
        self.lines = []  # the file, before then after the run

    def settings(self) -> str:
        def numbers(values):
            return " ".join(str(v) for v in values)

        text = [
            f"limit {self.limit_ms}",
            f"search {self.search_ms}",
            f"show {numbers(self.show_ms)}",
            f"write {self.write_ms}",
            f"chip {int(self.chip)}",
            f"never_ready {int(self.never_ready)}",
            f"magnet {numbers(self.magnet)}",
            f"period {self.period_ms}",
            f"presses {numbers(self.presses)}",
            f"presses_b {numbers(self.presses_b)}",
            f"held_a {numbers(t for period in self.held_a for t in period)}",
            f"held_b {numbers(t for period in self.held_b for t in period)}",
            f"unplugged {numbers(t for period in self.unplugged for t in period)}",
        ]
        if self.distance is not None:
            text.append(f"distances {numbers(self.distance(t) for t in range(self.limit_ms + 1))}")
        if not self.disk:
            text.append("no_disk")
        if self.disk_fails:
            text.append("refused")
        if self.lines:
            text.append("file")
            text.extend(self.lines)
        return "\n".join(text) + "\n"

    def run(self, path: Path) -> World:
        out = execute(path, [], self.settings())
        head, _, rest = out.partition("\nconsole\n")
        self.console, _, content = rest.partition("file\n")
        self.lines = content.splitlines()
        self.pages = []  # (time, texts)
        for line in head.splitlines():
            key, *fields = line.split("\t")
            if key == "page":
                self.pages.append((int(fields[0]), fields[1:]))
                self.check_width(fields[1:])
            elif key == "reads":
                self.blocked_reads = int(fields[0])
            else:
                self.name = fields[0]
        return self

    @staticmethod
    def check_width(page: list[str]) -> None:
        for text in [page[0], *page[2:]]:  # page[1] is the big value
            assert len(text) <= MAX_LINE or text in LONG_OK, f"too long: {text!r}"

    def rows(self) -> list[list[str]]:
        return [line.split(";") for line in self.lines[1:] if line]

    def shown(self) -> list[list[str]]:
        return [page for _, page in self.pages]

    def last(self) -> list[str]:
        return self.pages[-1][1]

    def texts(self) -> list[str]:
        return [text for page in self.shown() for text in page]

    def when(self, text: str) -> int:
        """The time of the first page that shows `text`."""
        return next(t for t, page in self.pages if text in page)
