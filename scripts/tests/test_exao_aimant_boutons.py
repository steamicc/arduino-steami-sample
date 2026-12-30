# SPDX-License-Identifier: GPL-3.0-or-later
"""The buttons at the start of the sketches of examples/exao/ that use the Magnet Sensor: A or B
held, and the page « Autre fichier ». The same recorder (releve.cpp) serves the three.
"""

from __future__ import annotations

import pytest
from ecran import NARROW
from exao_aimant import HAS_COMPILER, World, program

pytestmark = pytest.mark.skipif(not HAS_COMPILER, reason="g++ is not installed")

OTHER = ["temps_s;temperature", "5;21.3"]
ASK = ["Autre fichier", "?", "B : effacer", "A : sans fichier"]
HEADERS = {
    "pendule": "essai;passages;periode_s",
    "eolienne-tours": "temps_s;tours_min",
    "eolienne-levage": "temps_ms;hauteur_mm;tours",
}
NAMES = {"pendule": "PENDULE", "eolienne-tours": "TOURS", "eolienne-levage": "LEVAGE"}
UNITS = {"pendule": " s", "eolienne-tours": " tours/min", "eolienne-levage": " mW"}

every_sketch = pytest.mark.parametrize("sketch", list(HEADERS))


def start(sketch: str, lines: list[str], limit_ms: int = 25000, **buttons) -> World:
    """A run with a magnet every 700 ms and a mass that rises from 8 s to 18 s."""

    def distance(now):
        return 800 - round(500 * min(1, max(0, (now - 8000) / 10000)))

    world = World(range(3300, 60000, 700), presses=(), limit_ms=limit_ms, distance=distance)
    world.lines = list(lines)
    for name, value in buttons.items():
        setattr(world, name, value)
    return world.run(program(sketch, NAMES[sketch]))


def results(world: World, sketch: str) -> list[list[str]]:
    return [page for page in world.shown() if page[1].endswith(UNITS[sketch])]


@every_sketch
def test_nothing_is_cut_on_the_small_screen(sketch) -> None:
    # World.run() refuses the texts that would be cut.
    world = start(sketch, OTHER, presses_b=[1000], presses=[3000], width=NARROW)
    assert world.shown()[0] == ["Autre fichier", "?", "B : effacer", "A : continuer"]
    assert results(world, sketch)
    if sketch == "eolienne-levage":  # the only one that writes a whole series at once
        assert ["Relevé", "100 %", "Écriture..."] in world.shown()


@every_sketch
def test_b_held_at_the_start_erases_the_file(sketch) -> None:
    old = [HEADERS[sketch], "1;2;3"]
    world = start(sketch, old, limit_ms=2500, held_b=[(-1000, 1500)])
    assert "Effacement" in world.texts()
    assert world.lines == [HEADERS[sketch]]
    assert start(sketch, old, limit_ms=2500).lines == old


@every_sketch
def test_a_held_at_the_start_does_not_start_a_run(sketch) -> None:
    world = start(sketch, [], held_a=[(-1000, 1500)])
    assert world.last()[-1] == "A : démarrer"
    assert len(world.pages) == 1
    # Held later, it is one press.
    world = start(sketch, [], held_a=[(-1000, 1500), (3000, 4500)])
    assert results(world, sketch)
    assert world.rows()


@every_sketch
def test_a_press_before_the_first_page_does_not_start_a_run(sketch) -> None:
    world = start(sketch, [], presses=[-300])  # during the search of the Jacdac bus
    assert len(world.pages) == 1


@every_sketch
def test_another_file_is_erased_by_b_then_a_run_is_recorded(sketch) -> None:
    world = start(sketch, OTHER, presses_b=[1000], presses=[3000])
    assert world.shown()[0] == ASK
    assert "Effacement" in world.texts()
    assert world.lines[0] == HEADERS[sketch]
    assert world.rows()
    assert not set(OTHER) & set(world.lines)
    assert results(world, sketch)


@every_sketch
def test_another_file_is_kept_by_a_and_the_measures_go_on(sketch) -> None:
    world = start(sketch, OTHER, limit_ms=2500, presses=[1000])
    assert world.shown()[0] == ASK
    assert world.last()[-1] == "A : démarrer"  # this press is only the answer
    assert len(world.pages) == 2
    world = start(sketch, OTHER, presses=[1000, 3000])
    assert world.lines == OTHER
    assert results(world, sketch)
    assert all("sans fichier" in page for page in results(world, sketch))
