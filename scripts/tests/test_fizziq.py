# SPDX-License-Identifier: GPL-3.0-or-later
"""Tests for examples/communication/fizziq, the whole sketch in a simulated world.

The cases are those of scripts/tests/test_fizziq.py of micropython-steami-sample.
"""

from __future__ import annotations

import atexit
import functools
import shutil
import struct
import subprocess
import tempfile
from pathlib import Path

import pytest

HERE = Path(__file__).resolve().parent
NATIVE = HERE / "natifs" / "fizziq"
SOURCE = HERE.parents[1] / "examples" / "communication" / "fizziq"
FLAGS = ["-std=gnu++17", "-Wall", "-Wextra", "-Werror", "-g"]
SANITIZERS = ["-fsanitize=address,undefined", "-fno-sanitize-recover=all"]
SONAR, LIGHT, MAGNET = "141A6B8A", "17DC9A1C", "12FE180F"
ENV = "1421BAC7 16C810B8 temperature=19 humidity=60"

pytestmark = pytest.mark.skipif(shutil.which("g++") is None, reason="g++ is not installed")


@functools.cache
def program() -> Path:
    folder = Path(tempfile.mkdtemp(prefix="fizziq-"))
    atexit.register(shutil.rmtree, folder, ignore_errors=True)
    command = ["g++", *FLAGS, *SANITIZERS, f"-I{NATIVE}", f"-I{SOURCE}"]
    command += [f'-DSKETCH="{SOURCE / "fizziq.ino"}"', str(NATIVE / "programme.cpp")]
    command += [str(SOURCE / "capteurs.cpp"), str(SOURCE / "envoi.cpp")]
    command += ["-o", str(folder / "programme")]
    build = subprocess.run(command, capture_output=True, text=True, check=False)
    assert build.returncode == 0, build.stderr
    return folder / "programme"


def play(*orders: str) -> list[str]:
    # The objects of the modules live until the board stops: no leak to look for.
    result = subprocess.run(
        [program()],
        input="\n".join(orders),
        capture_output=True,
        text=True,
        timeout=60,
        check=False,
        env={"ASAN_OPTIONS": "detect_leaks=0"},
    )
    assert result.returncode == 0, result.stdout[-2000:] + result.stderr
    return result.stdout.splitlines()


def measures(lines: list[str]) -> dict[str, list[float]]:
    """The values of each "channel:code" of the serial lines, in order."""
    values: dict[str, list[float]] = {}
    for line in lines:
        if line.startswith("FZ"):
            channel, code, value, _ = line[2:].split(":")
            values.setdefault(f"{channel}:{code}", []).append(float(value))
    return values


def page(lines: list[str]) -> str:
    return [line for line in lines if line.startswith("page ")][-1][5:]


def blocks(lines: list[str]) -> tuple[list[int], list[tuple]]:
    """The length of each notification, and the whole blocks that FizziQ reads in them."""
    sizes, read = [], []
    for line in lines:
        if line.startswith("ble "):
            data = bytes.fromhex(line[4:])
            assert data[0] == ord("&")
            sizes.append(len(data))
            whole = (len(data) - 1) // 10
            read += [struct.unpack_from("<BBfI", data, 1 + 10 * i) for i in range(whole)]
    return sizes, read


def test_the_board_alone():
    lines = play("run 995")
    found = measures(lines)
    assert found == {
        "0:Dis": [250] * 5,
        "0:Acc": [9.8] * 5,
        "0:Tem": [21.0],
        "0:Hum": [45.0],
        "0:Pre": [1013.0],
    }
    assert page(lines).startswith("FIZZIQ|>Distance|Accélération|Température|Humidité|carte")


def test_only_the_measurements_have_a_colon():
    lines = play("nohumidity", "plug 1 " + LIGHT + " lightLevel=20", "run 2000", "unplug 1", "run 2000")
    others = [line for line in lines if not line.startswith(("FZ", "page ", "watchdog "))]
    assert len(others) == 2  # the banner of the board and the missing sensor
    assert not any(":" in line for line in others)
    assert page(lines).startswith("CAPTEUR ?")
    assert "0:Hum" not in measures(lines)


def test_the_distance_without_an_echo_is_not_sent():
    assert "0:Dis" not in measures(play("distance -1", "run 1000"))


def test_two_modules_of_a_kind_keep_the_order_of_their_ids():
    lines = play(f"plug 9 {LIGHT} lightLevel=80", f"plug 3 {LIGHT} lightLevel=20", "run 1000")
    found = measures(lines)
    assert set(found["0:an"]) == {20} and set(found["1:an"]) == {80}
    assert "Analogique|Analogique (1)" in page(lines)


def test_the_screen_tells_the_analog_modules_apart():
    plugs = [f"plug 1 {LIGHT} lightLevel=80", f"plug 2 {MAGNET} strength=5"]
    assert "|lumière " in page(play(*plugs, "run 1000"))
    lines = play(*plugs, "run 1000", "press DOWN", "run 100", "press A", "run 1000")
    assert "|>Analogique (1)|" in page(lines) and "|aimant " in page(lines)
    assert "blink 2" in lines and "blink 1" not in lines


def test_a_module_replaces_the_sensor_of_the_board():
    found = measures(play(f"plug 1 {ENV}", "run 1000"))
    assert found["0:Tem"] == [19] and found["0:Hum"] == [60]
    assert "1:Tem" not in found and "0:Dis" in found


def test_a_module_keeps_its_name_when_unplugged():
    orders = [f"plug 3 {LIGHT} lightLevel=20", "run 1000", "unplug 3"]
    orders += [f"plug 1 {LIGHT} lightLevel=50", "run 2000"]
    lines = play(*orders)
    assert set(measures(lines)["1:an"]) == {50}
    assert page(lines).endswith("|débranché")
    lines = play(*orders, f"plug 3 {LIGHT} lightLevel=30", "run 1000")
    assert measures(lines)["0:an"][-1] == 30


def test_the_seventh_module_of_a_kind_is_left_out():
    lines = play(*(f"plug {n} {LIGHT} lightLevel={n}" for n in range(1, 8)), "run 1000")
    found = measures(lines)
    assert [set(found[f"{n}:an"]) for n in range(6)] == [{n + 1} for n in range(6)]
    assert 7 not in {value for values in found.values() for value in values}


def test_the_sonar():
    orders = [f"plug 1 {SONAR} distance=50", "run 195"]
    for cm in ("90", "52", "1650", "nan"):
        orders += [f"set 1 distance={cm}", "run 200"]
    assert measures(play(*orders))["0:Dis"] == [500, 900, 520]


@pytest.mark.parametrize("mtu,largest", [(23, 20), (24, 21), (34, 31), (185, 181), (242, 231)])
def test_every_measurement_arrives_once_whatever_the_connection(mtu, largest):
    plugs = [f"plug {n} {ENV}" for n in range(1, 7)]
    plugs += [f"plug {n} {SONAR} distance={n}" for n in range(7, 13)]
    lines = play(*plugs, f"mtu {mtu}", "connect", "run 2000")
    sizes, read = blocks(lines)
    codes = {1: "Tem", 2: "Pre", 4: "Hum", 5: "Dis", 18: "Acc"}
    sent = [line.split(":") for line in lines if line.startswith("FZ")]
    got = [[f"FZ{c}", codes[q], str(t)] for c, q, _, t in read]
    assert got == [[c, code, t] for c, code, _, t in sent]
    assert max(sizes) <= largest
    # Only the first group is cut: the sketch then knows what the connection takes.
    assert sum(size % 10 != 1 for size in sizes) <= 1


def test_the_watchdog_is_fed():
    # STM32duinoBLE may wait for ever after several lost connections: only a restart ends it.
    limit, longest = map(int, play("connect", "run 5000")[-2].split()[1:])
    assert limit == 8000 and longest < 1000


def test_without_radio_the_serial_port_still_works():
    lines = play("noradio", "run 1000")
    assert "Bluetooth indisponible, vérifier la pile radio" in lines
    assert len(measures(lines)["0:Dis"]) == 5


def test_the_choice_stays_in_the_list():
    assert "|>Distance|" in page(play("run 100", "press UP", "run 100"))
    lines = play("run 100", *["press DOWN"] * 9, "run 100")
    assert "|>Pression atm|" in page(lines)


@pytest.mark.parametrize(
    "device,expected",
    [
        ("0000000000000000", "PW15"),
        ("0123456789abcdef", "ET54"),
        ("fedcba9876543210", "RI54"),
        ("ffffffffffffffff", "TX31"),
        ("e0a1b2c3d4e5f607", "TJ66"),
    ],
)
def test_the_short_id_is_the_one_of_jacdac_ts(device, expected):
    assert play(f"id {device}") == [expected]
