# SPDX-License-Identifier: GPL-3.0-or-later
"""Run a sketch of examples/exao/ in a world written in Python.

The whole .ino is compiled with g++ on the fakes of natifs/monde/ and on the real releve.cpp, then
loaded with ctypes: each call of the sketch to the board comes to a method of `World`. A world can
so be the same as in the tests of the twin program of micropython-steami-sample.
"""

from __future__ import annotations

import atexit
import ctypes
import functools
import math
import re
import shutil
import subprocess
import tempfile
from pathlib import Path

HERE = Path(__file__).resolve().parent
NATIVE = HERE / "natifs" / "monde"
EXAO = HERE.parents[1] / "examples" / "exao"
NAN = float("nan")
TICKS_PERIOD = 1 << 32  # millis() wraps there
MAX_BYTES = 16000  # the limit of releve.cpp

HAS_COMPILER = shutil.which("g++") is not None
# Hidden symbols: two copies of the library, loaded together, must not share their variables.
FLAGS = [
    "-std=gnu++17", "-Wall", "-Wextra", "-Werror", "-g", "-O1", "-shared", "-fPIC",
    "-fvisibility=hidden", "-fno-gnu-unique", "-fsanitize=undefined", "-fno-sanitize-recover=all",
]  # fmt: skip

MAX_LINE = 14  # characters per title or subtitle line: whole on 240 px and on 128 px
LONG_OK = ("A : sans fichier",)  # page « Autre fichier » of releve.cpp
BUTTONS = ("", "A", "B", "MENU", "UP", "DOWN", "LEFT", "RIGHT")

INT, UINT, TEXT, REAL = ctypes.c_int, ctypes.c_uint32, ctypes.c_char_p, ctypes.c_double
HOOKS = {  # result, then arguments: as struct Hooks in natifs/monde/Arduino.h
    "millis": (UINT,),
    "advance": (None, UINT),
    "pressed": (INT, INT),
    "held": (INT, INT),
    "pin_low": (INT,),
    "page": (None, TEXT),
    "print": (None, TEXT),
    "file_name": (INT, TEXT),
    "file_write": (INT, TEXT),
    "file_clear": (INT,),
    "file_sector": (INT, INT, ctypes.POINTER(ctypes.c_uint8)),
    "light": (REAL,),
    "moisture": (REAL,),
    "set_fast": (INT,),
    "distance": (INT,),
    "relay_known": (INT,),
    "relay_order": (None, INT),
    "relay_state": (INT,),
    "watchdog": (None, UINT),
}
TYPES = {name: ctypes.CFUNCTYPE(*types) for name, types in HOOKS.items()}


class Hooks(ctypes.Structure):
    _fields_ = list(TYPES.items())


class Stop(Exception):
    """Ends the simulated program."""


@functools.cache
def library(sketch: str, settings: tuple = ()) -> Path:
    """Compile examples/exao/<sketch>/ once, with other values for some of its settings."""
    folder = Path(tempfile.mkdtemp(prefix="exao-"))
    atexit.register(shutil.rmtree, folder, ignore_errors=True)
    shutil.copytree(EXAO / sketch, folder / sketch)
    source = folder / sketch / f"{sketch}.ino"
    text = source.read_text(encoding="utf-8")
    for name, value in settings:
        text, n = re.subn(rf"(?m)^(const \w+ {name} =) [^;]+;", rf"\1 {value};", text)
        assert n == 1, name
    source.write_text(text, encoding="utf-8")
    build = subprocess.run(
        [
            "g++", *FLAGS, f"-I{NATIVE}", f"-I{folder / sketch}",
            f"-D{sketch.upper().replace('-', '_')}", f'-DSKETCH="{source}"',
            str(NATIVE / "programme.cpp"), str(folder / sketch / "releve.cpp"),
            "-o", str(folder / "programme.so"),
        ],
        capture_output=True,
        text=True,
        check=False,
    )  # fmt: skip
    assert build.returncode == 0, build.stderr
    return folder / "programme.so"


def load(sketch: str, settings=()) -> ctypes.CDLL:
    """The program in its state of power-up: a new copy, as the same file would be loaded once."""
    path = library(sketch, tuple(dict(settings).items()))
    with tempfile.NamedTemporaryFile(dir=path.parent, suffix=".so") as copy:
        shutil.copyfile(path, copy.name)
        return ctypes.CDLL(copy.name)


def setting(sketch: str, name: str) -> float:
    text = (EXAO / sketch / f"{sketch}.ino").read_text(encoding="utf-8")
    return float(re.search(rf"(?m)^const \w+ {name} = (-?[\d.]+);", text).group(1))


def header(sketch: str) -> str:
    """The comment at the top of the sketch, on one line."""
    text = (EXAO / sketch / f"{sketch}.ino").read_text(encoding="utf-8")
    lines = text.split("\n\n#include", 1)[0].splitlines()
    return " ".join(" ".join(line.removeprefix("//") for line in lines).split())


class World:
    """The clock, the buttons, the screen, the console and the file. Times in ms."""

    file = ""  # the name that the sketch must give

    def __init__(self, events=(), limit_ms=60000, start=0):
        self.now = 0
        self.start = start  # value of millis() at power-up
        self.events = sorted(events)  # (ms, button)
        self.tap_ms = 100  # how long A stays down
        self.limit_ms = limit_ms
        self.pages = []  # (time, texts)
        self.show_ms = 0
        self.console = []
        self.lines = []
        self.disk = True
        self.fails = []  # (from, to): the writes are refused
        self.write_ms = 0
        self.read_at = None
        self.asleep = 0  # longest time without a read of A

    def run(self, sketch: str, settings=()) -> World:
        self.presses = [at for at, button in self.events if button == "A"]
        over, errors = ctypes.c_int(0), []

        def guarded(method, result):
            def call(*args):
                try:
                    return method(*args)
                except BaseException as error:  # noqa: BLE001 (ctypes would only print it)
                    if not over.value:
                        errors.append(error)
                        over.value = 1
                    return None if result is None else result(0).value

            return call

        hooks = Hooks(
            *(TYPES[name](guarded(getattr(self, name), HOOKS[name][0])) for name in HOOKS)
        )
        load(sketch, settings).run(ctypes.byref(hooks), ctypes.byref(over))
        if not isinstance(errors[0], Stop):
            raise errors[0]
        return self

    # What the tests read

    def data(self):
        return "".join(line + "\n" for line in self.lines)

    def rows(self):
        return [line.split(";") for line in self.data().split("\n")[1:] if line]

    def page_at(self, ms):
        return [texts for at, texts in self.pages if at <= ms][-1]

    def pages_between(self, a, b):
        return [texts for at, texts in self.pages if a <= at < b]

    # What the sketch calls

    def millis(self):
        return (self.start + self.now) % TICKS_PERIOD

    def advance(self, ms):
        self.now += ms
        if self.now > self.limit_ms:
            raise Stop

    def _a_is_read(self):
        if self.read_at is not None:
            self.asleep = max(self.asleep, self.now - self.read_at)
        self.read_at = self.now

    def pressed(self, button):
        """A press is kept until it is read, as with the interrupts of the board."""
        name = BUTTONS[button]
        if name == "A":
            self._a_is_read()
        due = [e for e in self.events if e[1] == name and e[0] <= self.now]
        self.events = [e for e in self.events if e not in due]
        return bool(due)

    def held(self, button):
        return False

    def pin_low(self):
        self._a_is_read()
        return any(at <= self.now < at + self.tap_ms for at in self.presses)

    def page(self, texts):
        page = texts.decode().split("\t")
        for text in [page[0], *page[2:]]:  # page[1] is the big value
            assert len(text) <= MAX_LINE or text in LONG_OK, f"too long: {text!r}"
        self.pages.append((self.now, page))
        self.advance(self.show_ms)

    def print(self, text):
        self.console.append(text.decode())

    def file_name(self, name):
        assert name.decode() == self.file
        return self.disk

    def file_write(self, text):
        self.advance(self.write_ms)
        if any(a <= self.now < b for a, b in self.fails):
            return False
        text = text.decode()
        assert text.endswith("\n")
        self.lines.append(text[:-1])
        return True

    def file_clear(self):
        self.lines.clear()
        return True

    def file_sector(self, number, out):
        if not self.disk:
            return False
        sector = self.data().encode()[number * 256 : (number + 1) * 256].ljust(256, b"\xff")
        ctypes.memmove(out, sector, 256)
        return True

    def set_fast(self):
        return True

    def distance(self):
        return -1

    def light(self):
        return NAN

    def moisture(self):
        return NAN

    def relay_known(self):
        return False

    def relay_order(self, closed):
        raise AssertionError("no relay")

    def relay_state(self):
        return -1

    def watchdog(self, us):
        pass


FOREVER = math.inf
