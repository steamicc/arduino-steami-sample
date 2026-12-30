# SPDX-License-Identifier: GPL-3.0-or-later
"""Tests for examples/exao/station-meteo, the whole sketch in a simulated world.

The .ino is compiled with g++ on the fakes of natifs/station-meteo/ and natifs/faux/ and on the
real releve.cpp and suivi.cpp. The cases are those of scripts/tests/test_station_meteo.py of
micropython-steami-sample, plus the ones of the Arduino version. millis() wraps after 45 s.
"""

from __future__ import annotations

import atexit
import functools
import re
import shutil
import subprocess
import tempfile
from pathlib import Path

import pytest
from ecran import NARROW, WIDE, check_page

HERE = Path(__file__).resolve().parent
NATIVE = HERE / "natifs"
SOURCE = HERE.parents[1] / "examples" / "exao" / "station-meteo"
HEADER = "temps_s;reprise;temperature_c;humidite_pct;pression_hpa;vent_tr_min;lumiere_pct"
MAX_BYTES = 16000  # the limit of releve.h
DAY = 86400
FLAGS = ["-std=gnu++17", "-Wall", "-Wextra", "-Werror", "-g"]
SANITIZERS = ["-fsanitize=address,undefined", "-fno-sanitize-recover=all"]

pytestmark = pytest.mark.skipif(shutil.which("g++") is None, reason="g++ is not installed")


@functools.cache
def program(**constants: int) -> Path:
    """Compile the sketch once for each set of constants."""
    folder = Path(tempfile.mkdtemp(prefix="exao-"))
    atexit.register(shutil.rmtree, folder, ignore_errors=True)
    text = (SOURCE / "station-meteo.ino").read_text(encoding="utf-8")
    for name, value in constants.items():
        text, count = re.subn(rf"(?m)^(const \w+ {name}) = \w+;", rf"\1 = {value};", text)
        assert count == 1, name
    sketch = folder / "station-meteo.ino"
    sketch.write_text(text, encoding="utf-8")
    command = ["g++", *FLAGS, *SANITIZERS]
    command += [f"-I{path}" for path in (NATIVE / "station-meteo", NATIVE / "faux", SOURCE)]
    command += [f'-DSKETCH="{sketch}"', str(NATIVE / "station-meteo" / "programme.cpp")]
    command += [str(SOURCE / "releve.cpp"), str(SOURCE / "suivi.cpp")]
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


class Run:
    """Runs the sketch for `seconds`.

    `events`: (second, command of programme.cpp, or button). `settings`: commands applied before
    the start. `step_ms`: each delay() lasts at least this, to go faster. `lines`: the file.
    """

    def __init__(self, seconds, *events, settings=(), step_ms=0, lines=(), constants=None):
        text = [*settings, f"limit {round(seconds * 1000)}", f"step_ms {step_ms}"]
        text = ["sector_ms 200", *text]
        for second, command in sorted(events, key=lambda event: event[0]):
            command = command if " " in command else f"press {command}"
            text.append(f"at {round(second * 1000)} {command}")
        if lines:
            text += ["file", *lines]
        out = execute(program(**(constants or {})), [], "\n".join(text) + "\n")
        head, _, rest = out.partition("\nconsole\n")
        console, _, self.data = rest.partition("file\n")
        self.console = console.splitlines()
        self.pages = []  # (ms, texts)
        self.facts = {}
        width = NARROW if f"width {NARROW}" in settings else WIDE
        for line in head.splitlines():
            key, *texts = line.split("\t")
            if key.isdigit():
                self.pages.append((int(key), texts))
                assert len(texts) <= 4
                check_page("station-meteo", texts[0], texts[2:], width)
            else:
                self.facts[key] = texts[0]
        assert "nan" not in out
        assert self.facts["readsOfA"] in ("0", "1")  # a second reading would lose presses

    def rows(self) -> list[str]:
        return [line for line in self.data.splitlines()[1:] if line]

    def winds(self) -> list[str]:
        return [row.split(";")[5] for row in self.rows()]

    def speeds(self) -> list[float]:
        return [float(wind) for wind in self.winds()[1:]]

    def own(self) -> list[list[str]]:
        """The pages of the sketch: not those of the common modules."""
        return [page for _, page in self.pages if page[2].startswith("<")]

    def last(self) -> list[str]:
        return self.pages[-1][1]

    def texts(self) -> list[str]:
        return [text for _, page in self.pages for text in page]


# --- the calculation ---


@pytest.mark.parametrize(
    ("passages", "ms", "speed"),
    [(0, 600_000, 0), (300, 600_000, 30), (1, 10_000, 6), (55, 60_000, 55)],
)
def test_turns_per_minute(passages, ms, speed) -> None:
    out = execute(program(), ["calcul"], f"{passages} {ms}\n")
    assert float(out) == pytest.approx(speed)


def test_nothing_watched_gives_no_speed() -> None:
    assert execute(program(), ["calcul"], "0 0\n") == "nan\n"


def test_several_magnets_share_a_turn() -> None:
    out = execute(program(AIMANTS_PAR_TOUR=2), ["calcul"], "300 600000\n")
    assert float(out) == pytest.approx(15)


# --- the file ---


def test_the_first_line_is_at_a_then_one_every_ten_minutes() -> None:
    run = Run(1300, (30, "A"))
    assert run.facts["name"] == "METEO.CSV"
    assert run.data.splitlines()[0] == HEADER
    assert run.rows() == [
        "0;0;12.3;65.4;1013.2;;23.4",  # no wind yet: it is a mean over the period
        "600;0;12.3;65.4;1013.2;0.0;23.4",
        "1200;0;12.3;65.4;1013.2;0.0;23.4",
    ]
    assert run.console == [HEADER, *run.rows()]


def test_nothing_is_written_before_a() -> None:
    run = Run(700)
    assert run.rows() == []
    assert run.last() == ["Météo", "12.3 °C", "<Température>", "A : démarrer"]


def test_optional_modules_that_are_absent_leave_empty_cells() -> None:
    run = Run(1300, (30, "A"), settings=("unplug magnet", "unplug light"))
    assert run.rows()[1:] == ["600;0;12.3;65.4;1013.2;;", "1200;0;12.3;65.4;1013.2;;"]
    assert len(run.console) == 4  # the header and three lines
    assert "Capteur absent" not in run.texts()
    assert int(run.facts["lightReads"]) < 1300 / 2 + 10  # not at each turn of the loop


def test_the_env_sensor_unplugged_then_plugged_back() -> None:
    run = Run(1900, (30, "A"), (300, "unplug env"), (900, "plug env"))
    assert run.rows()[1] == "600;0;;;1013.2;0.0;23.4"
    assert run.rows()[2] == "1200;0;12.3;65.4;1013.2;0.0;23.4"
    assert ["Capteur absent", "--", "<Température>", "5 min"] in run.own()
    assert run.last()[:2] == ["Météo", "12.3 °C"]


def test_a_module_that_restarts_at_the_deadline_keeps_its_line() -> None:
    modules = ("env", "light", "pressure")
    out = [(628, f"unplug {name}") for name in modules]
    back = [(632, f"plug {name}") for name in modules]
    run = Run(700, (30, "A"), *out, *back)
    assert run.rows()[1] == "600;0;12.3;65.4;1013.2;0.0;23.4"
    assert not any(page[1] == "--" for page in run.own())


def test_a_module_that_restarts_as_millis_wraps_keeps_its_value() -> None:
    run = Run(60, (41.5, "unplug env"), (44.5, "plug env"))  # millis() wraps after 45 s
    assert [page[1] for page in run.own()] == ["12.3 °C"]


def test_a_line_has_the_measures_of_its_own_time() -> None:
    run = Run(700, (30, "A"), (629.9, "value temperature 15.1"))  # the reads are 2 s apart
    assert run.rows()[1].startswith("600;0;15.1;")


def test_a_module_absent_for_weeks_does_not_come_back_with_an_old_value() -> None:
    # More than a turn of millis() (49.7 days): the old value would look recent again.
    run = Run(60 * DAY, (0, "LEFT"), (100, "unplug light"), step_ms=15_000)
    assert [page[1] for page in run.own() if page[2] == "<Lumière>"] == ["23.4 %", "--"]


def test_a_sleeping_env_sensor_is_not_a_measure() -> None:
    run = Run(40, (30, "A"), settings=("asleep 1",))
    assert run.rows() == ["0;0;;;1013.2;;23.4"]


@pytest.mark.parametrize(
    ("light", "text"),
    [("0.0", "0.0000"), ("0.0015", "0.0015"), ("0.049", "0.0490"), ("9.9876", "9.9876")]
    + [("10", "10.0"), ("100", "100.0")],
)
def test_a_weak_light_is_not_rounded_to_zero(light, text) -> None:
    run = Run(40, (0, "LEFT"), (30, "A"), settings=(f"value light {light}",))
    assert run.rows() == [f"0;0;12.3;65.4;1013.2;;{text}"]
    assert run.last()[1:3] == [f"{text} %", "<Lumière>"]


@pytest.mark.parametrize(
    ("temperature", "text"),
    [("-0.04", "0.0"), ("-0.06", "-0.1"), ("0.04", "0.0"), ("-3.21", "-3.2"), ("0", "0.0")],
)
def test_no_minus_sign_before_a_zero(temperature, text) -> None:
    run = Run(40, (30, "A"), settings=(f"value temperature {temperature}",))
    assert run.rows() == [f"0;0;{text};65.4;1013.2;;23.4"]
    assert run.last()[1] == f"{text} °C"


def test_the_longest_lines_of_two_and_a_half_days_fit_in_the_file() -> None:
    # Written by the sketch itself, after a power cut on the fourth day.
    values = ("temperature -10.52", "humidity 100", "pressure 1013.22", "light 9.9876")
    settings = [*(f"value {value}" for value in values), "speed 1234.5"]
    longest = Run(700, settings=settings, lines=[HEADER, "345599;0;;;;;"]).rows()[-1]
    assert re.fullmatch(r"346\d{3};1;-10\.5;100\.0;1013\.2;1\d{3}\.\d;9\.9876", longest)
    assert (MAX_BYTES - len(HEADER) - 1) // (len(longest) + 1) * 600 >= 2.5 * DAY


def test_two_and_a_half_days_are_recorded_without_a_gap() -> None:
    run = Run(2.5 * DAY + 60, (30, "A"), step_ms=200, settings=("speed 60", "write_ms 300"))
    assert [int(row.split(";")[0]) for row in run.rows()] == [600 * i for i in range(361)]
    assert len(run.data.encode()) <= MAX_BYTES
    assert run.speeds() == pytest.approx([60] * 360, rel=0.02)
    assert run.last()[-1] == "60 h 00 min"


def test_the_longest_possible_line_is_not_cut() -> None:
    # Absurd values, after a year: the line still holds in LONG_ROW_BYTES.
    values = ("temperature -2097151", "humidity 4194303", "pressure 1100", "light 9.9876")
    settings = [f"value {value}" for value in values]
    run = Run(700, settings=settings, lines=[HEADER, "31536000;4294967290;;;;;"])
    assert run.rows()[-1] == "31536601;4294967291;-2097151.0;4194303.0;1100.0;0.0;9.9876"
    assert "Ligne trop longue" not in run.console


# --- the wind ---


def test_the_wind_is_the_mean_of_the_whole_period() -> None:
    # 60 turns per minute during half of the period, then nothing when the line is written.
    run = Run(700, (30, "speed 60"), (31, "A"), (331, "speed 0"))
    assert run.speeds() == pytest.approx([30], abs=0.3)


def test_each_line_has_the_wind_of_its_own_period() -> None:
    run = Run(1300, (30, "A"), (630, "speed 20"), settings=("speed 60",))
    assert run.speeds() == pytest.approx([60, 20], abs=0.5)


@pytest.mark.parametrize("read_ms", [0, 500])  # 500: a module that restarts is woken up
@pytest.mark.parametrize("speed", [5, 47, 143, 300])
def test_slow_pages_and_writes_do_not_lower_the_wind(speed, read_ms) -> None:
    changes = [(s, f"value light {s % 97}") for s in range(1, 1300, 2)]
    keys = [(s, "RIGHT") for s in (40, 50, 60, 70)]
    slow = (f"speed {speed}", "show_ms 400", "write_ms 5000", f"read_ms {read_ms}")
    run = Run(1300, (30, "A"), *keys, *changes, settings=slow)
    assert len(run.pages) > 300  # the light is on the screen, and changes at each read
    assert run.speeds() == pytest.approx([speed] * 2, rel=0.03, abs=0.2)


def test_slow_readings_under_the_same_page_do_not_lower_the_wind() -> None:
    run = Run(1300, (30, "A"), settings=("speed 300", "read_ms 500"))
    assert run.speeds() == pytest.approx([300] * 2, rel=0.03)


def test_the_wind_needs_half_of_the_period() -> None:
    cuts = ((100, "unplug magnet"), (700, "plug magnet"), (900, "unplug magnet"))
    assert Run(1300, (30, "A"), *cuts, settings=("speed 60",)).winds() == ["", "", ""]
    run = Run(700, (30, "A"), (400, "unplug magnet"), settings=("speed 60",))
    assert run.speeds() == pytest.approx([60], abs=1)


def test_the_wind_after_a_short_pause_starts_at_the_resumption() -> None:
    events = ((30, "A"), (40, "A"), (300, "speed 20"), (310, "A"))
    run = Run(700, *events, settings=("speed 60",))
    assert run.speeds() == pytest.approx([20], abs=0.3)


def test_the_wind_on_the_screen_waits_for_a_first_measure() -> None:
    run = Run(30, (0, "LEFT"), (1, "LEFT"), settings=("speed 60",))
    seen = [page[1] for page in run.own() if page[2] == "<Vent>"]
    assert seen[0] == "..."
    assert seen[-1] == "60 tours/min"


def test_the_wind_on_the_screen_without_the_module() -> None:
    run = Run(60, (0, "LEFT"), (1, "LEFT"), (30, "unplug magnet"), settings=("speed 60",))
    assert run.last()[:3] == ["Météo", "--", "<Vent>"]


# --- the screen ---


def test_the_arrows_change_the_quantity() -> None:
    keys = [(20 + 10 * i, "RIGHT") for i in range(5)]
    run = Run(100, *keys, (95, "LEFT"), settings=("speed 60",))
    shown = []
    for page in run.own():
        if not shown or shown[-1] != page[2]:
            shown.append(page[2])
    names = ["<Température>", "<Humidité>", "<Pression>", "<Vent>", "<Lumière>"]
    assert shown == [*names, "<Température>", "<Lumière>"]
    values = {page[2]: page[1] for page in run.own()}
    assert values["<Humidité>"] == "65 %"
    assert values["<Pression>"] == "1013.2 hPa"
    assert values["<Vent>"] == "60 tours/min"
    assert values["<Lumière>"] == "23.4 %"


def test_the_arrows_work_during_the_countdown_and_a_pause() -> None:
    # The countdown hides the name: with the same number, only the unit changes.
    same = ("value light 12.34",)
    run = Run(20, (15.5, "LEFT"), lines=[HEADER, "600;0;;;;;"], settings=same)
    during = [page[1] for _, page in run.pages if page[2] == "A : attendre"]
    assert list(dict.fromkeys(during)) == ["12.3 °C", "12.3 %"]
    left = int(re.sub(r"\D", "", run.texts()[-1]))
    changed = next(ms for ms, page in run.pages if page[1] == "12.3 %")
    assert changed < 15_600 and left > 0  # at once, not at the next second
    run = Run(60, (10, "A"), (20, "A"), (30, "RIGHT"))
    assert run.last() == ["Météo", "65 %", "<Humidité>", "A : reprendre"]


def test_nothing_is_cut_on_the_small_screen() -> None:
    # Run() refuses the texts that would be cut.
    keys = [(20 + 5 * i, "RIGHT") for i in range(5)]
    modules = [(60, f"unplug {name}") for name in ("env", "magnet", "light")]
    again = [(80 + 5 * i, "RIGHT") for i in range(5)]
    settings = ("width 128", "speed 6000", "value light 0.0015")
    lines = [HEADER, "359999;0;;;;;"]
    run = Run(150, *keys, *modules, *again, settings=settings, lines=lines)
    assert {"Reprise 30 s", "Sans capteur", "0.0015 %", "100 h 00 min"} <= set(run.texts())


def test_the_messages_of_the_file_are_whole_on_the_small_screen() -> None:
    events = ((5, "writes_left 0"), (30, "A"))
    settings = (f"width {NARROW}",)
    run = Run(30 + 1000, *events, settings=settings, constants={"PERIODE_S": 90})
    assert any(page[2:] == ["Écriture", "refusée"] for _, page in run.pages)
    run = Run(20, settings=settings, lines=["autre;fichier"])
    assert run.last() == ["Autre fichier", "?", "B : effacer", "A : continuer"]


def test_the_page_is_drawn_only_when_it_changes() -> None:
    pages = Run(600).own()
    assert len(pages) == 1


def test_elapsed_time_is_on_the_screen() -> None:
    run = Run(30 + 3600 + 5 * 60 + 5, (30, "A"), step_ms=100)
    assert run.last()[-1] == "1 h 05 min"
    assert {"0 min", "59 min", "1 h 00 min"} <= set(run.texts())


def test_a_missing_env_sensor_is_told_on_every_page() -> None:
    nothing = [f"unplug {name}" for name in ("env", "magnet", "light", "pressure")]
    run = Run(700, (30, "A"), (100, "RIGHT"), (110, "RIGHT"), settings=nothing)
    assert run.rows() == ["0;0;;;;;", "600;0;;;;;"]
    assert run.last()[:3] == ["Capteur absent", "--", "<Pression>"]


def test_a_missing_pressure_is_told_on_every_page() -> None:
    run = Run(700, (30, "A"), (100, "RIGHT"), settings=("unplug pressure",))
    assert run.rows()[1] == "600;0;12.3;65.4;;0.0;23.4"
    assert {page[0] for page in run.own()} == {"Sans pression"}


def test_the_pressure_lost_then_back() -> None:
    run = Run(300, (30, "A"), (100, "unplug pressure"), (200, "plug pressure"))
    titles = [page[0] for page in run.own()]
    assert titles[0] == titles[-1] == "Météo"
    assert "Sans pression" in titles


# --- pause, power cut, disk ---


def test_a_press_during_a_series_pauses_and_the_next_one_goes_on() -> None:
    run = Run(2000, (30, "A"), (100, "A"), (900, "A"), settings=("speed 60",))
    assert ["Météo", "12.3 °C", "<Température>", "A : reprendre"] in run.own()
    times = [int(row.split(";")[0]) for row in run.rows()]
    assert times[0] == 0
    assert 869 <= times[1] <= 871  # the missed deadline, at once
    assert times[2:] == [1200, 1800]
    # The wind before the pause is old: it is not in the line written after it.
    assert run.winds()[1] == ""
    assert float(run.winds()[3]) == pytest.approx(60, abs=1)


def test_the_recording_goes_on_alone_after_a_power_cut() -> None:
    run = Run(60, lines=[HEADER, "600;0;12.3;65.4;1013.2;0.0;23.4"])
    assert {"Reprise : 30 s", "A : attendre"} <= set(run.texts())
    assert run.rows()[-1] == "601;1;12.3;65.4;1013.2;;23.4"


def test_a_during_the_countdown_stops_it() -> None:
    line = "600;0;12.3;65.4;1013.2;0.0;23.4"
    run = Run(700, (20, "A"), lines=[HEADER, line])
    assert run.rows() == [line]
    assert run.last()[-1] == "A : reprendre"


def test_a_file_of_the_micropython_program_goes_on_after_a_cut_line() -> None:
    # The last line was cut by the power failure, and the one before has empty cells.
    run = Run(60, lines=[HEADER, "0;0;6.4;81.3;1006.7;;", "600;0;;;1006.7;33.0;", "1200;0;6."])
    assert run.rows()[-1] == "601;1;12.3;65.4;1013.2;;23.4"


def test_refused_lines_are_told_then_written() -> None:
    run = Run(2600, (5, "writes_left 0"), (30, "A"), (700, "writes_left -1"))
    assert "2 en attente" in run.texts()
    assert [row.split(";")[0] for row in run.rows()][:3] == ["0", "600", "1200"]
    assert run.last()[0] == "Météo"


@pytest.mark.parametrize(("back", "title"), [(6100, "1 perdue"), (6700, "2 perdues")])
def test_lost_lines_are_told(back, title) -> None:
    # Ten lines wait; each of the next ones loses the oldest. A pause writes those that wait.
    events = ((5, "writes_left 0"), (30, "A"), (back, "writes_left -1"), (back + 1, "A"))
    run = Run(back + 60, *events, step_ms=100)
    assert "10 en attente" in run.texts()
    assert run.last()[0] == title
    assert len(run.rows()) == 10


def test_the_page_comes_back_after_the_message_of_a_lost_line() -> None:
    # With 90 s between two lines, neither the title nor the minutes change after the message.
    events = ((5, "writes_left 0"), (30, "A"))
    run = Run(30 + 1000, *events, constants={"PERIODE_S": 90})
    told = [i for i, (_, page) in enumerate(run.pages) if "Écriture refusée" in page]
    assert len(told) == 2  # the lines of 900 s and 990 s
    for i in told:
        assert run.pages[i + 1][0] - run.pages[i][0] < 2100
        assert run.pages[i + 1][1][0] == "10 en attente"


def test_no_disk_is_told_as_long_as_it_lasts() -> None:
    run = Run(900, (200, "A"), settings=("disk 0",))
    assert run.last()[0] == "Sans fichier"
    assert run.console[-1] == "600;0;12.3;65.4;1013.2;0.0;23.4"  # still on the console


def test_full_file_keeps_the_message_of_the_module() -> None:
    line = "0;0;12.3;65.4;1013.2;0.0;23.4"
    lines = [HEADER, *[line] * ((MAX_BYTES - len(HEADER) - 200) // (len(line) + 1))]
    run = Run(10_000, (9000, "RIGHT"), (9500, "A"), step_ms=100, lines=lines)
    full = [i for i, (_, page) in enumerate(run.pages) if page[0] == "Fichier plein"]
    assert full
    assert all(page[0] == "Fichier plein" for _, page in run.pages[full[0] :])
    assert MAX_BYTES - 100 < len(run.data.encode()) <= MAX_BYTES


def test_b_held_at_start_empties_the_file() -> None:
    run = Run(60, (30, "A"), settings=("held_b 1",), lines=[HEADER, "600;0;;;;;"])
    assert "Effacement" in run.texts()
    assert run.rows() == ["0;0;12.3;65.4;1013.2;;23.4"]
