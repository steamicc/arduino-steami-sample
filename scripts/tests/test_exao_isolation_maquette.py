# SPDX-License-Identifier: GPL-3.0-or-later
"""examples/exao/isolation-maquette, with the cases of test_isolation_maquette.py of
micropython-steami-sample.
"""

from __future__ import annotations

from itertools import pairwise

import pytest
from ecran import NARROW
from exao_deux_modules import EXAO, FOREVER, HAS_COMPILER, MAX_BYTES, World, flat, program

pytestmark = pytest.mark.skipif(not HAS_COMPILER, reason="g++ is not installed")

HEADER = "serie;temps_s;dedans_c;dehors_c"
NAN = float("nan")


def at(value, *spans):
    """A module with this temperature (a number, or its values from a time on) in these periods."""
    values = value if isinstance(value, list) else [(-FOREVER, value)]
    return values, spans or ((-FOREVER, FOREVER),)


class House(World):
    """`modules`: identifier -> at(...)."""

    def __init__(self, a=(), b=(), modules=None, limit_ms=100000) -> None:
        super().__init__([(t, "A") for t in a] + [(t, "B") for t in b], limit_ms)
        self.modules = {"aa": at(45.0), "bb": at(20.0)} if modules is None else modules

    def settings(self) -> list[str]:
        text = super().settings()
        for name, (values, spans) in self.modules.items():
            text += [f"plugged {name} {flat(spans)}", f"values {name} {flat(values)}"]
        return text


def run(world: House) -> House:
    world.run(program("isolation-maquette"))
    assert world.name in ("ISOLE.CSV", "")
    assert "nan" not in world.console + world.data()
    return world


def lines(world):
    return [";".join(row) for row in world.rows()]


def times(world, series="1"):
    return [int(row[1]) for row in world.rows() if row[0] == series]


def test_nothing_is_recorded_before_a() -> None:
    world = run(House())
    assert world.lines == [HEADER]
    shown = ["Isolation", "Dedans 45.0 °C", "Dehors 20.0", "B : échanger", "A : démarrer"]
    assert world.pages[-1][1] == shown


def test_one_line_every_ten_seconds_from_the_start() -> None:
    world = run(House(a=[5000], limit_ms=36000))
    assert lines(world) == ["1;0;45.0;20.0", "1;10;45.0;20.0", "1;20;45.0;20.0", "1;30;45.0;20.0"]
    assert world.page_at(28500) == ["Série 1", "Dedans 45.0 °C", "Écart 25.0 °C", "22 s"]


def test_the_deadlines_do_not_drift_with_slow_writes() -> None:
    world = House(a=[1000], limit_ms=30 * 60000 + 2000)
    world.write_ms = 700
    world.show_ms = 100
    assert times(run(world)) == list(range(0, 1801, 10))


def test_a_stops_the_series_and_starts_the_next_one() -> None:
    world = run(House(a=[1000, 25000, 60000], limit_ms=75000))
    found = [row[:2] for row in world.rows()]
    assert found == [["1", "0"], ["1", "10"], ["1", "20"], ["2", "0"], ["2", "10"]]
    assert world.page_at(26000)[0] == "Isolation"
    assert world.page_at(61000)[0] == "Série 2"


def test_a_series_without_a_line_does_not_use_a_number() -> None:
    modules = {"aa": at(45.0, (20000, FOREVER))}
    world = run(House(a=[1000, 4000, 30000], modules=modules, limit_ms=35000))
    assert lines(world) == ["1;0;45.0;"]


@pytest.mark.parametrize(
    "seconds,text",
    [(42, "42 s"), (754, "12 min 34 s"), (3600, "1 h 00 min"), (36000, "10 h 00 min")],
)
def test_the_duration_on_the_screen(seconds, text) -> None:
    world = run(House(a=[0, 1000], limit_ms=1000 + seconds * 1000 + 200))
    assert any(texts[-1] == text for _, texts in world.pages)


def test_one_module_alone_is_inside_and_the_outside_cell_is_empty() -> None:
    world = run(House(a=[5000], modules={"bb": at(45.0)}, limit_ms=16000))
    assert world.page_at(4000) == ["Isolation", "Dedans 45.0 °C", "Dehors --", "A : démarrer"]
    assert world.pages[-1][1] == ["Série 1", "Dedans 45.0 °C", "Dehors --", "10 s"]
    assert lines(world) == ["1;0;45.0;", "1;10;45.0;"]


def test_b_with_one_module_changes_nothing() -> None:
    world = run(House(b=[3000], modules={"bb": at(45.0)}, limit_ms=9000))
    assert world.pages[-1][1][1] == "Dedans 45.0 °C"


def test_b_exchanges_the_two_modules_at_rest() -> None:
    world = run(House(a=[5000], b=[3000], limit_ms=8000))
    assert world.page_at(3100)[1:3] == ["Dedans 20.0 °C", "Dehors 45.0"]  # at once
    assert lines(world) == ["1;0;20.0;45.0"]


def test_b_twice_gives_the_first_places_back() -> None:
    world = run(House(a=[7000], b=[3000, 5000], limit_ms=8000))
    assert lines(world) == ["1;0;45.0;20.0"]


def test_b_during_a_series_does_nothing_even_after_its_end() -> None:
    world = run(House(a=[1000, 25000], b=[12000], limit_ms=40000))
    assert {tuple(row[2:]) for row in world.rows()} == {("45.0", "20.0")}
    assert world.pages[-1][1][1] == "Dedans 45.0 °C"


def test_no_module_at_all() -> None:
    world = run(House(a=[5000], modules={}, limit_ms=60000))
    assert world.page_at(4000) == ["Isolation", "Dedans --", "Dehors --", "A : démarrer"]
    assert world.pages[-1][1][:3] == ["Série 1", "Dedans --", "Dehors --"]
    assert world.lines == [HEADER]
    assert world.asleep <= 50


def test_the_inside_module_unplugged_writes_no_line_and_comes_back() -> None:
    modules = {"aa": at(45.0, (0, 14000), (43000, FOREVER)), "bb": at(20.0)}
    world = run(House(a=[1000], modules=modules, limit_ms=62000))
    assert times(world) == [0, 10, 42, 50, 60]  # 42: still tried for the measure of 40 s
    assert world.page_at(30000)[1:3] == ["Dedans --", "Dehors 20.0"]
    assert {tuple(row[2:]) for row in world.rows()} == {("45.0", "20.0")}


def test_the_outside_module_unplugged_leaves_its_cell_empty() -> None:
    modules = {"aa": at(45.0), "bb": at(20.0, (0, 14000), (43000, FOREVER))}
    world = run(House(a=[1000], modules=modules, limit_ms=62000))
    assert times(world) == [0, 10, 20, 30, 40, 50, 60]
    assert [row[3] for row in world.rows()] == ["20.0", "20.0", "", "", "", "20.0", "20.0"]


@pytest.mark.parametrize("first", ["aa", "bb"])
@pytest.mark.parametrize("swapped", [False, True])
def test_both_unplugged_then_plugged_in_any_order_keep_their_places(first, swapped) -> None:
    back = {"aa": 40000, "bb": 40000, first: 25000}
    modules = {
        "aa": at(45.0, (0, 12000), (back["aa"], FOREVER)),
        "bb": at(20.0, (0, 12000), (back["bb"], FOREVER)),
    }
    world = run(House(a=[5000], b=[3000] if swapped else [], modules=modules, limit_ms=80000))
    inside, outside = ("20.0", "45.0") if swapped else ("45.0", "20.0")
    assert len(world.rows()) >= 5
    for row in world.rows():
        assert row[2] == inside
        assert row[3] in (outside, "")
    assert world.rows()[-1][2:] == [inside, outside]


def test_the_only_module_unplugged_comes_back_inside() -> None:
    # The second object can take it, when it comes back between the reads of the two.
    for back in range(22000, 24000, 20):
        world = House(a=[1000], modules={"aa": at(45.0, (0, 14010), (back, FOREVER))})
        world.limit_ms = 42000
        world.read_ms = 40
        run(world)
        assert all(row[2:] == ["45.0", ""] for row in world.rows())
        assert times(world)[-1] >= 30


def test_a_third_module_is_ignored() -> None:
    # It comes while the outside one is unplugged: its place is kept.
    modules = {
        "aa": at(45.0),
        "bb": at(20.0, (0, 14000), (43000, FOREVER)),
        "cc": at(99.0, (15000, 40000)),
    }
    world = run(House(a=[1000], modules=modules, limit_ms=62000))
    cells = [row[2:] for row in world.rows()]
    assert cells == [["45.0", "20.0"]] * 2 + [["45.0", ""]] * 3 + [["45.0", "20.0"]] * 2


def test_a_module_that_answers_zero_is_still_asleep() -> None:
    modules = {"aa": at([(0, 45.0), (10500, 0.0), (12500, 45.0)]), "bb": at(20.0)}
    world = run(House(a=[1000], modules=modules, limit_ms=22000))
    assert all(row[2:] == ["45.0", "20.0"] for row in world.rows())
    assert times(world) == [0, 12, 20]  # tried again, with its real time


def test_the_first_answer_of_a_module_still_asleep_is_ignored() -> None:
    modules = {"aa": at([(0, 0.0), (11500, 45.0)], (10500, FOREVER))}
    world = run(House(a=[1000], modules=modules, limit_ms=22000))
    assert lines(world) == ["1;12;45.0;", "1;20;45.0;"]


@pytest.mark.parametrize("inside,outside", [(15.0, 0.0), (0.0, -5.0), (0.0, 0.0)])
def test_a_real_zero_is_a_temperature(inside, outside) -> None:
    world = run(House(a=[5000], modules={"aa": at(inside), "bb": at(outside)}, limit_ms=16000))
    assert world.page_at(4000)[1:3] == [f"Dedans {inside} °C", f"Dehors {outside}"]
    assert lines(world) == [f"1;0;{inside};{outside}", f"1;10;{inside};{outside}"]


def test_the_first_zero_near_zero_is_kept() -> None:
    steps = [(t, 0.0 if t % 4000 < 2000 else 0.1) for t in range(0, 40000, 2000)]
    world = run(House(a=[5000], modules={"aa": at(15.0), "bb": at(steps)}, limit_ms=36000))
    assert {row[3] for row in world.rows()} <= {"0.0", "0.1"}


def test_a_sudden_zero_is_kept_at_the_next_read() -> None:
    outside = at([(0, 20.0), (12000, 0.0)], (0, 9000), (12000, FOREVER))
    world = run(House(a=[1000], modules={"aa": at(15.0), "bb": outside}, limit_ms=32000))
    assert [row[3] for row in world.rows()] == ["20.0", "", "0.0", "0.0"]


def test_the_exchange_moves_the_last_temperatures_too() -> None:
    # After B, the sudden 0 of a restart is compared with the 45 of the same module.
    modules = {"aa": at([(0, 45.0), (11500, 0.0), (13500, 45.0)]), "bb": at(0.0)}
    world = run(House(b=[11000], modules=modules, limit_ms=20000))
    assert "Dehors 0.0" not in [texts[2] for time, texts in world.pages if time > 11100]
    assert world.pages[-1][1][1:3] == ["Dedans 0.0 °C", "Dehors 45.0"]


@pytest.mark.parametrize("silent_ms,second", [(1500, 12), (3500, 14), (5600, 16), (6500, 20)])
def test_a_late_measure_has_its_real_time(silent_ms, second) -> None:
    modules = {"aa": at(45.0, (0, 10500), (11000 + silent_ms, FOREVER))}
    world = run(House(a=[1000], modules=modules, limit_ms=32000))
    assert times(world) == sorted({0, second, 20, 30})


def test_a_missed_read_is_given_up_after_a_few_seconds() -> None:
    modules = {"aa": at([(0, 45.0), (10500, NAN), (19000, 45.0)])}
    world = run(House(a=[1000], modules=modules, limit_ms=32000))
    assert times(world) == [0, 20, 30]


def test_negative_temperatures_and_gaps() -> None:
    world = run(House(a=[5000], modules={"aa": at(-12.34), "bb": at(-10.0)}, limit_ms=8000))
    assert world.page_at(4000)[1:3] == ["Dedans -12.3 °C", "Dehors -10.0"]
    assert world.pages[-1][1][2] == "Écart -2.3 °C"
    assert lines(world) == ["1;0;-12.3;-10.0"]


def test_a_small_negative_value_is_not_minus_zero() -> None:
    world = run(House(a=[5000], modules={"aa": at(-0.03), "bb": at(-0.01)}, limit_ms=8000))
    assert world.page_at(4000)[1:3] == ["Dedans 0.0 °C", "Dehors 0.0"]
    assert world.pages[-1][1][2] == "Écart 0.0 °C"
    assert lines(world) == ["1;0;0.0;0.0"]


def test_the_series_number_goes_on_after_a_restart() -> None:
    world = House(a=[1000], limit_ms=12000)
    # Long enough to end in another sector; the last line was cut by the loss of power.
    world.lines = [HEADER, *[f"{1 + k // 40};{k * 10};45.0;20.0" for k in range(100)], "4;9"]
    run(world)
    assert lines(world)[-2:] == ["4;0;45.0;20.0", "4;10;45.0;20.0"]
    assert "\n\n4;0;" in world.data()  # the blank line between two starts


@pytest.mark.parametrize("count", range(1, 60))
def test_the_last_number_is_found_wherever_the_file_ends(count) -> None:
    world = House(a=[1000], limit_ms=2000)
    world.lines = [HEADER, *[f"{k + 1};0;45.0;" for k in range(count)]]
    run(world)
    assert world.rows()[-1][:2] == [str(count + 1), "0"]


def test_the_last_number_is_found_in_a_file_of_five_whole_series() -> None:
    world = House(a=[1000], limit_ms=2000)
    world.lines = [HEADER]
    for series in range(1, 6):
        world.lines += ["", *[f"{series};{t};45.0;20.0" for t in range(0, 1801, 10)]]
    assert len(world.data()) > 14800
    run(world)
    assert lines(world)[-1] == "6;0;45.0;20.0"


def test_the_last_number_not_readable_starts_at_one() -> None:
    def start(good_reads=None):
        world = House(a=[1000], limit_ms=2000)
        world.lines = [HEADER, *[f"7;{t};45.0;20.0" for t in range(0, 300, 10)]]
        world.good_reads = good_reads
        return run(world)

    reads = start().sectors
    assert lines(start())[-1].startswith("8;0;")
    for lost in (1, 2):  # the last two reads are those of the number
        assert lines(start(reads - lost))[-1].startswith("1;0;")


def test_b_held_at_the_start_erases_the_file() -> None:
    world = House(a=[5000], b=[0], limit_ms=8000)
    world.held_b = [(0, 3000)]
    world.lines = [HEADER, "7;0;45.0;20.0"]
    run(world)
    assert lines(world) == ["1;0;45.0;20.0"]  # and that press exchanged nothing


def test_nothing_is_cut_on_the_small_screen() -> None:
    # World.run() refuses the texts that would be cut.
    world = House(a=[100, 5000], limit_ms=20000)
    world.width = NARROW
    world.lines = ["autre;fichier"]
    run(world)
    assert world.pages[0][1] == ["Autre fichier", "?", "B : effacer", "A : continuer"]
    assert world.pages[-1][1] == ["Sans fichier", "Dedans 45.0 °C", "Écart 25.0 °C", "14 s"]


def test_the_press_that_answers_the_recorder_does_not_start() -> None:
    world = House(a=[100], limit_ms=30000)
    world.lines = ["autre;fichier"]
    run(world)
    assert world.lines == ["autre;fichier"]
    assert world.pages[-1][1][0] == "Sans fichier"
    assert world.pages[-1][1][-1] == "A : démarrer"


def test_without_disk_the_measures_go_on_in_the_console() -> None:
    world = House(a=[5000], limit_ms=16000)
    world.disk = False
    run(world)
    assert world.pages[-1][1][0] == "Sans fichier"
    assert "1;10;45.0;20.0" in world.console


def test_a_refused_write_is_said_and_tried_again_at_the_next_measure() -> None:
    world = House(a=[1000], limit_ms=32000)
    world.fails = [(10000, 12000)]
    run(world)
    assert times(world) == [0, 20, 30]
    assert world.page_at(14000)[0] == "Sans fichier"
    assert world.pages[-1][1][0] == "Série 1"


def test_a_full_file_is_said_and_the_series_goes_on_in_the_console() -> None:
    world = House(a=[1000, 180000], limit_ms=185000)
    world.lines = [HEADER]
    while len(world.data()) <= MAX_BYTES - 170:
        world.lines.append("3;1800;45.0;20.0")
    run(world)
    assert MAX_BYTES - 16 < len(world.data()) <= MAX_BYTES
    assert world.page_at(175000)[0] == "Fichier plein"
    assert world.pages[-1][1][0] == "Fichier plein"
    assert "4;170;45.0;20.0" in world.console


@pytest.mark.parametrize("before_wrap", [500, 1000, 3000, 15000])
def test_the_time_goes_on_when_millis_wraps(before_wrap) -> None:
    world = House(a=[1000], limit_ms=42000)
    world.before_wrap = before_wrap
    assert times(run(world)) == [0, 10, 20, 30, 40]


def test_a_is_read_often_and_the_page_is_drawn_only_when_it_changes() -> None:
    world = run(House(a=[1000, 30000], limit_ms=60000))
    assert world.asleep <= 50
    assert all(a[1] != b[1] for a, b in pairwise(world.pages))
    assert len(world.events["read"]) <= 2 * 45  # a read every two seconds and per deadline


def test_the_header_tells_the_first_library_that_reads_a_real_env_sensor() -> None:
    source = (EXAO / "isolation-maquette" / "isolation-maquette.ino").read_text(encoding="utf-8")
    assert "// Bibliothèque STeaMi 0.85.5 ou plus récente" in source
