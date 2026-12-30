# SPDX-License-Identifier: GPL-3.0-or-later
"""examples/exao/panneau-oriente, with the cases of test_panneau_oriente.py of
micropython-steami-sample.
"""

from __future__ import annotations

import math

import pytest
from ecran import NARROW
from exao_deux_modules import (
    EXAO,
    FOREVER,
    HAS_COMPILER,
    MAX_BYTES,
    World,
    execute,
    flat,
    program,
)

pytestmark = pytest.mark.skipif(not HAS_COMPILER, reason="g++ is not installed")

HEADER = "serie;mode;temps_s;angle;gauche_pct;droite_pct"
G, D = "aa", "bb"  # ids of the two Light Sensors; at first, the smallest one is the left one
GONE_MS = 2000  # the library still believes in an unplugged module for that long


class Panel(World):
    def __init__(self, presses=(), limit_ms=60000) -> None:
        super().__init__(presses, limit_ms)
        self.lamp = 120  # direction of the light, degrees
        self.absent = {}  # sensor id, "servo" or "power" -> [(from, to)]
        self.silent = ()  # the sensors are there but do not answer
        self.replaced = {}  # sensor id -> (time, new id)
        self.held = None  # angle the servo module already holds at start
        self.status = {}  # status of the Power module, POWERING otherwise -> [(from, to)]
        self.overloads = ()
        self.unnoticed = False  # the library does not see the restarts of the Servo module

    def settings(self) -> list[str]:
        text = super().settings()
        for name in (G, D):
            spans, start = [], -FOREVER
            for out, back in self.absent.get(name, ()):
                spans.append((start, out))
                start = back
            text.append(f"plugged {name} {flat([*spans, (start, FOREVER)])}")
        for name, change in self.replaced.items():
            text.append(f"replaced {name} {flat([change])}")
        for name in ("servo", "power"):
            text.append(f"absent {name} {flat(self.absent.get(name, ()))}")
        text.append(f"silent {flat(self.silent)}")
        text.append(f"lamp {-FOREVER} {self.lamp}")
        text.append(f"overloads {' '.join(str(at) for at in self.overloads)}")
        for name, spans in self.status.items():
            text.append(f"status {name} {flat(spans)}")
        if self.unnoticed:
            text.append("unnoticed")
        if self.held is not None:
            text.append(f"held {self.held}")
        return text

    def run(self, path):
        super().run(path)
        self.angles = [(at, int(texts[0])) for at, texts in self.events.get("angle", ())]
        writes = self.events.get("write", ())
        self.writes = [at for at, _ in writes]
        self.arms = [int(texts[0]) for _, texts in writes]  # real direction of the panel
        self.arm = self.angles[-1][1] if self.angles else 90
        return self

    def moves(self, a=0, b=math.inf):
        """The different angles sent between two times."""
        kept = []
        for at, angle in self.angles:
            if a <= at < b and (not kept or kept[-1] != angle):
                kept.append(angle)
        return kept

    def level(self, name, arm):
        side = -20 if name == G else 20  # the right one looks to the large angles
        return 80 * max(0, math.cos(math.radians(self.lamp - arm - side)))


def sketch():
    return program("panneau-oriente", "PANNEAU")


def run(world: Panel) -> Panel:
    world.run(sketch())
    assert world.name in ("PANNEAU.CSV", "")
    assert "nan" not in world.console + world.data()
    assert all(30 <= angle <= 150 or world.held for angle in world.moves())
    return world


def column(world, n, series="1"):
    return [row[n] for row in world.rows() if row[0] == series]


def changes(world):
    """The times at which the angle changes."""
    pairs = zip(world.angles, world.angles[1:])
    return [after[0] for before, after in pairs if after[1] != before[1]]


# --- the computations


def test_a_step_towards_the_light() -> None:
    calls = {
        "pas 90 40 50": "91",  # more light on the right: to the large angles
        "pas 90 50 40": "89",
        "pas 90 0 100": "91",  # one step at most, whatever the difference
        "pas 90 40 43": "90",  # dead zone, limit included
        "pas 90 43 40": "90",
        "pas 90 40 43.1": "91",
        "pas 150 0 100": "150",
        "pas 30 100 0": "30",
        "approcher 120 90": "119",
        "approcher 60 90": "61",
        "approcher 90 90": "90",
        "echeance 0": "2000",
        "echeance 1999": "2000",
        "echeance 2000": "4000",
        "echeance 5000000000": "5000002000",
        "attribuer - - a b": "a b",
        "attribuer b a a b": "b a",  # after an exchange
        "attribuer b a a c": "c a",  # replaced by another module
        "attribuer b c a c": "a c",
        "attribuer c b a b": "a b",
        "attribuer x y a b": "a b",
    }
    assert execute(sketch(), ["calcul"], "\n".join(calls) + "\n").splitlines() == [*calls.values()]


# --- before a series


def test_nothing_moves_and_nothing_is_written_before_a() -> None:
    world = run(Panel(limit_ms=20000))
    assert world.angles == []
    assert world.lines == [HEADER]
    assert world.pages[-1][1] == ["Panneau suit", "65.1 %", "G51 D79", "A : démarrer"]


def test_the_presses_of_the_start_do_not_count() -> None:
    world = run(Panel([(0, "A"), (0, "B"), (0, "LEFT")], limit_ms=20000))
    assert world.angles == []
    first = world.pages[0][1]
    assert first[0] == "Panneau suit"
    assert first[2] == "G51 D79"  # not exchanged: the lamp is on the right


def test_b_exchanges_the_two_sensors() -> None:
    world = run(Panel([(5000, "B")], limit_ms=10000))
    assert world.page_at(4900)[2] == "G51 D79"
    assert world.page_at(5100)[2] == "G79 D51"


def test_the_pad_changes_the_mode_both_ways() -> None:
    world = run(Panel([(2000, "LEFT"), (4000, "RIGHT")], limit_ms=6000))
    assert world.page_at(3000)[0] == "Panneau fixe"
    assert world.page_at(5000)[0] == "Panneau suit"


def test_left_and_right_together_change_the_mode_once() -> None:
    world = run(Panel([(2000, "LEFT"), (2000, "RIGHT")], limit_ms=6000))
    assert world.pages[-1][1][0] == "Panneau fixe"


# --- a series


def test_the_panel_follows_the_light() -> None:
    world = run(Panel([(1000, "A")], limit_ms=30000))
    angles = [int(a) for a in column(world, 3)]
    assert angles[0] == 90
    assert abs(angles[-1] - 120) <= 5
    assert set(column(world, 1)) == {"suit"}
    assert [int(t) for t in column(world, 2)] == list(range(0, 2 * len(angles), 2))
    # Bounded steps, and never faster than 5 degrees a second.
    moves = world.moves()
    assert all(abs(b - a) <= 1 for a, b in zip(moves, moves[1:]))
    assert all(b - a >= 200 for a, b in zip(changes(world), changes(world)[1:]))
    # At rest in the dead zone: no hunting.
    assert len(world.moves(20000)) == 1


@pytest.mark.parametrize("write_ms", [150, 700])
def test_slow_writes_do_not_bring_two_steps_closer(write_ms) -> None:
    world = Panel([(1000, "A")], limit_ms=20000)
    world.write_ms = write_ms
    run(world)
    assert len(changes(world)) > 15
    assert all(b - a >= 200 for a, b in zip(changes(world), changes(world)[1:]))


def test_a_line_holds_the_angle_of_its_light() -> None:
    world = run(Panel([(1000, "A")], limit_ms=20000))
    assert len(world.rows()) > 5
    for _, _, _, angle, left, right in world.rows():
        assert float(left) == pytest.approx(world.level(G, int(angle)), abs=0.051)
        assert float(right) == pytest.approx(world.level(D, int(angle)), abs=0.051)


def test_the_fixed_panel_stays_in_the_middle() -> None:
    world = run(Panel([(1000, "RIGHT"), (2000, "A")], limit_ms=30000))
    assert world.moves() == [90]
    assert set(column(world, 1)) == {"fixe"}
    assert set(column(world, 3)) == {"90"}


def test_following_gives_more_light_than_staying() -> None:
    world = run(Panel([(1000, "A"), (31000, "A"), (32000, "LEFT"), (33000, "A")]))

    def mean(series):
        rows = [r for r in world.rows() if r[0] == series]
        return sum(float(r[4]) + float(r[5]) for r in rows) / len(rows)

    assert mean("1") > mean("2")


@pytest.mark.parametrize("lamp,limit", [(185, 150), (-5, 30)])
def test_the_limits_stop_the_arm(lamp, limit) -> None:
    world = Panel([(1000, "A")], limit_ms=60000)
    world.lamp = lamp
    assert run(world).moves()[-1] == limit


def test_the_next_series_goes_back_to_the_middle_slowly_before_the_first_line() -> None:
    world = run(Panel([(1000, "A"), (20000, "A"), (21000, "A")], limit_ms=40000))
    before = world.moves(0, 20000)[-1]
    assert world.moves(20050, 21000) == []  # stopped: the arm is left where it is
    back = world.moves(21000)
    assert abs(back[0] - before) <= 1
    assert all(abs(b - a) <= 1 for a, b in zip(back, back[1:]))
    assert column(world, 3, "2")[0] == "90"
    assert column(world, 2, "2")[0] == "0"
    assert "vers le milieu" in world.page_at(22000)


def test_a_stops_the_way_to_the_middle_and_uses_no_series_number() -> None:
    world = Panel([(1000, "A"), (2000, "A"), (4000, "A")], limit_ms=25000)
    world.held = 130
    run(world)
    assert world.moves(2050, 4000) == []
    assert {row[0] for row in world.rows()} == {"1"}


@pytest.mark.parametrize("held", [130, 45.4, 10])
def test_an_arm_already_held_by_the_module_leaves_without_a_jump(held) -> None:
    world = Panel([(1000, "A")], limit_ms=25000)
    world.held = held
    moves = run(world).moves()
    assert abs(moves[0] - held) <= 1.5
    assert all(abs(b - a) <= 1 for a, b in zip(moves, moves[1:]))
    assert len(world.rows()) > 0


@pytest.mark.parametrize("held", [None, "mute"])
def test_an_arm_nobody_holds_is_sent_to_the_middle(held) -> None:
    world = Panel([(1000, "A")], limit_ms=4000)
    world.held = held
    assert run(world).angles[0][1] == 90


def test_the_output_is_switched_on_once_after_the_first_angle() -> None:
    world = run(Panel([(1000, "A")], limit_ms=20000))
    assert [at for at, _ in world.events["on"]] == [world.angles[0][0]]


def test_the_output_is_switched_on_again_after_a_restart_of_the_module() -> None:
    world = hole("servo", (8000, 12000))
    run(world)
    assert len(world.events["on"]) == 2
    assert world.events["on"][1][0] >= 12000


def test_a_restart_that_the_library_misses_does_not_leave_the_output_off() -> None:
    # Two restarts in a few seconds: the restart counter of the announces does not go back.
    world = hole("servo", (6000, 6700), limit_ms=25000)
    world.unnoticed = True
    run(world)
    assert len(world.events["on"]) == 2
    assert float(world.rows()[-1][4]) == pytest.approx(world.level(G, world.arm), abs=0.051)


def test_a_servo_that_does_not_tell_its_angle_does_not_block_the_series() -> None:
    world = Panel([(1000, "A")], limit_ms=20000)
    world.held = "mute"
    run(world)
    assert len(world.rows()) > 5
    assert not any("Servo absent" in texts for _, texts in world.pages)


def test_the_arm_has_a_second_to_settle_before_the_first_line() -> None:
    world = run(Panel([(1000, "A")], limit_ms=4000))
    assert 1000 <= world.writes[1] - world.angles[0][0] <= 1500  # writes[0]: the header


def test_b_and_the_pad_do_nothing_during_a_series_nor_after_it() -> None:
    presses = [(1000, "A"), (4000, "B"), (4100, "LEFT"), (20000, "A")]
    world = run(Panel(presses, limit_ms=25000))
    assert set(column(world, 1)) == {"suit"}
    assert max(world.moves()) > 110  # still to the light: not exchanged
    assert world.pages[-1][1][0] == "Panneau suit"


def test_a_press_during_a_slow_write_is_kept() -> None:
    world = Panel([(1000, "A"), (8300, "A")], limit_ms=20000)
    world.write_ms = 400
    run(world)
    assert int(column(world, 2)[-1]) <= 8
    assert world.pages[-1][1][-1] == "A : démarrer"


def test_the_servo_is_reminded_of_its_angle_when_it_does_not_change() -> None:
    world = run(Panel([(500, "LEFT"), (1000, "A")], limit_ms=20000))
    times = [at for at, _ in world.angles]
    assert all(b - a <= 1300 for a, b in zip(times[1:], times[2:]))
    assert len(times) <= 19 + len(world.rows())  # one a second, and one before each line


# --- missing modules


def hole(name, *spans, presses=((1000, "A"),), limit_ms=40000):
    world = Panel(presses, limit_ms=limit_ms)
    world.absent[name] = list(spans)
    return world


MISSING = [
    (G, "Capteur absent"),
    (D, "Capteur absent"),
    ("servo", "Servo absent"),
    ("power", "Power absent"),
]


@pytest.mark.parametrize("name,text", MISSING)
def test_a_module_missing_from_the_start_is_told_and_nothing_moves(name, text) -> None:
    world = run(hole(name, (0, FOREVER)))
    assert text in world.pages[-1][1]
    assert world.angles == []
    assert world.lines == [HEADER]


@pytest.mark.parametrize("name,text", MISSING)
def test_a_module_unplugged_stops_the_arm_then_the_series_goes_on(name, text) -> None:
    world = run(hole(name, (5000, 15000)))
    page = world.page_at(14000)
    assert text in page
    if name in (G, D):
        assert page[1] == "--"
    seen = 5100 + (GONE_MS if name == "power" else 0)  # the library tells it that late
    assert len(world.moves(seen, 15000)) == 0
    times = [int(t) for t in column(world, 2)]
    assert not [t for t in world.writes if seen <= t < 15000]
    assert [t for t in times if t > 20]
    assert abs(world.arm - 120) <= 5
    assert times[-3:] == list(range(times[-3], times[-3] + 6, 2))  # back on the whole periods


@pytest.mark.parametrize("at", range(5000, 7400, 200))
@pytest.mark.parametrize("gap", [300, 1500, 4000])
def test_a_servo_unplugged_while_it_turns_gives_no_wrong_angle_and_no_jump(at, gap) -> None:
    world = hole("servo", (at, at + gap), limit_ms=25000)
    world.lamp = 150
    run(world)
    before = world.moves(0, at)[-1]
    after = world.moves(at + gap)
    assert 90 < before < 150  # it was turning
    assert abs(after[0] - before) <= 1
    assert not [t for t in world.writes if at <= t < at + gap]
    for row, arm in zip(world.rows(), world.arms[1:]):  # arms[0]: the header
        assert abs(int(row[3]) - arm) <= 1  # the arm leaves for its next step before the line
    if gap > 1000:
        assert "Servo absent" in world.page_at(at + 1000)
    assert len([t for t in world.writes if t >= at + gap]) > 3


def test_a_servo_unplugged_at_rest_stops_the_lines() -> None:
    world = run(hole("servo", (8100, 20000), presses=[(500, "LEFT"), (1000, "A")]))
    assert not [t for t in world.writes if 8100 <= t < 20000]
    assert "Servo absent" in world.page_at(9500)


def test_a_power_module_that_does_not_feed_stops_the_arm_and_is_told() -> None:
    world = Panel([(1000, "A")], limit_ms=30000)
    world.status = {"DISALLOWED": [(5000, 12000)]}
    run(world)
    assert "Power inactif" in world.page_at(6500)
    assert world.moves(6100, 12000) == []
    assert not [t for t in world.writes if 6100 <= t < 12000]
    assert abs(world.arm - 120) <= 5


def test_the_arm_never_starts_on_a_power_module_that_does_not_feed() -> None:
    world = Panel([(100, "A")], limit_ms=10000)
    world.status = {"DISALLOWED": [(-FOREVER, FOREVER)]}
    run(world)
    assert world.angles == []
    assert world.lines == [HEADER]


@pytest.mark.parametrize("status", ["OVERPROVISION", "none"])
def test_another_source_or_a_lost_answer_does_not_stop_the_arm(status) -> None:
    world = Panel([(1000, "A")], limit_ms=30000)
    world.status = {status: [(-FOREVER, FOREVER)]}
    assert abs(run(world).arm - 120) <= 5


def test_an_overload_just_after_the_start_is_heard() -> None:
    world = Panel(limit_ms=3000)
    world.overloads = [500]
    assert "Surcharge" in run(world).page_at(2000)


def test_the_sides_survive_two_modules_unplugged_and_plugged_in_the_other_order() -> None:
    world = Panel([(1000, "B")], limit_ms=20000)
    world.absent = {G: [(3000, 9000)], D: [(4000, 7000)]}
    run(world)
    assert world.page_at(2900)[2] == "G79 D51"
    assert world.pages[-1][1][2] == "G79 D51"


def test_the_first_sides_follow_the_identifiers_not_the_order_of_arrival() -> None:
    world = Panel(limit_ms=20000)
    world.absent = {G: [(0, 5000)]}
    assert run(world).pages[-1][1][2] == "G51 D79"


def test_a_replaced_sensor_takes_the_side_of_the_missing_one() -> None:
    world = Panel(limit_ms=20000)
    world.absent = {G: [(3000, 5000)]}
    world.replaced = {G: (5000, "cc")}
    assert run(world).pages[-1][1][2] == "G51 D79"


def test_a_read_without_an_answer_moves_nothing_and_writes_no_nan() -> None:
    world = Panel([(1000, "A")], limit_ms=20000)
    world.silent = [(5900, 6500)]
    run(world)
    assert world.moves(5900, 6500) == []
    assert len(column(world, 2)) >= 8  # late, not lost


def test_an_overload_stops_the_arm_and_is_told() -> None:
    world = Panel([(1000, "A")], limit_ms=30000)
    world.status = {"OVERLOAD": [(5000, 8000)]}
    run(world)
    assert "Surcharge" in world.page_at(7000)
    assert world.moves(6100, 8000) == []
    assert "Surcharge" not in world.pages[-1][1]
    assert abs(world.arm - 120) <= 5


def test_a_short_overload_stays_on_the_screen_for_a_while() -> None:
    world = Panel(limit_ms=20000)
    world.overloads = [5000]
    run(world)
    assert "Surcharge" in world.page_at(9000)
    assert "Surcharge" not in world.pages[-1][1]


def test_an_overload_that_cuts_the_modules_is_still_called_an_overload() -> None:
    world = Panel(limit_ms=8000)
    world.overloads = [5000]
    world.absent = {name: [(5000, FOREVER)] for name in (G, D, "servo", "power")}
    assert "Surcharge" in run(world).pages[-1][1]


# --- the file


def test_without_disk_the_screen_says_it_and_the_measures_go_on() -> None:
    world = Panel([(5000, "A"), (30000, "A"), (31000, "A")], limit_ms=50000)
    world.disk = False
    run(world)
    assert "sans fichier" in world.page_at(4000)
    assert "sans fichier" in world.pages[-1][1]  # a new series does not open it
    assert world.pages[-1][1][2].startswith(f"{world.arm}°")  # the sides are still told
    assert "1;suit;0;90;" in world.console
    assert world.lines == []


def test_a_file_full_during_a_series_is_told_and_the_arm_goes_on() -> None:
    world = Panel([(1000, "A"), (40000, "A"), (41000, "A")], limit_ms=60000)
    world.lines = [HEADER]
    while len(world.data()) <= 15700:
        world.lines.append("1;suit;120;92;45.1;47.3")
    run(world)
    assert MAX_BYTES - 40 < len(world.data()) <= MAX_BYTES
    assert "fichier plein" in world.pages[-1][1]
    assert world.pages[-1][1][0] == "Panneau suit"  # the page of releve.cpp is replaced
    assert abs(world.arm - 120) <= 5
    assert "\n2;suit;0;90;" in world.console


def test_a_refused_write_is_tried_again_at_the_next_series() -> None:
    world = Panel([(1000, "A"), (15000, "A"), (16000, "A")], limit_ms=40000)
    world.fails = [(5000, 7000)]
    run(world)
    assert "sans fichier" in world.page_at(12000)
    assert len(column(world, 2, "2")) > 3
    assert "\n2;suit;0;90;" in world.data()


def test_nothing_is_cut_on_the_small_screen() -> None:
    # World.run() refuses the texts that would be cut.
    world = Panel([(100, "A"), (3000, "RIGHT"), (5000, "A")], limit_ms=20000)
    world.width = NARROW
    world.lines = ["autre;fichier"]
    run(world)
    assert world.pages[0][1] == ["Autre fichier", "?", "B : effacer", "A : continuer"]
    assert world.pages[-1][1][0].startswith("Panneau ")
    assert world.pages[-1][1][3:] == ["sans fichier", "A : arrêter"]


def test_the_file_of_another_program_is_never_written_after_the_choice_without_file() -> None:
    world = Panel([(100, "A"), (5000, "A")], limit_ms=20000)
    world.lines = ["autre;fichier"]
    run(world)
    assert world.lines == ["autre;fichier"]
    assert "1;suit;0;90;" in world.console


def test_the_announced_duration_fits_in_one_file() -> None:
    count = (MAX_BYTES - len(HEADER + "\n")) // len("99;suit;9999;150;100.0;100.0\n")
    assert count * 2 >= 18 * 60
    source = (EXAO / "panneau-oriente" / "panneau-oriente.ino").read_text(encoding="utf-8")
    assert "18 minutes" in source


# --- the clock and the screen


@pytest.mark.parametrize("before_ms", [500, 1500, 3000, 9900, 12000])
def test_the_series_goes_on_when_millis_wraps(before_ms) -> None:
    def go(before_wrap):
        world = Panel([(1000, "A")], limit_ms=30000)
        world.before_wrap = before_wrap
        world.status = {"OVERLOAD": [(20000, 22000)]}
        return run(world)

    expected, world = go(1000000), go(before_ms)
    assert any("Surcharge" in texts for _, texts in expected.pages)
    assert world.rows() == expected.rows()
    assert world.angles == expected.angles
    assert world.pages == expected.pages


def test_a_is_read_often_and_the_page_is_drawn_only_when_it_changes() -> None:
    world = run(Panel([(1000, "A")], limit_ms=30000))
    assert world.asleep <= 50
    assert all(a[1] != b[1] for a, b in zip(world.pages, world.pages[1:]))
    assert len([at for at, _ in world.pages if 5000 <= at < 15000]) <= 11
