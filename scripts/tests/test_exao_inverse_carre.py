# SPDX-License-Identifier: GPL-3.0-or-later
"""examples/exao/inverse-carre, with the cases of test_inverse_carre.py of micropython-steami-sample:
a lamp, a card and a fake Solar Sensor.
"""

from __future__ import annotations

import ctypes
import math
import re
from itertools import pairwise

import pytest
from ecran import NARROW
from exao_monde import (
    HAS_COMPILER,
    MAX_BYTES,
    NAN,
    TICKS_PERIOD,
    header,
    load,
    setting,
)
from exao_monde import World as AnyWorld

pytestmark = pytest.mark.skipif(not HAS_COMPILER, reason="g++ is not installed")

HEADER = "point;distance_cm;lumiere_pct;fond_pct;corrigee_pct;produit"


class World(AnyWorld):
    """A lamp switched on at `lamp_at`, which gives `power / distance²` over a background."""

    file = "CARRE.CSV"

    def __init__(self, events=(), limit_ms=60000, start=0):
        super().__init__(events, limit_ms, start)
        self.background = 2.0
        self.lamp_at = 10000
        self.power = 45000.0  # percent × cm²
        self.mm = lambda now: 500  # -1: no target
        self.noise = lambda now: 0.0  # added to the light, in points
        self.unplugged = []  # (from, to): the Solar Sensor does not answer
        self.stuck = None  # time from which the ToF is mute: set_fast() does not repair it
        self.has_tof = True
        self.fast = []  # times of set_fast()
        self.fast_refused = False  # set_fast() fails, although the ToF answers
        self.read_ms = 40
        self.light_reads = []  # times
        self.searched = None  # pages drawn before the first use of the Jacdac bus
        self.search_ms = 0  # length of this first use

    def far(self):
        if not self.has_tof or (self.stuck is not None and self.now >= self.stuck):
            return -1
        return self.mm(self.now)

    def level(self):
        if any(a <= self.now < b for a, b in self.unplugged):
            return NAN
        level = self.background + self.noise(self.now)
        mm = self.mm(self.now)
        if self.now >= self.lamp_at and mm > 0:
            level += self.power / (mm / 10) ** 2
        return max(0.0, min(100.0, level))

    def set_fast(self):
        self.fast.append(self.now)
        return self.has_tof and not self.fast_refused

    def distance(self):
        self.now += self.read_ms
        return self.far()

    def light(self):
        if self.searched is None:
            self.searched = len(self.pages)
            self.now += self.search_ms
        self.light_reads.append(self.now)
        return self.level()


def run(world: World, settings=()) -> World:
    return world.run("inverse-carre", settings)


class Pure:
    """The calculations alone, and the settings."""

    ECART_LUMIERE = setting("inverse-carre", "ECART_LUMIERE")

    @staticmethod
    def program():
        program = load("inverse-carre")
        program.refusal.restype = ctypes.c_char_p
        return program

    def moyenne_et_ecart(self, values):
        results = (ctypes.c_double * 2)()
        self.program().mean((ctypes.c_double * len(values))(*values), len(values), results)
        return tuple(results)

    def refus_lumiere(self, values, mean, deviation):
        array = (ctypes.c_double * len(values))(*values)
        reason = self.program().refusal(
            array, len(values), ctypes.c_double(mean), ctypes.c_double(deviation)
        )
        return reason and reason.decode()

    def calculer(self, *values):
        text = ctypes.create_string_buffer(100)
        self.program().columns(*map(ctypes.c_double, values), text)
        *texts, product = text.value.decode().split(";")
        return (*texts, int(product))


pure = Pure()

FOND = (1000, "B")  # background at 1 s, lamp off; the lamp is on from 10 s


# --- The calculations


def test_the_mean_and_the_deviation() -> None:
    assert pure.moyenne_et_ecart([5.0]) == (5.0, 0)
    assert pure.moyenne_et_ecart([2, 4, 4, 4, 5, 5, 7, 9]) == (5, 2)


def test_the_corrected_light_and_the_product() -> None:
    # 20.00 % - 2.00 % at 50.0 cm: 18.00 × 2 500
    assert pure.calculer(20.0, 2.0, 500) == ("50.0", "20.00", "2.00", "18.00", 45000)


def test_the_columns_agree_with_each_other_after_rounding() -> None:
    for light, background, mm in ((12.346, 1.004, 333.4), (3.3349, 0.0051, 1204.6)):
        d, total, back, corrected, product = pure.calculer(light, background, mm)
        assert float(corrected) == pytest.approx(float(total) - float(back), abs=1e-9)
        assert product == pytest.approx(float(corrected) * float(d) ** 2, abs=0.51)


def test_the_columns_are_rounded_to_the_nearest() -> None:
    columns = pure.calculer(12.346, 1.006, 333.6)
    assert columns == ("33.4", "12.35", "1.01", "11.34", 12650)  # 11.34 × 33.4²


def test_the_product_is_constant_when_the_law_holds() -> None:
    products = [pure.calculer(2 + 45000 / (d * d), 2.0, 10 * d)[4] for d in (25, 50, 75, 100)]
    assert max(products) - min(products) < 0.01 * 45000


def test_a_light_below_the_background_gives_a_negative_corrected_light() -> None:
    assert pure.calculer(1.5, 2.0, 500)[3] == "-0.50"
    assert pure.calculer(1.95, 2.0, 500)[3] == "-0.05"


def test_the_reasons_to_refuse_a_light() -> None:
    assert pure.refus_lumiere([50.0] * 4, 50.0, 0.0) is None
    assert pure.refus_lumiere([50.0, 100.0], 75.0, 25.0) == "Capteur saturé"
    assert pure.refus_lumiere([99.0] * 4, 99.0, 0.0) == "Capteur saturé"
    limit = 50.0 * pure.ECART_LUMIERE / 100
    assert pure.refus_lumiere([50.0] * 4, 50.0, limit - 0.01) is None
    assert pure.refus_lumiere([50.0] * 4, 50.0, limit + 0.01) == "Lumière varie"
    # In a weak light, a few hundredths of a point are not a variation.
    assert pure.refus_lumiere([0.1, 0.2], 0.15, 0.05) is None
    assert pure.refus_lumiere([1.0, 5.0], 3.0, 2.0) == "Lumière varie"


# --- The program


def test_the_program_starts_on_the_lamp_off_and_asks_for_the_background() -> None:
    world = run(World(limit_ms=8000))
    assert world.searched == 0  # the module is searched before the first page
    assert world.pages[-1][1] == ["Inverse carré", "2.0 %", "lampe éteinte", "B : fond"]
    assert world.lines == [HEADER]


def test_a_point_without_background_is_refused_with_its_reason() -> None:
    world = run(World(events=[(12000, "A")], limit_ms=16000))
    assert world.page_at(14000) == ["Inverse carré", "--", "Fond à mesurer", "B : fond"]
    assert world.lines == [HEADER]


def test_the_background_then_a_point() -> None:
    world = run(World(events=[FOND, (15000, "A")], limit_ms=40000))
    assert world.rows() == [["1", "50.0", "20.00", "2.00", "18.00", "45000"]]
    assert "1;50.0;20.00;2.00;18.00;45000" in world.console
    assert ["Inverse carré", "2.00 %", "fond mesuré", "allumer lampe"] in world.pages_between(
        1000, 10000
    )
    assert ["Inverse carré", "18.00 %", "1 : 50.0 cm", "prod. 45000"] in world.pages_between(
        15000, 25000
    )
    # Back to the live values, to place the board for the next point.
    assert world.pages[-1][1] == ["Inverse carré", "20.0 %", "à 50.0 cm", "A point B fond"]


def test_the_points_follow_the_law_and_the_product_stays_constant() -> None:
    world = World(events=[FOND], limit_ms=130000)
    places = [250, 400, 600, 800, 1000]
    world.events += [(20000 * k + 15000, "A") for k in range(5)]
    world.mm = lambda now: places[min(int(max(0, now - 12000) // 20000), 4)]
    rows = run(world).rows()
    assert [row[0] for row in rows] == ["1", "2", "3", "4", "5"]
    assert [row[1] for row in rows] == ["25.0", "40.0", "60.0", "80.0", "100.0"]
    products = [int(row[5]) for row in rows]
    assert max(products) - min(products) < 0.01 * 45000


def test_a_point_is_the_mean_of_several_readings_after_the_hand_has_left() -> None:
    world = World(events=[FOND, (15000, "A")], limit_ms=30000)
    world.noise = lambda now: 0.3 if (now // 50) % 2 else -0.3
    # The hand hides the lamp for almost two seconds after the press.
    light = world.level
    world.level = lambda: 1.0 if 15000 <= world.now < 16950 else light()
    rows = run(world).rows()
    assert float(rows[0][2]) == pytest.approx(20, abs=0.31)


def test_a_point_takes_the_time_and_the_readings_told() -> None:
    """2 s of wait, then 20 readings in about 4 s: the numbers of the docstring."""
    world = run(World(events=[FOND, (15000, "A")], limit_ms=30000))
    end = min(at for at, texts in world.pages if texts[1] == "18.00 %")
    measured = [at for at in world.light_reads if 15100 <= at < end]
    assert 2000 <= measured[0] - 15000 <= 2200
    assert len(measured) == 20
    assert 3500 <= end - measured[0] <= 4500


def flickering(depth, phase):
    """A lamp on the 50 Hz mains, whose light varies at 100 Hz by ± `depth`."""
    world = World(events=[FOND, (15000, "A")], limit_ms=30000)

    def light():
        wave = 1 + depth * math.sin(2 * math.pi * (world.now + phase) / 10)
        return 2.0 + (18.0 * wave if world.now >= world.lamp_at else 0.0)

    world.level = light
    return world


@pytest.mark.parametrize("read_ms", [30, 33, 38, 40, 43, 50])
@pytest.mark.parametrize("phase", [0, 2.5, 7.5])
def test_a_lamp_that_flickers_on_the_mains_is_refused(read_ms, phase) -> None:
    world = flickering(0.3, phase)
    world.read_ms = read_ms
    run(world)
    assert refused(world, "Lumière varie")
    assert world.lines == [HEADER]


@pytest.mark.parametrize("read_ms", [30, 33, 38, 40, 43, 50])
@pytest.mark.parametrize("phase", [0, 2.5, 7.5])
def test_a_light_flicker_does_not_shift_the_mean(read_ms, phase) -> None:
    world = flickering(0.06, phase)
    world.read_ms = read_ms
    assert int(run(world).rows()[0][5]) == pytest.approx(45000, rel=0.01)


def test_the_two_measures_show_the_same_page() -> None:
    """The screen lights the room too: its share must be the same in the background."""
    world = run(World(events=[FOND, (15000, "A")], limit_ms=30000))
    during = [[p for p in world.pages_between(a, a + 1500)] for a in (1000, 15000)]
    assert during[0][-1] == during[1][-1] == ["Inverse carré", "...", "Mesure", "A : arrêter"]


def test_the_dispersion_is_told_in_the_console() -> None:
    world = run(World(events=[FOND, (15000, "A")], limit_ms=30000))
    told = [line for line in world.console if "Écart-type" in line]
    # No distance is measured with the background.
    assert told == [
        "Écart-type : lumière 0.00 point",
        "Écart-type : lumière 0.00 point, distance 0.0 mm",
    ]


def refused(world, reason, what="point refusé"):
    pages = [texts for _, texts in world.pages]
    return ["Inverse carré", "--", reason, what] in pages


def test_a_saturated_sensor_refuses_the_point() -> None:
    world = World(events=[FOND, (15000, "A")], limit_ms=30000)
    world.mm = lambda now: 200  # 112 % asked
    run(world)
    assert refused(world, "Capteur saturé")
    assert world.lines == [HEADER]


def test_one_saturated_reading_is_enough() -> None:
    world = World(events=[FOND, (15000, "A")], limit_ms=30000)
    world.mm = lambda now: 219  # 95.8 % with the background
    world.noise = lambda now: 10.0 if 18000 <= now < 18200 else 0.0
    run(world)
    assert refused(world, "Capteur saturé")


def test_a_light_that_varies_refuses_the_point() -> None:
    world = World(events=[FOND, (15000, "A")], limit_ms=30000)
    world.noise = lambda now: 8.0 if now > 17500 else 0.0
    run(world)
    assert refused(world, "Lumière varie")
    assert world.lines == [HEADER]


def test_a_distance_that_varies_refuses_the_point() -> None:
    world = World(events=[FOND, (15000, "A")], limit_ms=30000)
    world.level = lambda: 20.0 if world.now > 10000 else 2.0
    world.mm = lambda now: 500 + (now - 15000) // 40 if now > 15000 else 500
    run(world)
    assert refused(world, "Distance varie")
    assert world.lines == [HEADER]


def test_no_card_refuses_the_point() -> None:
    world = World(events=[FOND, (15000, "A")], limit_ms=30000)
    world.level = lambda: 20.0 if world.now > 10000 else 2.0
    world.mm = lambda now: -1
    run(world)
    assert refused(world, "Carton non vu")
    assert world.lines == [HEADER]
    assert world.pages[-1][1] == ["Inverse carré", "20.0 %", "Carton non vu", "A point B fond"]


def test_an_unplugged_solar_sensor_refuses_the_point_then_comes_back() -> None:
    world = World(events=[FOND, (15000, "A"), (40000, "A")], limit_ms=60000)
    world.unplugged = [(14000, 35000)]
    run(world)
    assert refused(world, "Solar absent")
    assert world.page_at(34000) == ["Inverse carré", "--", "Solar absent", "A point B fond"]
    assert world.page_at(39000)[1] == "20.0 %"
    assert [row[0] for row in world.rows()] == ["1"]  # a refused point takes no number
    assert not any("nan" in line for line in world.lines)


def test_one_missed_reading_of_each_sensor_does_not_refuse_the_point() -> None:
    world = World(events=[FOND, (15000, "A")], limit_ms=30000)
    world.unplugged = [(17500, 17600)]
    world.mm = lambda now: -1 if 18000 <= now < 18100 else 500
    light = world.level
    world.level = lambda: light() if world.mm(world.now) > 0 else 20.0
    run(world)
    assert world.rows()[0][1:3] == ["50.0", "20.00"]


@pytest.mark.parametrize(("missed", "rows"), [(5, 1), (6, 0)])
def test_five_missed_readings_are_accepted_not_six(missed, rows) -> None:
    world = World(events=[FOND, (15000, "A")], limit_ms=30000)
    left = [missed]
    light = world.level

    def some_missed():
        if world.now >= 17000 and left[0]:
            left[0] -= 1
            return NAN
        return light()

    world.level = some_missed
    assert len(run(world).rows()) == rows
    assert refused(world, "Solar absent") == (not rows)


def test_a_lamp_left_off_refuses_the_point() -> None:
    world = World(events=[FOND, (15000, "A")], limit_ms=30000)
    world.lamp_at = 1000000
    run(world)
    assert refused(world, "Trop sombre")
    assert world.lines == [HEADER]


def test_a_corrected_light_smaller_than_its_noise_refuses_the_point() -> None:
    world = World(events=[FOND, (15000, "A")], limit_ms=30000)
    world.power = 250.0  # 0.1 point at 50 cm
    world.noise = lambda now: 0.2 if (now // 330) % 2 else -0.2
    run(world)
    assert refused(world, "Trop sombre")


@pytest.mark.parametrize(("back", "light"), [(0.9951, 1.0049), (1.0049, 1.0051)])
def test_a_steady_light_hardly_above_the_background_refuses_the_point(back, light) -> None:
    """The first one would be written 1.00 - 1.00 = 0.00, the second one 0.01 for 0.0002."""
    world = World(events=[FOND, (15000, "A")], limit_ms=30000)
    world.mm = lambda now: 1000
    world.level = lambda: light if world.now > 10000 else back
    run(world)
    assert refused(world, "Trop sombre")
    assert world.lines == [HEADER]


def test_the_background_needs_no_card() -> None:
    world = World(events=[FOND], limit_ms=9000)
    world.mm = lambda now: -1
    assert ["Inverse carré", "2.00 %", "fond mesuré", "allumer lampe"] in [
        texts for _, texts in run(world).pages
    ]


@pytest.mark.parametrize(
    ("level", "reason"),
    [
        (lambda now: 100.0, "Capteur saturé"),
        (lambda now: 20.0 if now > 4000 else 2.0, "Lumière varie"),
        (lambda now: NAN, "Solar absent"),
    ],
)
def test_a_wrong_background_is_refused(level, reason) -> None:
    world = World(events=[FOND, (20000, "A")], limit_ms=30000)
    world.level = lambda: level(world.now)
    run(world)
    assert refused(world, reason, "fond refusé")
    assert ["Inverse carré", "--", "Fond à mesurer", "B : fond"] in [t for _, t in world.pages]
    assert world.lines == [HEADER]


def test_a_refused_background_keeps_the_previous_one() -> None:
    world = World(events=[FOND, (15000, "B"), (35000, "A")], limit_ms=50000)
    world.unplugged = [(14000, 30000)]
    run(world)
    assert refused(world, "Solar absent", "fond refusé")
    assert world.rows()[0][3] == "2.00"


def test_a_new_background_is_used_for_the_next_points() -> None:
    world = World(events=[FOND, (15000, "A"), (30000, "B"), (45000, "A")], limit_ms=60000)
    lamp = world.level

    def light():
        if world.now < 28000:
            return lamp()
        return 5.0 + (18.0 if world.now > 40000 else 0.0)

    world.level = light
    assert [row[3:5] for row in run(world).rows()] == [["2.00", "18.00"], ["5.00", "18.00"]]


@pytest.mark.parametrize("after", [500, 3500])
def test_a_stops_a_measure_without_writing(after) -> None:
    world = World(events=[FOND, (15000, "A"), (15000 + after, "A")], limit_ms=30000)
    run(world)
    assert world.lines == [HEADER]
    assert world.page_at(15000 + after + 500)[1] == "20.0 %"  # at once back to the live values
    assert world.asleep <= 250


def test_b_during_a_point_is_forgotten() -> None:
    world = World(events=[FOND, (15000, "A"), (17000, "B")], limit_ms=40000)
    run(world)
    assert len(world.rows()) == 1
    assert len([1 for _, texts in world.pages if texts[1] == "..."]) == 2


def test_the_result_stays_a_few_seconds_and_a_press_ends_it() -> None:
    world = run(World(events=[FOND, (15000, "A"), (23500, "A")], limit_ms=50000))
    shown = [at for at, texts in world.pages if texts[1] == "18.00 %"]
    measures = [at for at, texts in world.pages if texts[1] == "..."]
    assert len(shown) == 2
    assert shown[0] < 23500 <= measures[2] < 23600
    live = min(at for at, _ in world.pages if at > shown[1])
    assert 4000 <= live - shown[1] <= 7000


def test_the_presses_during_the_start_up_do_not_count() -> None:
    world = run(World(events=[(0, "A"), (0, "B")], limit_ms=5000))
    assert not any(texts[1] in ("...", "--") for _, texts in world.pages)


def test_a_press_during_the_search_of_the_module_does_not_count() -> None:
    world = World(events=[(300, "A")], limit_ms=5000)
    world.search_ms = 600
    run(world)
    assert not any(texts[1] in ("...", "--") for _, texts in world.pages)


def test_a_mute_distance_sensor_refuses_the_point_and_is_not_set_up_again() -> None:
    """After a reset the driver needs a new VL53L1X object: set_fast() would not be enough."""
    world = World(events=[FOND, (40000, "A")], limit_ms=55000)
    world.stuck = 12000
    run(world)
    assert refused(world, "Carton non vu")
    assert world.lines == [HEADER]
    assert len(world.fast) == 1


def test_the_points_go_on_when_the_fast_mode_is_refused_once() -> None:
    """The library then measures in its normal mode: slower, but the distance is right."""
    world = World(events=[FOND, (15000, "A")], limit_ms=60000)
    world.read_ms = 200
    world.fast_refused = True
    assert [row[1] for row in run(world).rows()] == ["50.0"]


def test_a_distance_measured_before_the_wait_is_thrown_away() -> None:
    world = World(events=[FOND, (15000, "A")], limit_ms=30000)
    reads = []

    def mm(now):
        """The sensor keeps its last measure until it is read."""
        old = reads and now - reads[-1] > 1500
        return 540 if old else 500

    world.level = lambda: 20.0 if world.now > 10000 else 2.0
    world.mm = mm
    distance = world.far

    def read():
        value = distance()
        reads.append(world.now)
        return value

    world.far = read
    assert run(world).rows()[0][1] == "50.0"


def test_the_offset_between_the_two_sensors_is_added() -> None:
    assert setting("inverse-carre", "DECALAGE_MM") == 0
    world = World(events=[FOND, (15000, "A")], limit_ms=40000)
    run(world, {"DECALAGE_MM": 25})
    assert world.rows()[0][1] == "52.5"
    assert world.pages[-1][1][2] == "à 52.5 cm"


# --- The file


def test_nothing_is_cut_on_the_small_screen() -> None:
    # World.page() refuses the texts that would be cut, and the fake screen a value at 240 px.
    for disk in (True, False):
        world = World(events=[(4000, "B"), (15000, "A")], limit_ms=40000)
        world.screen_px, world.disk = NARROW, disk
        run(world)
        last = ["A : point", "B : fond"] if disk else ["A point B fond", "sans fichier"]
        assert world.pages[-1][1] == ["Inverse carré", "20.0 %", "à 50.0 cm", *last]


def test_without_disk_the_screen_says_it_and_the_points_go_on() -> None:
    world = World(events=[(4000, "B"), (15000, "A")], limit_ms=40000)
    world.disk = False
    run(world)
    assert "1;50.0;20.00;2.00;18.00;45000" in world.console
    assert world.pages[-1][1] == [
        "Inverse carré",
        "20.0 %",
        "à 50.0 cm",
        "A point B fond",
        "sans fichier",
    ]


def test_a_refused_write_is_said_and_the_next_point_is_tried_again() -> None:
    world = World(events=[FOND, (15000, "A"), (35000, "A")], limit_ms=55000)
    world.fails = [(14000, 30000)]
    run(world)
    assert "sans fichier" in world.page_at(30000)
    assert [row[0] for row in world.rows()] == ["2"]  # the console has the first one
    assert "sans fichier" not in world.pages[-1][1]


def test_a_full_file_is_said() -> None:
    world = World(events=[FOND], limit_ms=110000)
    world.events += [(15000 + 15000 * k, "A") for k in range(6)]
    world.lines = [HEADER]
    while len(world.data()) <= MAX_BYTES - 140:
        world.lines.append("1;50.0;20.00;2.00;18.00;45000")
    run(world)
    assert len(world.data()) <= MAX_BYTES
    assert world.pages[-1][1][-1] == "fichier plein"


def test_a_file_that_becomes_full_leaves_the_time_to_read_what_to_do() -> None:
    world = World(events=[FOND], limit_ms=70000)
    world.events += [(15000 + 10000 * k, "A") for k in range(5)]
    world.lines = [HEADER, "x" * (MAX_BYTES - 102 - len(HEADER))]  # room for three points
    run(world)
    full = ["Fichier plein", "--", "Copier le CSV", "puis B efface"]
    (shown,) = [k for k, (_, texts) in enumerate(world.pages) if texts == full]  # once
    after, result = world.pages[shown + 1]
    assert 1900 <= after - world.pages[shown][0] <= 2500
    assert (result[1], result[-1]) == ("18.00 %", "fichier plein")
    # The next point does not wait any more: 2 s, then 20 readings.
    last = [(at, texts[1]) for at, texts in world.pages if at >= 55000]
    start, end = (min(at for at, value in last if value == v) for v in ("...", "18.00 %"))
    assert end - start < 7000


def test_the_file_holds_the_number_of_points_told() -> None:
    longest = "1000;130.0;98.99;0.01;98.98;1672762\n"
    points = (MAX_BYTES - len(HEADER) - 1) // len(longest)
    told = int(re.search(r"au moins (\d+)\spoints", header("inverse-carre")).group(1))
    assert told <= points < told + 50


def test_the_file_of_another_program_is_kept_after_the_choice_without_file() -> None:
    world = World(events=[(500, "A"), (5000, "B"), (15000, "A")], limit_ms=30000)
    world.lines = ["autre;fichier"]
    run(world)
    assert world.lines == ["autre;fichier"]


def test_a_new_start_goes_on_after_a_blank_line() -> None:
    world = World(events=[FOND, (15000, "A")], limit_ms=30000)
    world.lines = [HEADER, "1;50.0;20.00;2.00;18.00;45000"]
    run(world)
    assert world.lines[2].startswith("\n1;")


# --- The rest


@pytest.mark.parametrize("before", [500, 2500, 16000, 20000])
def test_the_measures_go_on_when_ticks_ms_wraps(before) -> None:
    world = World(events=[FOND, (15000, "A")], limit_ms=40000, start=TICKS_PERIOD - before)
    assert run(world).rows() == [["1", "50.0", "20.00", "2.00", "18.00", "45000"]]


def test_the_page_is_drawn_only_when_it_changes() -> None:
    world = run(World(events=[FOND, (15000, "A")], limit_ms=60000))
    assert all(a[1] != b[1] for a, b in pairwise(world.pages))
