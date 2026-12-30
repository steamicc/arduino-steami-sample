# SPDX-License-Identifier: GPL-3.0-or-later
"""examples/exao/assechement-sol, with the cases of test_assechement_sol.py of
micropython-steami-sample: the whole sketch with the real releve.cpp and suivi.cpp, on the fakes of
natifs/faux/ and natifs/assechement-sol/. millis() wraps after 45 s in every test.
"""

from __future__ import annotations

import atexit
import functools
import math
import re
import shutil
import subprocess
import tempfile
from pathlib import Path

import pytest
from ecran import NARROW, WIDE, check_page

HERE = Path(__file__).resolve().parent
NATIVE = HERE / "natifs"
SKETCH = HERE.parents[1] / "examples" / "exao" / "assechement-sol"
HEADER = "temps_s;reprise;humidite_sol_pct;temperature_c;humidite_air_pct"
MAX_BYTES = 16000  # the limit of releve.cpp
DAY = 86400
CHIPS = {"BME280": 0, "WSEN-HIDS": 1, "WSEN-PADS": 2}
FLAGS = [
    "-std=gnu++17", "-Wall", "-Wextra", "-Werror", "-g", "-O1",
    "-fsanitize=address,undefined", "-fno-sanitize-recover=all",
]  # fmt: skip

pytestmark = pytest.mark.skipif(shutil.which("g++") is None, reason="g++ is not installed")


@functools.cache
def program(settings: tuple = ()) -> Path:
    """Compile the sketch once, with other values for some of its settings."""
    folder = Path(tempfile.mkdtemp(prefix="exao-"))
    atexit.register(shutil.rmtree, folder, ignore_errors=True)
    sketch = folder / "sketch"
    shutil.copytree(SKETCH, sketch)
    source = sketch / "assechement-sol.ino"
    text = source.read_text(encoding="utf-8")
    for name, value in settings:
        text, n = re.subn(rf"(?m)^(const \w+ {name} =) [^;]+;", rf"\1 {value};", text)
        assert n == 1, name
    source.write_text(text, encoding="utf-8")
    build = subprocess.run(
        [
            "g++", *FLAGS, f"-I{NATIVE / 'assechement-sol'}", f"-I{NATIVE / 'faux'}", f"-I{sketch}", f'-DSKETCH="{source}"',
            str(NATIVE / "assechement-sol" / "programme.cpp"),
            str(sketch / "releve.cpp"), str(sketch / "suivi.cpp"), "-o", str(folder / "programme"),
        ],
        capture_output=True, text=True, check=False,
    )  # fmt: skip
    assert build.returncode == 0, build.stderr
    return folder / "programme"


def call(name: str, text: str, settings: dict) -> str:
    result = subprocess.run(
        [program(tuple(settings.items())), name],
        input=text, capture_output=True, text=True, timeout=120, check=False,
    )  # fmt: skip
    assert result.returncode == 0, result.stdout + result.stderr
    return result.stdout


class Run:
    """What a run gave. A page is [title, value and its unit, line, line], with its time in s."""

    def __init__(self, output: str):
        self.pages, self.console, self.lines, self.name = [], [], [], ""
        self.reads = 0  # of the module
        for line in output.splitlines():
            kind, _, rest = line.partition("\t")
            if kind == "page":
                at, texts = rest.split("\t")
                title, value, unit, *details = texts.split("|")
                self.pages.append((float(at), [title, f"{value} {unit}".strip(), *details]))
            elif kind == "name":
                self.name = rest
            elif kind == "reads":
                self.reads = int(rest)
            else:
                {"console": self.console, "file": self.lines}[kind].append(rest)

    @property
    def rows(self):
        return [line for line in self.lines[1:] if line]

    @property
    def times(self):
        return [int(row.split(";")[0]) for row in self.rows]

    @property
    def soils(self):
        return [row.split(";")[2] for row in self.rows]

    @property
    def last(self):
        return self.pages[-1][1]

    def shown(self, text):
        return any(text in page for _, page in self.pages)


def run(seconds, *events, before=(), step_ms=0, **settings) -> Run:
    """Run for `seconds`; `events` are (second, "A") or (second, name, value), `before` the state of
    the world at the start-up. `step_ms`: each delay() lasts at least this, to go faster."""
    lines = [f"{seconds} {step_ms}"]
    lines += [f"-1\t{name}\t{value}" for name, value in before]
    for at, *event in events:
        name, value = event if len(event) == 2 else ("press", event[0])
        lines.append(f"{at}\t{name}\t{value}")
    result = Run(call("scenario", "\n".join(lines) + "\n", settings))
    for _, (title, _value, *details) in result.pages:
        check_page("assechement-sol", title, details, dict(before).get("width", WIDE))
    return result


def file(*lines):
    return [("line", line) for line in lines]


# --- the file and the screen


def test_nothing_is_written_before_a():
    world = run(700)
    assert world.name == "SOL.CSV"
    assert world.lines == [HEADER]
    assert world.last == ["Humidité sol", "45.3 %", "Air : 20.0 °C", "A : démarrer"]


def test_a_line_at_once_then_every_ten_minutes():
    world = run(1300, (30, "A"), (300, "soil", 44.0), (900, "soil", 42.55))
    assert world.rows == ["0;0;45.3;20.0;50.6", "600;0;44.0;20.0;50.6", "1200;0;42.5;20.0;50.6"]
    assert world.console == [HEADER, *world.rows]


def test_a_line_holds_a_new_measure_not_the_one_of_the_screen():
    # 1 s after the start of the period, then just before its end.
    world = run(8, (3, "A"), (3.9, "soil", 30.0), PERIODE_S=1)
    assert world.soils[:2] == ["45.3", "30.0"]


def test_the_period_is_a_setting():
    assert run(200, (30, "A"), PERIODE_S=60).times == [0, 60, 120]


def test_elapsed_time_and_air_are_on_the_screen():
    world = run(30 + 3600 + 5 * 60 + 5, (30, "A"), step_ms=100)
    assert world.last == ["Humidité sol", "45.3 %", "Air : 20.0 °C", "1 h 05 min"]


def test_the_page_is_drawn_only_when_it_changes():
    pages = [page for _, page in run(300).pages]
    assert len(pages) < 10


def test_each_part_of_the_page_is_kept_up_to_date():
    world = run(60, (20, "soil", 44.0), (40, "temperature", 30.0))
    assert [page[1:3] for _, page in world.pages[-3:]] == [
        ["45.3 %", "Air : 20.0 °C"],
        ["44.0 %", "Air : 20.0 °C"],
        ["44.0 %", "Air : 25.3 °C"],
    ]
    # The refused line is written during the pause: only the title changes.
    refused = [*file(HEADER), ("writes_left", 0)]
    world = run(2000, (30, "A"), (35, "A"), (60, "writes_left", -1), before=refused)
    assert world.times == [0]
    assert world.pages[-2][1] == ["1 en attente", *world.last[1:]]
    assert world.last[0] == "Humidité sol"


@pytest.mark.parametrize("soil", [0.0, 100.0])
def test_the_ends_of_the_scale_are_measures(soil):
    world = run(40, (30, "A"), before=[("soil", soil)])
    assert world.soils == [f"{soil:.1f}"]
    assert world.last[1] == f"{soil:.1f} %"


# --- the module


def test_without_the_module_the_air_is_still_recorded():
    world = run(40, (30, "A"), before=[("probe", 0)])
    assert world.rows == ["0;0;;20.0;50.6"]
    assert world.last[:3] == ["Capteur absent", "--", "Air : 20.0 °C"]


def test_the_module_unplugged_then_back():
    world = run(1300, (30, "A"), (300, "probe", 0), (900, "probe", 1), (900, "soil", 40.0))
    assert world.soils == ["45.3", "", "40.0"]
    gone = [at for at, page in world.pages if page[:2] == ["Capteur absent", "--"]]
    assert 303 <= gone[0] <= 308  # GARDE_MS after the last measure
    assert world.last[:2] == ["Humidité sol", "40.0 %"]


def test_a_module_that_restarts_does_not_empty_the_cell():
    # Silent for 3 s around the second line (30 s + 600 s).
    world = run(700, (30, "A"), (628, "probe", 0), (631, "probe", 1))
    assert world.soils == ["45.3", "45.3"]
    assert not world.shown("Capteur absent")


def test_an_old_measure_is_not_written_for_long():
    # Unplugged 10 s before the second line (30 s + 600 s).
    assert run(700, (30, "A"), (620, "probe", 0)).soils == ["45.3", ""]


def test_a_module_that_wakes_up_does_not_show_a_false_zero():
    world = run(
        60, (30, "probe", 0), (45, "probe", 1), (45, "false_zeros", 1), before=[("false_zeros", 1)]
    )
    assert world.last[1] == "45.3 %"
    assert not world.shown("0.0 %")


def test_a_module_that_wakes_up_does_not_write_a_false_zero():
    # Plugged in again just before the third line: the line gets the first reading.
    world = run(
        24, (3, "A"), (9.5, "probe", 0), (17.4, "probe", 1), (17.4, "false_zeros", 1), PERIODE_S=5
    )
    assert world.soils == ["45.3", "45.3", "45.3", "", "45.3"]  # unknown, not dry
    assert not world.shown("0.0 %")


def test_a_module_that_restarts_unseen_does_not_write_a_false_zero():
    # No nan between the last measure and the 0.
    readings = run(16, (3, "A"), (12.8, "false_zeros", 1), PERIODE_S=5)
    assert readings.soils == ["45.3"] * 3


def test_the_wrap_of_millis_changes_nothing():
    # At 45 s, in the silence of a module that restarts.
    world = run(90, (43, "probe", 0), (46, "probe", 1))
    assert not world.shown("Capteur absent")
    assert 40 <= world.reads <= 46  # one every 2 s


def test_an_old_measure_does_not_come_back_when_millis_wraps():
    # 60 days: more than the 49.7 days of millis().
    world = run(60 * DAY, (30, "probe", 0), step_ms=5000)
    gone = [page[1] for _, page in world.pages]
    assert gone[-1] == "--"
    assert "45.3 %" not in gone[gone.index("--") :]


# --- the air


def test_the_silent_sensor_of_the_board_leaves_empty_cells():
    world = run(40, (30, "A"), before=[("board", 0)])
    assert world.rows == ["0;0;45.3;;"]
    assert world.last[:3] == ["Humidité sol", "45.3 %", "Air : --"]


def test_nothing_answers_at_all():
    world = run(40, (30, "A"), before=[("board", 0), ("probe", 0)])
    assert world.rows == ["0;0;;;"]


def test_the_gap_of_the_board_is_a_setting():
    assert run(40, (30, "A"), ECART_C=0).rows == ["0;0;45.3;24.7;38.0"]


@pytest.mark.parametrize("chip", CHIPS.values(), ids=CHIPS)
def test_the_correction_kept_by_the_board_is_not_added(chip):
    world = run(40, (30, "A"), before=[("chip", chip), ("offset", -4.7)])
    assert world.rows == ["0;0;45.3;20.0;50.6"]


def test_the_humidity_of_the_air():
    same, dried, limited, missing = map(
        float, call("humidity", "38 21 21\n38 24.7 20\n90 24.7 20\n", {}).split()
    )
    assert same == pytest.approx(38.0)
    assert dried == pytest.approx(50, abs=1)
    assert limited == 100
    assert math.isnan(missing)


# --- the pauses, the restarts and the disk


def test_a_pauses_then_goes_on():
    world = run(2000, (30, "A"), (100, "A"), (900, "A"))
    assert world.shown("A : reprendre")
    times = world.times
    assert times[0] == 0
    assert 869 <= times[1] <= 871  # the missed deadline, at once
    assert times[2:] == [1200, 1800]


def test_the_time_goes_on_after_millis_wraps():
    # A pause of 60 days.
    world = run(60 * DAY + 100, (30, "A"), (100, "A"), (60 * DAY, "A"), step_ms=1000)
    assert world.times[0] == 0
    assert world.times[1] == pytest.approx(60 * DAY - 30, abs=5)


def test_eleven_days_with_a_line_every_30_minutes():
    world = run(11 * DAY, (30, "A"), step_ms=1000, PERIODE_S=1800)
    assert world.times == [1800 * n for n in range(11 * 48)]
    assert set(world.soils) == {"45.3"}
    assert not world.shown("Fichier plein")


def test_the_recording_goes_on_alone_after_a_power_cut():
    world = run(60, before=file(HEADER, "600;0;45.3;20.0;50.6"))
    assert world.shown("Reprise : 30 s")
    assert world.shown("A : attendre")
    assert world.rows[-1] == "601;1;45.3;20.0;50.6"


def test_the_recording_goes_on_after_a_line_with_empty_cells():
    world = run(60, before=file(HEADER, "600;0;45.3;20.0;50.6", "1200;2;;;"))
    assert world.rows[-1] == "1201;3;45.3;20.0;50.6"


def test_a_stops_the_resumption():
    world = run(100, (15, "A"), before=file(HEADER, "600;0;45.3;20.0;50.6"))
    assert len(world.rows) == 1
    assert world.last[3] == "A : reprendre"


def test_b_held_at_start_up_erases_the_file():
    before = [*file(HEADER, "600;0;45.3;20.0;50.6"), ("hold_b", 1)]
    world = run(60, (20, "hold_b", 0), (30, "A"), before=before)
    assert world.rows == ["0;0;45.3;20.0;50.6"]


def test_refused_lines_are_told_then_written():
    refused = [*file(HEADER), ("writes_left", 0)]
    world = run(2600, (30, "A"), (700, "writes_left", -1), before=refused)
    assert world.shown("2 en attente")
    assert world.times[:3] == [0, 600, 1200]
    assert world.last[0] == "Humidité sol"


@pytest.mark.parametrize(("back", "title"), [(6300, "1 perdue"), (6900, "2 perdues")])
def test_the_lost_lines_stay_on_the_screen(back, title):
    refused = [*file(HEADER), ("writes_left", 0)]
    world = run(back + 200, (30, "A"), (back, "writes_left", -1), (back + 100, "A"), before=refused)
    assert world.last[0] == title
    assert len(world.rows) == 10


def test_the_screen_comes_back_after_each_lost_line():
    refused = [*file(HEADER), ("writes_left", 0)]
    pages = [page for _, page in run(200, (30, "A"), before=refused, PERIODE_S=5).pages]
    lost = [i for i, page in enumerate(pages) if "Écriture refusée" in page]
    assert len(lost) > 5
    assert all(pages[i + 1][0] == "10 en attente" for i in lost[:-1])


def test_no_disk_is_told_as_long_as_it_lasts():
    world = run(300, (200, "A"), before=[("disk", 0)])
    assert world.last[0] == "Sans fichier"
    assert world.console[-1].startswith("0;0;45.3;")


def test_full_file_keeps_the_message_of_the_module():
    lines = [f"{600 * n};0;45.3;20.0;50.6" for n in range(660)]  # more than 100 bytes stay free
    assert MAX_BYTES - 400 < sum(len(line) + 1 for line in [HEADER, *lines]) < MAX_BYTES - 100
    world = run(20 * 600, step_ms=100, before=file(HEADER, *lines))
    full = [i for i, (_, page) in enumerate(world.pages) if page[0] == "Fichier plein"]
    assert full
    assert all(page[0] == "Fichier plein" for _, page in world.pages[full[0] :])
    assert len("\n".join(world.lines)) + 1 <= MAX_BYTES


@pytest.mark.parametrize(("period", "days"), [(600, 3.5), (1800, 11)])
def test_the_longest_lines_fit_for_the_days_told(period, days):
    # Written by the sketch itself, after a power cut on the twelfth day.
    before = [("soil", 100), ("temperature", -5.8), ("humidity", 70)]
    world = run(60, before=[*before, *file(HEADER, "1000000;0;;;")], PERIODE_S=period)
    assert world.rows[-1] == "1000001;1;100.0;-10.5;100.0"
    room = MAX_BYTES - len(HEADER) - 1
    assert room // (len(world.rows[-1]) + 1) * period >= days * DAY


# --- the screen of 128 px (V1a, V1b)


def test_the_small_screen_cuts_nothing():
    # run() refuses the texts that would be cut.
    small = [("width", NARROW)]
    resumed = run(60, before=[*small, *file(HEADER, "600;0;45.3;20.0;50.6")])
    assert any(page[2:] == ["Reprise : 30 s", "A : attendre"] for _, page in resumed.pages)
    absent = run(60, (40, "A"), before=[*small, ("probe", 0), ("temperature", -5.8)])
    assert absent.last == ["Sonde absente", "--", "Air : -10.5 °C", "0 min"]
    lost = run(200, (30, "A"), before=[*small, *file(HEADER), ("writes_left", 0)], PERIODE_S=5)
    assert any(page[2:] == ["Écriture", "refusée"] for _, page in lost.pages)
    other = run(20, before=[*small, *file("autre;fichier", "1;2")])
    assert other.pages[-1][1] == ["Autre fichier", "?", "B : effacer", "A : continuer"]


# --- the instructions


@pytest.mark.parametrize(
    "advice",
    [
        "deux terres différentes se comparent par la masse d'eau perdue, jamais par le « % »",
        "choisir avant le premier essai ce qui marque la fin",
        "Si la durée du séchage est inconnue, mettre PERIODE_S à 1800",
        "hors du courant d'air du ventilateur",
        "eau restante = masse du jour - première masse",
        "le temps repart de la dernière ligne écrite",
        "NE PAS BRANCHER LA BREAKOUT BOARD",
    ],
)
def test_the_method_is_in_the_header(advice):
    # These points change the conclusion of the experiment, or the safety.
    text = (SKETCH / "assechement-sol.ino").read_text(encoding="utf-8")
    lines = text.split("\n\n#include", 1)[0].splitlines()
    assert advice in " ".join(" ".join(line.removeprefix("//") for line in lines).split())
