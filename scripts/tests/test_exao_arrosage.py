# SPDX-License-Identifier: GPL-3.0-or-later
"""examples/exao/arrosage, with the cases of test_arrosage.py of micropython-steami-sample: fake
soil, pump and Jacdac modules. The cases of the watchdog and of the blocked I2C bus are added; those
of Ctrl-C have no equivalent here.
"""

from __future__ import annotations

import math
import random
import re
from itertools import pairwise

import pytest
from ecran import NARROW
from exao_monde import (
    FOREVER,
    HAS_COMPILER,
    MAX_BYTES,
    NAN,
    TICKS_PERIOD,
    header,
    setting,
)
from exao_monde import World as AnyWorld

pytestmark = pytest.mark.skipif(not HAS_COMPILER, reason="g++ is not installed")

HEADER = "temps_s;humidite_sol_pct;pompe;doses"
GONE_MS = 2000  # the real library still believes in an unplugged module for that long
HOUR = 3600 * 1000


class World(AnyWorld):
    file = "ARROSE.CSV"

    def __init__(self, events=((1000, "A"),), limit_ms=60000, start=0, soil=50.0):
        super().__init__(events, limit_ms, start)
        self.soil = soil  # moisture, percent
        self.gain = 0.0  # points for each second of pump
        self.drying = 0.0  # points lost each hour
        self.forced = lambda now: None  # a reading in place of the soil
        self.absent = {}  # "sensor" or "relay" -> [(from, to)]
        self.deaf = []  # (from, to): the relay is there but hears nothing
        self.closed = False  # the contact, so the pump; unplugged, it stays as it is
        self.runs = []  # [from, to] of the pump
        self.writes = []  # (time, line, contact closed)
        self.first_order = None  # the first order to the relay, and what was done before it
        self.i2c_ms = 0  # length of each call to the buttons, once the pump has run
        self.dog = None  # (time of the last reload, timeout in ms)
        self.dogs = []  # (time, timeout) of each change
        self.hungry = 0  # longest time without a reload, over the timeout

    def there(self, name):
        return not any(a <= self.now < b for a, b in self.absent.get(name, ()))

    def hears(self):
        return self.there("relay") and not any(a <= self.now < b for a, b in self.deaf)

    def advance(self, ms):
        """The time goes on, by steps: the pump wets the soil, the sun dries it."""
        end = self.now + int(ms)
        while self.now < end:
            self.now += 1 if self.closed else min(end - self.now, 1000 - self.now % 1000)
            if self.closed:
                self.soil += self.gain / 1000
            if self.now % 1000 == 0:
                self.soil = min(100, max(0, self.soil - self.drying / 3600))
        super().advance(0)

    def contact(self, closed):
        if closed and not self.closed:
            self.runs.append([self.now, None])
        if self.closed and not closed:
            self.runs[-1][1] = self.now
        self.closed = closed

    def pressed(self, button):
        if self.runs:
            self.advance(self.i2c_ms)
        return super().pressed(button)

    def moisture(self):
        if not self.there("sensor"):
            return NAN
        forced = self.forced(self.now)
        return self.soil if forced is None else forced

    def relay_known(self):
        spans = self.absent.get("relay", ())
        return not any((a + GONE_MS if a else 0) <= self.now < b for a, b in spans)

    def relay_order(self, closed):
        if self.first_order is None:
            self.first_order = (closed, len(self.pages), len(self.console))
        if self.hears():
            self.contact(bool(closed))
        else:
            self.advance(90)

    def relay_state(self):
        if self.hears():
            return self.closed
        self.advance(30)
        return -1

    def file_write(self, text):
        at, closed = self.now, self.closed
        written = super().file_write(text)
        if written:
            self.writes.append((at, self.lines[-1], closed))
        return written

    def watchdog(self, us):
        if self.dog:
            fed, timeout = self.dog
            self.hungry = max(self.hungry, self.now - fed)
            assert self.now - fed < timeout, "the watchdog restarts the board"
        if us:
            self.dogs.append((self.now, us // 1000))
        self.dog = (self.now, us // 1000 if us else self.dog[1])


def run(world: World, settings=()) -> World:
    return world.run("arrosage", settings)


LOW, GAP, DOSE_S, WAIT_S, USELESS, PER_DAY, CONFIRM, RISE = (
    int(setting("arrosage", name))
    for name in ("SEUIL_BAS", "ECART", "DOSE_S", "ATTENTE_S", "DOSES_SANS_EFFET",
                 "DOSES_PAR_JOUR", "CONFIRMATIONS", "REMONTEE")
)  # fmt: skip
HIGH, DOSE_MS, WAIT_MS = LOW + GAP, DOSE_S * 1000, WAIT_S * 1000
CYCLE_MS = DOSE_MS + WAIT_MS + 2000 * (CONFIRM + 1)  # from a dose to the next one
LONGEST_DOSE_MS = 10000  # whatever the settings say
SLOW = {"PERIODE_S": 3600, "PAUSE_MS": 500, "MESURE_MS": 10000}  # for the runs of many hours
MARGIN_MS = 60  # the pump may stop that long after the end of a dose


def dry(**options):
    """A dry soil, and a pump that wets it well."""
    world = World(**{"soil": LOW - 5.0, "limit_ms": 60000, **options})
    world.gain = 2.0
    return world


def durations(world):
    return [b - a for a, b in world.runs]


# --- before the start


def test_nothing_is_watered_and_nothing_is_written_before_a():
    world = run(dry(events=(), limit_ms=10 * 60000))
    assert world.runs == []
    assert world.lines == [HEADER]
    assert world.pages[-1][1] == [
        "Arrosage",
        f"{LOW - 5:.1f} %",
        f"{LOW} à {HIGH} %",
        "A : démarrer",
    ]


def test_a_relay_left_closed_is_opened_before_the_screen_asks_anything():
    """After a crash during a dose; the file of another program makes releve.py wait."""
    world = dry(events=())
    world.contact(True)
    world.lines = ["autre;fichier"]
    run(world)
    assert world.first_order == (False, 0, False)  # before the slow import too
    assert world.runs == [[0, 0]]


def test_the_presses_of_the_start_do_not_count():
    world = run(dry(events=[(0, "A"), (0, "UP")], limit_ms=60000))
    assert world.runs == []
    assert f"{LOW} à {HIGH} %" in world.pages[-1][1]


def test_the_pad_moves_the_thresholds_while_stopped():
    events = [(1000, "UP"), (2000, "RIGHT"), (3000, "DOWN"), (4000, "DOWN"), (5000, "LEFT")]
    world = run(World(events=events, limit_ms=6000))
    for at, low in ((1500, 1), (2500, 6), (3500, 5), (4500, 4), (5500, -1)):
        assert world.page_at(at)[2] == f"{LOW + low} à {HIGH + low} %"


def test_the_thresholds_stay_on_the_scale():
    up = run(World(events=[(1000 + 100 * i, "RIGHT") for i in range(40)], limit_ms=6000))
    assert up.pages[-1][1][2].endswith("à 100 %")
    down = run(World(events=[(1000 + 100 * i, "LEFT") for i in range(40)], limit_ms=6000))
    assert down.pages[-1][1][2].startswith("1 à ")


def test_the_chosen_threshold_is_the_one_used_and_the_pad_does_nothing_while_running():
    world = World(events=[(1000, "RIGHT"), (2000, "A")], soil=LOW + 3.0, limit_ms=30000)
    assert len(run(world).runs) == 1
    events = [(1000, "A"), (2000, "RIGHT"), (20000, "A")]
    world = run(World(events=events, soil=LOW + 3.0, limit_ms=30000))
    assert world.runs == []
    assert f"{LOW} à {HIGH} %" in world.pages[-1][1]


@pytest.mark.parametrize(
    "settings, thresholds",
    [
        ({"ECART": 95}, "5 à 100 %"),
        ({"ECART": 100}, "1 à 100 %"),
        ({"ECART": 0}, f"{LOW} à {LOW + 1} %"),
        ({"SEUIL_BAS": 0}, f"1 à {HIGH - LOW + 1} %"),
        ({"SEUIL_BAS": 90}, f"{100 - HIGH + LOW} à 100 %"),
    ],
)
def test_wrong_thresholds_in_the_program_are_brought_back_on_the_scale(settings, thresholds):
    world = run(World(events=(), limit_ms=2000), settings)
    assert world.pages[0][1][2] == thresholds
    world = run(World(events=[(1000, "DOWN"), (1500, "UP")], limit_ms=3000), settings)
    low, high = re.findall(r"\d+", world.pages[-1][1][2])
    assert 1 <= int(low) < int(high) <= 100


# --- the control


def test_a_moist_soil_gets_no_water():
    world = run(World(soil=LOW + 0.5, limit_ms=10 * 60000))
    assert world.runs == []
    assert {row[2] for row in world.rows()} == {"0"}


def test_a_dry_soil_gets_one_dose_then_the_water_has_time_to_spread():
    world = run(dry(limit_ms=1000 + WAIT_MS))
    assert len(world.runs) == 1
    assert DOSE_MS <= durations(world)[0] <= DOSE_MS + MARGIN_MS


def test_the_watering_goes_on_to_the_high_threshold_then_waits_for_the_low_one():
    world = dry(limit_ms=6 * HOUR)
    world.drying = 10.0
    run(world)
    cycles = [[]]
    for a, b in world.runs:
        if cycles[-1] and a - cycles[-1][-1][1] > 3 * WAIT_MS:
            cycles.append([])
        cycles[-1].append((a, b))
    assert len(cycles) >= 2
    assert len(cycles[0]) >= 3
    starts = [b[0] - a[1] for a, b in pairwise(cycles[0])]
    assert all(gap >= WAIT_MS for gap in starts)
    values = [float(row[1]) for row in world.rows()]
    assert HIGH <= max(values) <= HIGH + 2.0 * DOSE_MS / 1000 + 1
    # Between the two thresholds, the second cycle waits for the low one.
    minute = cycles[1][0][0] // 1000 - 1
    before = [float(r[1]) for r in world.rows() if int(r[0]) <= minute][-1]
    assert before < LOW + 1


def test_a_short_dry_reading_gives_no_water():
    world = World(limit_ms=60000)
    world.forced = lambda now: 0.0 if 10000 <= now < 10000 + 2000 * (CONFIRM - 1) else None
    assert run(world).runs == []


def test_alternating_readings_around_the_threshold_give_no_water():
    world = World(limit_ms=5 * 60000)
    world.forced = lambda now: LOW - 1.0 if now // 6000 % 2 else LOW + 1.0
    assert run(world).runs == []


# --- the safety: the pump always stops


@pytest.mark.parametrize("write_ms", [150, 20000])
@pytest.mark.parametrize("show_ms", [0, 3000])
def test_a_dose_keeps_its_duration_when_the_writes_and_the_screen_are_slow(write_ms, show_ms):
    world = dry(events=[(30000, "A")], limit_ms=100000 + 2 * CYCLE_MS)
    world.write_ms, world.show_ms = write_ms, show_ms
    run(world)
    assert len(world.runs) >= 2
    assert max(durations(world)) <= DOSE_MS + MARGIN_MS
    assert not any(closed for _, _, closed in world.writes)


def test_a_dose_never_lasts_more_than_the_maximum_even_with_a_wrong_setting():
    world = run(dry(limit_ms=60000), {"DOSE_S": 3000})
    assert max(durations(world)) <= LONGEST_DOSE_MS + MARGIN_MS


def test_a_stops_the_pump_at_once_and_the_program_is_paused():
    first = run(dry()).runs[0][0]
    world = run(dry(events=[(1000, "A"), (first + 500, "A")], limit_ms=10 * 60000))
    assert len(world.runs) == 1
    assert durations(world)[0] <= 500 + MARGIN_MS
    assert world.pages[-1][1][-1] == "A : démarrer"
    assert [row[2] for row in world.rows()][-2:] == ["1", "0"]


def test_a_pressed_while_the_page_before_a_dose_is_drawn_cancels_it():
    """Nothing flowed: nothing is written, and the dose is not counted."""
    world = dry()
    world.show_ms = 1000
    first = run(world).runs[0][0]
    world = dry(events=[(1000, "A"), (first - 500, "A"), (40000, "A")], limit_ms=70000)
    world.show_ms = 1000
    run(world)
    assert len(world.runs) == 1  # the one after the second start
    assert world.runs[0][0] > 40000
    assert [row[3] for row in world.rows() if row[2] == "1"] == ["1"]
    assert world.rows()[-1][3] == "1"


def test_pausing_and_starting_again_does_not_skip_the_wait():
    first = run(dry()).runs[0][0]
    events = [(1000, "A"), (first + 6000, "A"), (first + 8000, "A")]
    world = run(dry(events=events, limit_ms=first + WAIT_MS))
    assert len(world.runs) == 1


@pytest.mark.parametrize("trouble", ["deaf", "unplugged", "both unplugged"])
def test_a_relay_that_did_not_open_is_told_before_anything_else(trouble):
    """Another supply, like the Power module, may keep it closed: someone must stop the pump."""
    world = dry(events=[(10000, "A")])
    world.write_ms = 5000
    first = run(world).runs[0][0]
    world = dry(events=[(10000, "A")], limit_ms=first + 60000)
    gone = [(first + 1000, FOREVER)]
    if trouble == "deaf":
        world.deaf = gone
    else:
        world.absent = {"relay": gone, "sensor": gone if trouble == "both unplugged" else []}
    world.write_ms = 5000
    run(world)
    assert world.closed  # the program cannot do anything
    page = world.page_at(first + DOSE_MS + 3500)  # before the slow writes
    assert page[0] == "Relais absent"
    assert page[2] == "Pompe à couper"
    assert world.pages[-1][1][:3:2] == ["Relais absent", "Pompe à couper"]


@pytest.mark.parametrize("trouble", ["deaf", "unplugged"])
def test_the_file_never_tells_a_stopped_pump_without_an_answer_of_the_relay(trouble):
    first = run(dry()).runs[0][0]
    world = dry(limit_ms=first + 10 * 60000)
    gone = [(first + 100, first + 5 * 60000)]
    world.deaf, world.absent = (gone, {}) if trouble == "deaf" else ([], {"relay": gone})
    run(world)
    zeros = [closed for _, line, closed in world.writes if line.split(";")[2] == "0"]
    assert zeros and not any(zeros)
    assert len([1 for row in world.rows() if row[2] == ""]) >= 4
    assert world.rows()[-1][2] == "0"  # opened again


def test_a_lost_order_to_open_is_sent_again_before_anything_else():
    world = dry(events=[(10000, "A")])
    world.write_ms = 5000
    first = run(world).runs[0][0]
    end = first + DOSE_MS
    world = dry(events=[(10000, "A")])
    world.write_ms = 5000
    world.deaf = [(first + 100, end + 1000)]
    run(world)
    assert world.runs[0][1] <= end + 1000 + 200
    assert not any(closed for _, _, closed in world.writes)


def test_a_relay_deaf_for_long_is_told_and_opened_as_soon_as_it_hears():
    first = run(dry()).runs[0][0]
    world = dry(limit_ms=90000)
    world.deaf = [(first + 100, first + 40000)]
    run(world)
    assert "Pompe à couper" in world.page_at(first + 30000)
    assert world.runs[0][1] <= first + 40000 + 2500
    assert len(world.runs) == 1


# --- what the board adds to the twin program: the blocked bus, the watchdog


@pytest.mark.parametrize("trouble", [{"absent": {"relay": [(0, 1500)]}}, {"deaf": [(0, 2500)]}])
def test_the_start_insists_until_the_relay_left_closed_is_open(trouble):
    world = dry(events=())
    world.contact(True)
    vars(world).update(trouble)
    run(world)
    (_, end), *others = world.runs
    assert end <= 2600
    assert world.pages[0][0] >= end
    assert not others


def test_the_start_goes_on_without_a_relay():
    world = dry(events=(), limit_ms=6000)
    world.absent = {"relay": [(0, FOREVER)]}
    run(world)
    assert 3000 <= world.pages[0][0] <= 3500
    assert world.pages[0][1][:3:2] == ["Relais absent", "Pompe à couper"]


@pytest.mark.parametrize("i2c_ms", [100, 2000])
def test_a_dose_keeps_its_duration_when_the_i2c_bus_is_blocked(i2c_ms):
    """The buttons of the library read the D-pad on this bus: nothing may wait for it."""
    world = dry(limit_ms=60000)
    world.i2c_ms = i2c_ms
    run(world)
    assert len(world.runs) == 1
    assert DOSE_MS <= durations(world)[0] <= DOSE_MS + MARGIN_MS


def test_a_very_short_press_during_a_dose_pauses_the_program_after_it():
    """Too short to be seen on the pin; the interrupt of the button keeps it."""
    first = run(dry()).runs[0][0]
    world = dry(events=[(1000, "A"), (first + 502, "A")], limit_ms=first + 60000)
    world.tap_ms = 1
    run(world)
    assert durations(world)[0] <= DOSE_MS + MARGIN_MS
    assert world.pages[-1][1][-1] == "A : démarrer"


def test_the_watchdog_is_short_during_a_dose_only():
    world = run(dry(limit_ms=2 * CYCLE_MS))
    assert len(world.runs) == 2
    (_, first), *others = world.dogs
    assert first == 30000
    assert [ms for _, ms in others] == [5000, 30000] * 2
    for (start, end), short, long in zip(world.runs, others[::2], others[1::2], strict=True):
        assert start - 50 <= short[0] <= start
        assert end <= long[0] <= end + 50
    assert world.hungry <= 100  # far from the 5 s


def test_the_watchdog_leaves_the_time_for_the_slowest_answers():
    """20 s: the longest wait of the library for a write. No reset, so no line cut."""
    world = dry(events=[(30000, "A")], limit_ms=10 * 60000)
    world.write_ms = 20000
    run(world)
    assert 20000 <= world.hungry < 25000


def test_the_watchdog_waits_for_the_answer_about_the_file():
    world = dry(events=(), limit_ms=10 * 60000)
    world.lines = ["autre;fichier"]
    assert run(world).dogs == []


# --- missing modules


def test_no_water_without_the_sensor():
    world = dry(limit_ms=5 * 60000)
    world.absent = {"sensor": [(0, FOREVER)]}
    run(world)
    assert world.runs == []
    assert world.pages[-1][1][1:3] == ["--", "Capteur absent"]
    assert {row[1] for row in world.rows()} == {""}  # an empty cell, never nan
    assert "nan" not in world.data()


def test_a_sensor_that_comes_back_is_confirmed_again():
    world = dry(limit_ms=40000)
    world.absent = {"sensor": [(3000, 20000)]}
    run(world)
    assert len(world.runs) == 1
    assert world.runs[0][0] >= 20000 + 2000 * (CONFIRM - 1)


def test_no_water_and_no_dose_counted_without_the_relay():
    world = dry(events=[(5000, "A")], limit_ms=60000)
    world.absent = {"relay": [(0, 30000)]}
    run(world)
    assert "Relais absent" in world.page_at(25000)
    assert len(world.runs) == 1
    assert world.runs[0][0] >= 30000
    assert world.rows()[-1][3] == "1"


def test_a_relay_unplugged_during_a_dose_gets_no_dose_until_it_is_back():
    first = run(dry()).runs[0][0]
    world = dry(limit_ms=first + 2 * WAIT_MS, soil=0.0)
    world.gain = 0.01
    back = first + 1.5 * WAIT_MS
    world.absent = {"relay": [(first + 1000, back)]}
    run(world)
    assert len(world.runs) == 2
    assert world.runs[0][1] <= back + 2500  # opened as soon as it is back
    assert world.runs[1][0] > back


# --- the number of doses


def test_doses_without_effect_stop_the_watering_and_are_told():
    world = dry(limit_ms=2 * HOUR)
    world.gain = 0.0
    run(world)
    assert len(world.runs) == USELESS
    assert world.pages[-1][1][0] == "Arrêt"
    assert "Vérifier l'eau" in world.pages[-1][1]
    assert world.pages[-1][1][-1] == "A : reprendre"
    assert int(world.rows()[-1][0]) > 7000  # the measures go on


def test_a_after_the_alarm_starts_the_watering_again():
    at = (USELESS + 1) * CYCLE_MS
    world = dry(events=[(1000, "A"), (at, "A")], limit_ms=2 * at)
    world.gain = 0.0
    assert len(run(world).runs) == 2 * USELESS


@pytest.mark.parametrize("noise", [0.5, 1.0])
def test_an_empty_tank_is_seen_through_the_noise_of_the_sensor(noise):
    for seed in range(12):
        draw = random.Random(seed)
        world = dry(limit_ms=6 * HOUR)
        world.forced = lambda now, draw=draw: draw.gauss(LOW - 5.0, noise)
        run(world, SLOW)
        assert len(world.runs) <= USELESS + 1, seed
        assert "Vérifier l'eau" in world.pages[-1][1]


def test_wild_readings_before_a_dose_do_not_hide_an_empty_tank():
    world = dry(limit_ms=2 * HOUR)
    readings = []

    def reading(now):  # one reading in three is much too low, before one dose in two
        readings.append(now)
        wild = len(world.runs) % 2 == 0 and len(readings) % 3 == 0
        return LOW - 5.0 - (9 if wild else 0)

    world.forced = reading
    assert len(run(world).runs) == USELESS


def test_the_alarm_stays_until_a_whatever_the_sensor_reads():
    """The probe put back in a wet soil does not fill the tank."""
    world = dry(limit_ms=2 * HOUR)
    world.forced = lambda now: HIGH + 5.0 if HOUR < now < 1.2 * HOUR else LOW - 5.0
    run(world)
    assert len(world.runs) == USELESS
    assert "Vérifier l'eau" in world.pages[-1][1]


def test_a_slow_rise_is_not_an_empty_tank():
    world = dry(limit_ms=(USELESS + 3) * CYCLE_MS)
    world.gain = 0.4 * RISE / (DOSE_MS / 1000)  # less than the expected rise for each dose
    run(world)
    assert len(world.runs) > USELESS
    assert not any(texts[0] == "Arrêt" for _, texts in world.pages)


def test_only_doses_without_effect_in_a_row_stop_the_watering():
    world = dry(limit_ms=(2 * USELESS + 2) * CYCLE_MS)
    # The reading rises after one dose out of USELESS only.
    world.forced = lambda now: LOW - 10.0 + RISE * ((len(world.runs) + 1) // USELESS)
    run(world)
    assert len(world.runs) > 2 * USELESS
    assert not any(texts[0] == "Arrêt" for _, texts in world.pages)


def test_a_slow_soil_is_not_drowned():
    """The probe feels the water late: first order, 10 minutes. A model, not a measure."""
    world = dry(limit_ms=6 * HOUR)
    felt = [world.soil, 0]

    def reading(now):
        felt[0] += (world.soil - felt[0]) * (1 - math.exp((felt[1] - now) / 600000))
        felt[1] = now
        return felt[0]

    world.forced = reading
    run(world)
    assert HIGH <= world.soil <= HIGH + 2 * world.gain * DOSE_MS / 1000


def test_a_tank_that_runs_dry_after_a_rise_stops_the_watering():
    world = dry(limit_ms=2 * HOUR)
    # One dose without effect, one that works, then nothing more.
    world.forced = lambda now: LOW - 5.0 + (RISE if len(world.runs) >= 2 else 0)
    run(world)
    assert len(world.runs) == 2 + USELESS
    assert "Vérifier l'eau" in world.pages[-1][1]


def test_a_soil_that_dries_during_the_doses_is_an_empty_tank():
    world = dry(limit_ms=2 * HOUR)
    world.gain, world.drying = 0.0, 5.0
    assert len(run(world).runs) == USELESS


def test_the_doses_of_24_hours_are_limited_then_start_again():
    world = dry(limit_ms=30 * HOUR)

    def reading(now):  # each dose is felt for 12 hours, never enough; the last one is not felt
        felt = len([1 for a, _ in world.runs if now - a < 12 * HOUR])
        return 1.0 + RISE * min(felt, PER_DAY - 1)

    assert reading(0) + RISE * PER_DAY < HIGH
    world.forced = reading
    run(world, SLOW)
    starts = [a for a, _ in world.runs]
    assert len(starts) == 2 * PER_DAY  # the soil dried since: not taken for an empty tank
    for i, a in enumerate(starts):
        assert len([b for b in starts[i:] if b - a < 24 * HOUR]) <= PER_DAY
    assert "Limite 24 h" in world.page_at(12 * HOUR)
    last = starts[PER_DAY - 1]  # the message stays: it does not blink at each reading
    held = [world.page_at(last + 2 * HOUR + i * 1000) for i in range(60)]
    assert all("Limite 24 h" in page for page in held)


def test_a_does_not_reset_the_limit_of_24_hours():
    events = [(1000 + i * 1200000, "A") for i in range(70)]
    world = dry(events=events, limit_ms=23 * HOUR)
    world.gain = 0.0
    run(world, SLOW)
    assert len(world.runs) == PER_DAY


# --- the file


def test_one_line_a_minute_and_one_at_each_change_of_the_pump():
    world = run(dry(limit_ms=1000 + 15 * 60000))
    assert len(world.runs) == 2
    rows = world.rows()
    assert rows[0] == ["0", f"{LOW - 5:.1f}", "0", "0"]
    changes = [r for a, r in pairwise(rows) if a[2] != r[2]]
    assert len(changes) == 2 * len(world.runs)
    assert [r[3] for r in changes] == ["1", "1", "2", "2"]
    for (a, b), on, off in zip(world.runs, changes[::2], changes[1::2], strict=True):
        assert abs(int(on[0]) - (a - 1000) / 1000) <= 1.1
        assert abs(int(off[0]) - (b - 1000) / 1000) <= 1.1
    minutes = [int(r[0]) // 60 for r in rows if r not in changes]
    assert minutes == list(range(15))  # one in each minute, no drift


def test_the_time_goes_on_during_a_pause_and_nothing_is_written():
    world = run(World(events=[(1000, "A"), (10000, "A"), (200000, "A")], limit_ms=210000))
    assert [int(r[0]) for r in world.rows()] == [0, 199]


def test_a_line_is_written_at_once_when_the_program_starts_again():
    world = run(World(events=[(1000, "A"), (10000, "A"), (20000, "A")], limit_ms=70000))
    assert [int(r[0]) for r in world.rows()][:2] == [0, 19]


def test_without_disk_the_screen_says_it_and_the_watering_goes_on():
    world = dry(events=[(5000, "A")])
    world.disk = False
    run(world)
    assert "sans fichier" in world.pages[-1][1]
    assert len(world.runs) == 1
    assert f"\n0;{LOW - 5:.1f};0;0\n" in "\n".join(world.console) + "\n"


def test_a_refused_write_is_tried_again_at_the_next_minute():
    world = World(limit_ms=4 * 60000)
    world.fails = [(60000, 62000)]
    run(world)
    assert "sans fichier" in world.page_at(100000)
    assert [int(r[0]) // 60 for r in world.rows()] == [0, 2, 3]
    assert "sans fichier" not in world.pages[-1][1]


@pytest.mark.parametrize("soil, doses", [(LOW - 5.0, 3), (LOW + 10.0, 0)])
def test_a_full_file_is_told_and_the_watering_goes_on(soil, doses):
    world = dry(limit_ms=HOUR, soil=soil)
    world.lines = [HEADER] + ["99999;45.2;0;12"] * 987
    assert MAX_BYTES - 200 < len(world.data()) < MAX_BYTES - 100
    run(world)
    assert len(world.data()) <= MAX_BYTES
    assert "fichier plein" in world.pages[-1][1]
    assert world.pages[-1][1][0] == "Arrosage"  # the page of releve.py is replaced
    assert (len(world.runs) >= doses) if doses else (world.runs == [])


def test_nothing_is_cut_on_the_small_screen():
    # World.page() refuses the texts that would be cut.
    world = dry(events=[(1000, "A"), (5000, "A")])
    world.screen_px = NARROW
    world.lines = ["autre;fichier"]
    run(world)
    assert world.pages[0][1] == ["Autre fichier", "?", "B : effacer", "A : continuer"]
    assert "Pompe : marche" in world.page_at(world.runs[0][0] + 100)


def test_the_announced_duration_fits_in_one_file():
    lines = (MAX_BYTES - len(HEADER + "\n")) // len("99999;100.0;0;999\n")
    lines -= 2 * PER_DAY
    hours = lines * setting("arrosage", "PERIODE_S") / 3600
    assert hours >= 14
    assert "14 heures" in header("arrosage")


# --- the clock, the screen, the size


@pytest.mark.parametrize("before_ms", [500, 12000, 14000, 60000, 14000 + WAIT_MS])
def test_the_program_goes_on_when_ticks_ms_wraps(before_ms):
    expected = run(dry(limit_ms=2 * CYCLE_MS))
    world = run(dry(limit_ms=2 * CYCLE_MS, start=TICKS_PERIOD - before_ms))
    assert world.runs == expected.runs
    assert world.rows() == expected.rows()
    assert world.pages == expected.pages


def test_a_is_read_often_and_the_screen_is_not_drawn_without_a_reason():
    world = run(dry(limit_ms=10 * 60000))
    assert world.asleep <= 60
    assert len(world.pages) < 60


def test_the_pump_is_told_on_the_screen_during_a_dose():
    world = run(dry())
    assert "Pompe : marche" in world.page_at(world.runs[0][0] + 100)
    assert "Pompe : marche" not in world.pages[-1][1]


def test_the_docstring_tells_the_dangers():
    doc = header("arrosage")
    warning = doc[
        doc.index("ATTENTION. Ne jamais laisser la pompe en service sans surveillance") : doc.index(
            "Eau et électricité"
        )
    ]
    for words in (
        "se débranche",
        "se bloque",
        "peut rester fermé",
        "réservoir dont toute l",
        "chien de garde",
        "ne remplace pas la surveillance",
        "Avant de téléverser",
        "interrupteur",
    ):
        assert words in warning
    for words in (
        "au-dessus du réservoir",
        "Jamais le secteur",
        "diode",
        "valeurs de départ, non essayées",
    ):
        assert words in doc
