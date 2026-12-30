# SPDX-License-Identifier: GPL-3.0-or-later
"""Compile an ExAO motion sketch with g++ and run it on a simulated world (natifs/exao_mouvement/).

The world follows the rules of the MicroPython tests of the same activities
(micropython-steami-sample, scripts/tests/), so that the results can be compared.
"""

from __future__ import annotations

import subprocess
from dataclasses import dataclass, field
from pathlib import Path

from ecran import WIDE, check_page

HERE = Path(__file__).resolve().parent
NATIVE = HERE / "natifs" / "exao_mouvement"
SKETCHES = HERE.parents[1] / "examples" / "exao"

FLAGS = ["-std=gnu++17", "-O1", "-Wall", "-Wextra", "-Werror", "-g"]
SANITIZERS = ["-fsanitize=address,undefined", "-fno-sanitize-recover=all"]
CALCULATIONS = {"position-temps": 1, "ressort": 2}

PERIOD_MS = 38  # of the distance sensor in fast mode


def build(name: str, folder: Path) -> Path:
    """The program of examples/exao/<name>, in `folder`."""
    program = folder / name
    sketch = SKETCHES / name
    command = ["g++", *FLAGS, *SANITIZERS, f"-I{NATIVE}", f"-I{NATIVE.parent / 'faux'}"]
    command += [f"-I{sketch}", f'-DSKETCH="{name}.ino"', f"-DCALC={CALCULATIONS.get(name, 0)}"]
    command += [str(NATIVE / "main.cpp"), *map(str, sorted(sketch.glob("*.cpp")))]
    result = subprocess.run(
        [*command, "-o", str(program)], capture_output=True, text=True, check=False
    )
    assert result.returncode == 0, result.stderr
    return program


class Calculation:
    """The calculation of a sketch, on the series given one by one."""

    def __init__(self, program: Path):
        self.process = subprocess.Popen(
            [program, "calc"], stdin=subprocess.PIPE, stdout=subprocess.PIPE, text=True
        )

    def __call__(self, times, distances, n: int) -> list[str]:
        values = " ".join(f"{times[i]} {distances[i]}" for i in range(n))
        self.process.stdin.write(f"{n} {values}\n")
        self.process.stdin.flush()
        answer = self.process.stdout.readline()
        assert answer, "the program stopped"
        return answer.rstrip("\n").split(";")

    def close(self) -> None:
        self.process.stdin.close()
        self.process.stdout.close()
        assert self.process.wait() == 0


@dataclass
class Result:
    pages: list[list[str]] = field(default_factory=list)
    registers: list[str] = field(default_factory=list)  # writes to the distance sensor
    shift: int = 0  # of the last value shown, in px
    measures: int = 0
    reads: list[int] = field(default_factory=list)  # times of the reads of the accelerometer
    name: str = ""
    writes: int = 0
    console: str = ""
    data: str = ""

    def rows(self) -> list[list[str]]:
        lines = self.data.split("\n")
        return [line.split(";") for line in lines if line and not line.startswith("temps_ms")]

    def numbers(self) -> list[tuple[int, ...]]:
        return [tuple(map(int, row)) for row in self.rows()]


def run(program: Path, position=None, **scenario) -> Result:
    """Run the whole sketch. `position`: the distance in mm (-1: nothing seen) from the time in ms.

    The other keys are the ones of natifs/exao_mouvement/main.cpp.
    """
    lines = []
    if position is not None:
        end = scenario.get("limit", 60000) + 5000
        distances = [position(ms) for ms in range(0, end, PERIOD_MS)]
        lines.append("distances " + " ".join(map(str, distances)))
    for force in scenario.pop("forces", ()):
        lines.append("force " + " ".join(map(str, force)))
    for key, value in scenario.items():
        values = value if isinstance(value, (list, tuple)) else [value]
        lines.append(" ".join(map(str, (key, *values))))
    done = subprocess.run(
        [program, "run"],
        input="\n".join(lines).encode(),
        capture_output=True,
        timeout=120,
        check=False,
    )
    assert done.returncode == 0, done.stderr.decode()
    result = Result()
    rest = done.stdout
    while True:
        line, rest = rest.split(b"\n", 1)
        key, *values = line.decode().split("\t")
        if key == "page":
            result.pages.append(values)
        elif key == "register":
            result.registers.append(values[0])
        elif key == "reads":
            result.reads = [int(value) for value in values]
        elif key == "name":
            result.name = values[0]
        elif key == "console":
            size = int(values[0])
            result.console = rest[:size].decode()
            result.data = rest[size:].decode()
            for title, _value, *details in result.pages:
                assert len(details) <= 3
                check_page(program.name, title, details, scenario.get("width", WIDE))
            return result
        else:
            setattr(result, key, int(values[0]))
