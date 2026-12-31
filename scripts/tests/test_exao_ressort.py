# SPDX-License-Identifier: GPL-3.0-or-later
"""Tests for examples/exao/ressort, on a simulated board.

The cases are those of scripts/tests/test_ressort.py of micropython-steami-sample.
"""

from __future__ import annotations

import math
import random
import shutil
from itertools import pairwise

import pytest
from ecran import NARROW
from exao_mouvement import PERIOD_MS, Calculation, build, run

pytestmark = pytest.mark.skipif(not shutil.which("g++"), reason="g++ is not installed")

START = "A : démarrer"
SECONDS = 10  # of a series
WRAP = (1 << 32) - 4000  # millis() goes back to 0 during the first series


@pytest.fixture(scope="module")
def program(tmp_path_factory):
    return build("ressort", tmp_path_factory.mktemp("ressort"))


@pytest.fixture(scope="module")
def period(program):
    calculation = Calculation(program)

    def result(times, distances, n):
        duration, count = calculation(times, distances, n)
        return (float(duration), int(count)) if int(count) else (None, 0)

    yield result
    calculation.close()


@pytest.fixture
def play(program):
    def go(position, **scenario):
        scenario = {"presses": [1000], "screen_ms": 80, "write_ms": 300, "start": WRAP, **scenario}
        return run(program, position, **scenario)

    return go


def sample(position, seconds, noise=0, lost=0, hole=(0, 0), seed=1):
    """Times (ms) and distances (mm) as the sketch keeps them."""
    rng = random.Random(seed)
    times, distances = [], []
    t = rng.random() * PERIOD_MS
    while t < seconds * 1000:
        if rng.random() >= lost and not hole[0] < t < hole[1]:
            times.append(round(t))
            distances.append(round(position(t) + rng.gauss(0, noise)))
        t += PERIOD_MS + rng.choice((0, 0, 0, 1))
    return times, distances, len(times)


def swing(duration, size=40, phase=0.0, damping=1e9, drift=0):
    """A mass around 400 mm; `duration` and `damping` in s, `drift` in mm for 8 s."""

    def position(ms):
        t = ms / 1000
        wave = size * math.exp(-t / damping) * math.sin(2 * math.pi * t / duration + phase)
        return 400 + wave + drift * t / 8

    return position


def pulled(duration, hold, size=40, rest=300, pull=500):
    """At rest when A is pressed, then pulled by hand to `size` mm, held `hold` ms, let go."""

    def position(ms):
        if ms < rest + pull:
            x = max(0, ms - rest) / pull
            return 400 + size * x * x * (3 - 2 * x)
        t = max(0, ms - rest - pull - hold) / 1000
        return 400 + size * math.cos(2 * math.pi * t / duration)

    return position


def spring(ms):
    return round(swing(0.8)(ms))


@pytest.mark.parametrize("duration", [0.3, 0.45, 0.7, 1, 1.4, 1.9])
@pytest.mark.parametrize(
    "conditions, most",
    [
        ({}, 0.003),
        ({"noise": 3}, 0.02),
        ({"noise": 3, "drift": 40}, 0.02),
        ({"noise": 2, "damping": 5}, 0.04),
        ({"noise": 2, "lost": 0.05}, 0.02),
    ],
)
def test_the_period_is_found(period, duration, conditions, most) -> None:
    motion = {key: conditions[key] for key in conditions.keys() & {"drift", "damping"}}
    series = {key: conditions[key] for key in conditions.keys() & {"noise", "lost"}}
    for seed in range(40):
        position = swing(duration, phase=seed * 2.4, **motion)
        value, count = period(*sample(position, SECONDS, seed=seed, **series))
        assert value == pytest.approx(1000 * duration, rel=most)
        assert count >= 3


@pytest.mark.parametrize("size", [40, -40])  # board above the mass, then below
@pytest.mark.parametrize("duration", [0.5, 1, 1.5, 2])
def test_pulling_the_mass_after_a_does_not_count_as_a_period(period, duration, size) -> None:
    found = []
    for seed in range(200):
        rng = random.Random(seed)
        motion = pulled(duration, rng.uniform(200, 800), size, rng.uniform(100, 800))
        value, _ = period(*sample(motion, SECONDS, 2, seed=seed))
        if value is not None:
            found.append(abs(value / 1000 / duration - 1))
    assert len(found) >= 186  # a refusal is allowed, but rare
    assert max(found) < 0.03


def test_what_is_no_oscillation_gives_no_period(period) -> None:
    for seed in range(100):
        assert period(*sample(lambda ms: 400, SECONDS, 5, seed=seed)) == (None, 0)
    assert period(*sample(swing(4), SECONDS)) == (None, 0)  # two periods
    assert period(*sample(swing(0.8), 2)) == (None, 0)
    assert period(*sample(lambda ms: 300 + ms / 10, SECONDS, 2)) == (None, 0)
    assert period(*sample(pulled(2, 600), 7.5)) == (None, 0)  # one of the three is the pulling


def test_a_passage_missed_in_a_hole_is_not_counted_as_a_period(period) -> None:
    for duration in (0.3, 0.45, 0.7, 1):
        for seed in range(100):
            motion = swing(duration, phase=seed * 2.4)
            value, _ = period(*sample(motion, SECONDS, 1, hole=(3000, 3500), seed=seed))
            assert value == pytest.approx(1000 * duration, rel=0.02)


@pytest.mark.parametrize("duration", [0.3, 0.4, 0.5, 0.8, 1.2, 2])
def test_no_place_of_a_hole_gives_a_wrong_period(period, duration) -> None:
    times, distances, n = sample(swing(duration, phase=duration), SECONDS, 1)
    for count in (1, 2, 5, 6, 8, 11, 14, 20, 27, 40, 60, 100, 180, n - 12):
        for first in [*range(0, n - count, 7), n - count - 1, n - count]:
            keep = [i for i in range(n) if not first <= i < first + count]
            series = [times[i] for i in keep], [distances[i] for i in keep]
            value, _ = period(*series, len(keep))
            assert value is None or value == pytest.approx(1000 * duration, rel=0.03)


def test_mostly_hidden_swings_do_not_double_the_period(period) -> None:
    times, distances, n = sample(swing(0.8), 9.6)
    for i in range(n):
        if times[i] // 800 % 2 and times[i] < 7200:
            distances[i] = max(distances[i], 400)
    assert period(times, distances, n) == (None, 0)


def test_isolated_wrong_measures_do_not_change_the_period(period) -> None:
    times, distances, n = sample(swing(0.8), SECONDS, 1)
    for i in (0, 30, 77, 140):
        distances[i] = 1200
    assert period(times, distances, n)[0] == pytest.approx(800, rel=0.005)


@pytest.mark.parametrize("size, found", [(13, False), (17, True)])
def test_the_smallest_oscillation(period, size, found) -> None:
    value, _ = period(*sample(swing(0.8, size), SECONDS))
    assert (value is not None) == found


@pytest.mark.parametrize("size, wobble", [(100, 10), (20, 4)])  # below 15 % of 100 mm; below 5 mm
def test_a_wobble_around_the_middle_is_not_a_passage(period, size, wobble) -> None:
    def position(ms):
        u = (ms / 1200 + 0.5) % 1 - 0.5  # 0: the mass goes up through the middle
        if abs(u) < 0.15:
            return 400 - wobble * math.sin(math.pi * u / 0.1)
        return 400 + size * math.sin(2 * math.pi * u)

    value, count = period(*sample(position, SECONDS))
    assert value == pytest.approx(1200, rel=0.01)
    assert count >= 6


def test_two_different_rhythms_give_no_period(period) -> None:
    """4 periods of 0.5 s, then 9 of 0.85 s: as if passages were missed in the second part."""

    def position(ms):
        turns = ms / 500 if ms < 2000 else 4 + (ms - 2000) / 850
        return 400 + 40 * math.sin(2 * math.pi * turns)

    assert period(*sample(position, SECONDS)) == (None, 0)


def test_any_values_never_stop_the_program(period) -> None:
    """The sanitizers of the build stop it on a memory error."""
    rng = random.Random(5)
    for _ in range(3000):
        n = rng.choice((rng.randrange(1, 60), 400))
        times, distances, t = [], [], 0
        for _ in range(n):
            times.append(t)
            distances.append(rng.choice((1, 200, 400, 1300)))
            t += rng.choice((1, 38, 38, 38, 38, 300))
        period(times, distances, n)
    times = list(range(0, 400 * 38, 38))  # as many passages as measures allow
    period(times, [300 if i // 2 % 2 else 500 for i in range(400)], 400)


def test_a_series_gives_the_period_and_the_file(play) -> None:
    result = play(spring)
    title, value, count, last = result.pages[-1]
    assert (title, last) == ("Ressort", START)
    assert value.endswith(" s") and len(value) == 7
    assert float(value.split()[0]) == pytest.approx(0.8, abs=0.004)
    assert count in ("11 périodes", "12 périodes")
    assert f"Période : {value}, {count}\n" in result.console
    assert result.name == "RESSORT.CSV"
    assert result.data.startswith("temps_ms;distance_mm\n0;")
    rows = result.numbers()
    assert 255 <= len(rows) <= 264
    assert {b[0] - a[0] for a, b in pairwise(rows)} == {PERIOD_MS}  # nothing delays a measure
    assert ["Ressort", "...", "Mesure", "A : arrêter"] in result.pages


def test_a_still_mass_is_told_and_the_points_are_kept(play) -> None:
    result = play(lambda ms: 400)
    assert result.pages[-1] == ["Ressort", "--", "Pas assez", "d'oscillations", START]
    assert "Pas assez d'oscillations\n" in result.console
    assert len(result.rows()) >= 255


def test_a_mass_lost_on_the_way(play) -> None:
    result = play(lambda ms: -1 if ms > 3000 else spring(ms))
    assert result.pages[-1][1:3] == ["--", "Masse perdue"]
    assert result.pages[-1][3].endswith(" perdues")
    result = play(lambda ms: -1 if 3000 < ms < 3500 else spring(ms))
    assert float(result.pages[-1][1].split()[0]) == pytest.approx(0.8, abs=0.008)


@pytest.mark.parametrize("lost, answer", [(4, "Pas assez"), (5, "Masse perdue")])  # 190, 228 ms
def test_the_longest_time_without_the_mass(play, lost, answer) -> None:
    result = play(lambda ms: -1 if 100 <= ms // PERIOD_MS < 100 + lost else 400)
    assert result.pages[-1][2] == answer


@pytest.mark.parametrize("every, told", [(9, True), (11, False)])  # 11 %, 9 %
def test_more_than_10_percent_of_lost_measures_are_told(play, every, told) -> None:
    result = play(lambda ms: -1 if ms // PERIOD_MS % every == 0 else spring(ms))
    assert any(text.endswith(" perdues") for text in result.pages[-1]) == told


def test_the_smallest_series(play) -> None:
    """The press of A that ends the series comes 38 ms later each time."""
    sizes = []
    for k in range(6, 14):
        result = play(lambda ms: 400, presses=[1000, 1000 + PERIOD_MS * k])
        sizes.append(len(result.rows()))
        assert result.pages[-1][2] == ("Pas assez" if sizes[-1] else "Série courte")
    assert min(size for size in sizes if size) == 10 and 0 in sizes


def test_nothing_is_cut_on_the_small_screen(play) -> None:
    # run() refuses the texts that would be cut.
    result = play(spring, width=NARROW)
    assert ["Relevé", "100 %", "Écriture..."] in result.pages
    assert result.pages[-1][0] == "Ressort"


def test_nothing_is_measured_before_a(play) -> None:
    result = play(spring, presses=[])
    assert result.measures == 0
    assert result.pages == [["Ressort", "--", START]]


def test_a_press_during_the_start_does_not_count(play) -> None:
    result = play(spring, presses=[0])
    assert result.measures == 0
    assert result.pages == [["Ressort", "--", START]]


def test_a_press_during_the_writing_does_not_start_another_series(play) -> None:
    rows = play(spring, presses=[1000, 12500]).numbers()
    assert [row[0] for row in rows].count(0) == 1


def test_a_stops_the_measure(play) -> None:
    result = play(spring, presses=[1000, 5000])
    assert 3500 < result.numbers()[-1][0] < 4000
    assert result.pages[-1][1] != "--"
    result = play(spring, presses=[1000, 1200])
    assert result.rows() == []
    assert result.pages[-1] == ["Ressort", "--", "Série courte", START]


def test_without_sensor_nothing_is_measured(play) -> None:
    result = play(spring, sensor=0, presses=[1000, 3000])
    assert result.measures == 0 and result.rows() == []
    assert result.pages[-1] == ["Ressort", "--", "Pas de capteur", START]


@pytest.mark.parametrize("silence_ms", [0, 2, 12, 50, 100])
def test_a_sensor_that_stops_answering_is_not_a_lost_mass(play, silence_ms) -> None:
    result = play(spring, silences=[2500, 20000], silence_ms=silence_ms, presses=[1000, 31000])
    pages = [page for page in result.pages if START in page][1:]
    assert pages[0] == ["Ressort", "--", "Pas de capteur", START]
    assert float(pages[-1][1].split()[0]) == pytest.approx(0.8, abs=0.004)


def test_a_sensor_mute_from_the_start_of_a_series_is_told_at_once(play) -> None:
    # The sensor answers again at 5 s: a series that went on would hold measures.
    result = play(spring, silences=[1050, 5000], limit=20000)
    assert result.pages[-1] == ["Ressort", "--", "Pas de capteur", START]
    assert result.rows() == []


def test_a_sensor_that_answers_but_measures_no_more_is_not_a_lost_mass(play) -> None:
    result = play(spring, stops=[2500, 99999])
    assert result.pages[-1] == ["Ressort", "--", "Pas de capteur", START]


def test_the_period_found_before_the_sensor_stopped_is_shown(play) -> None:
    page = play(spring, silences=[7000, 99999]).pages[-1]
    assert float(page[1].split()[0]) == pytest.approx(0.8, abs=0.008)
    assert page[2] == "Pas de capteur" and page[3].endswith(" périodes")


def test_the_problems_of_the_file_are_told(play) -> None:
    assert play(spring, presses=[3000], disk=0).pages[-1][3] == "sans fichier"
    result = play(spring, presses=[1000, 31000], writes_left=3, repair=31000)
    assert any("incomplet" in page for page in result.pages)
    assert result.pages[-1][3] == START


def test_a_full_file_is_told_and_the_program_goes_on(play) -> None:
    presses = [1000 + 30000 * k for k in range(8)]
    result = play(spring, presses=presses, limit=presses[-1] + 29000)
    pages = [page for page in result.pages if page[1].endswith(" s")]
    # The number of whole series that the head of the sketch gives.
    assert ["fichier plein" in page for page in pages] == [False] * 6 + [True] * 2
    assert 15400 < len(result.data) <= 16000
