# SPDX-License-Identifier: GPL-3.0-or-later
"""examples/exao/ensoleillement, compiled with g++ on fake board layers and a fake clock.

Same cases as scripts/tests/test_ensoleillement.py of micropython-steami-sample. millis() wraps 5 s
after the start of every run.
"""

from __future__ import annotations

import re
import shutil
import unittest
from itertools import pairwise

from reaction_soleil import EXAMPLES, Run, Sketch

HEADER = "temps_s;lumiere_pct"
MAX_BYTES = 16000


def times(run: Run) -> list[int]:
    return [int(row[0]) for row in run.rows()]


def nearly_full() -> str:
    text = HEADER + "\n"
    while len(text) <= 15880:
        text += "43200;50.0\n"
    return text


class CapacityTest(unittest.TestCase):
    def test_the_longest_lines_of_40_hours_fit_in_one_file(self) -> None:
        source = (EXAMPLES / "ensoleillement" / "ensoleillement.ino").read_text(encoding="utf-8")
        period = int(re.search(r"PERIODE_S = (\d+)", source).group(1))
        lines = (MAX_BYTES - len(HEADER + "\n")) // len("100000;100.0\n")
        self.assertEqual(lines, 1229)
        self.assertTrue(40 * 3600 <= lines * period < 41 * 3600)


@unittest.skipUnless(shutil.which("g++"), "g++ is not installed")
class EnsoleillementTest(unittest.TestCase):
    @classmethod
    def setUpClass(cls) -> None:
        cls.sketch = Sketch("ensoleillement")
        cls.addClassCleanup(cls.sketch.close)

    def go(self, *options: str, file: str | None = None) -> Run:
        return self.sketch.run(*options, file=file)

    def test_nothing_is_recorded_before_a(self) -> None:
        run = self.go()
        self.assertEqual(run.texts("name"), ["SOLEIL.CSV"])
        self.assertEqual(run.file, HEADER + "\n")
        self.assertEqual(run.texts("page"), ["Soleil|50.0 %|A : démarrer"])

    def test_the_jacdac_bus_is_searched_before_the_first_page(self) -> None:
        kinds = [kind for kind, _, _ in self.go().events]
        self.assertLess(kinds.index("read"), kinds.index("page"))

    def test_a_press_during_the_search_does_not_start(self) -> None:
        run = self.go("press=300:A", "sensor=600", "limit=20000")
        self.assertEqual(run.file, HEADER + "\n")

    def test_the_first_measure_is_immediate_then_one_every_two_minutes(self) -> None:
        run = self.go("press=5000:A", "light=12.34", "limit=400000")
        self.assertEqual(times(run), [0, 120, 240, 360])
        self.assertEqual(run.rows()[0], ["0", "12.3"])
        self.assertEqual(run.page_at(30000), "Soleil|12.3 %|1 mesure|A : pause")

    def test_the_deadlines_do_not_drift_with_slow_writes(self) -> None:
        run = self.go("press=1000:A", "write=700", f"limit={3 * 3600000}")
        self.assertEqual(times(run), [120 * k for k in range(90)])

    def test_a_pause_stops_the_file_and_keeps_the_real_time(self) -> None:
        run = self.go("press=1000:A", "press=141000:A", "press=400000:A", "limit=650000")
        self.assertEqual(times(run), [0, 120, 480, 600])
        self.assertEqual(run.page_at(200000), "Soleil|50.0 %|en pause|A : reprendre")
        self.assertEqual(run.page_at(410000), "Soleil|50.0 %|2 mesures|A : pause")

    def test_the_sensor_unplugged_shows_dashes_writes_no_line_and_comes_back(self) -> None:
        run = self.go("press=1000:A", "dark=100000:300000", "limit=400000")
        self.assertEqual(times(run), [0, 360])
        self.assertNotIn("nan", run.file + "".join(run.texts("serial")))
        self.assertEqual(run.page_at(200000), "Soleil|--|1 mesure|A : pause")
        self.assertEqual(run.page_at(305000), "Soleil|50.0 %|1 mesure|A : pause")

    def test_a_read_missed_at_the_deadline_is_tried_again_and_keeps_its_real_time(self) -> None:
        run = self.go("press=1000:A", "dark=120500:123500", "limit=400000")
        first, late, *others = times(run)
        self.assertEqual((first, others), (0, [240, 360]))
        self.assertTrue(122 <= late <= 124)
        tries = [at for at, _ in run.at("read") if 121000 <= at < 124000]
        self.assertLessEqual(len(tries), 4)  # one per second

    def test_after_a_few_seconds_the_missed_measure_is_given_up(self) -> None:
        run = self.go("press=1000:A", "dark=120500:130000", "limit=400000")
        self.assertEqual(times(run), [0, 240, 360])

    def test_the_missed_measure_is_tried_again_for_five_seconds(self) -> None:
        # The measure is due at 121 s; the module answers again 4.5 s, then 6.5 s after.
        run = self.go("press=1000:A", "dark=120500:125500", "limit=400000")
        first, late, *others = times(run)
        self.assertEqual((first, others), (0, [240, 360]))
        self.assertTrue(124 <= late <= 126)
        run = self.go("press=1000:A", "dark=120500:127500", "limit=400000")
        self.assertEqual(times(run), [0, 240, 360])

    def test_the_module_is_read_once_per_second(self) -> None:
        # millis() comes back to 0 at 5 s.
        reads = [at for at, _ in self.go("limit=20000").at("read")]
        self.assertGreaterEqual(len(reads), 19)
        for before, after in pairwise(reads):
            self.assertTrue(1000 <= after - before <= 1020, reads)

    def test_a_held_for_10_s_starts_without_a_pause(self) -> None:
        run = self.go("press=1000:A:10000", "limit=130000")
        self.assertEqual(times(run), [0, 120])
        self.assertNotIn("en pause", "".join(run.texts("page")))

    def test_nothing_is_cut_on_the_small_screen(self) -> None:
        # Run() refuses the texts that would be cut.
        presses = ["press=1000:A", "press=3000:A", "press=200000:A"]
        run = self.go("width=128", *presses, "limit=400000", file="autre;fichier\n")
        self.assertEqual(run.texts("page")[0], "Autre fichier|?|B : effacer|A : continuer")
        self.assertTrue(run.page_at(300000).endswith("|A : reprendre"))

    def test_b_held_at_start_erases_the_file(self) -> None:
        for before in (HEADER + "\n0;50.0\n", "autre;fichier\n"):
            with self.subTest(before=before):
                run = self.go("press=0:B:3000", "limit=20000", file=before)
                self.assertEqual(run.file, HEADER + "\n")
                pages = ["Relevé|...|Effacement", "Soleil|50.0 %|A : démarrer"]
                self.assertEqual(run.texts("page"), pages)

    def test_the_first_measure_is_tried_again_too(self) -> None:
        first, second = times(self.go("press=1000:A", "dark=0:3000"))
        self.assertTrue(1 <= first <= 3)
        self.assertEqual(second, 120)

    def test_a_pause_drops_the_missed_measure(self) -> None:
        presses = ["press=1000:A", "press=122000:A", "press=123000:A"]
        run = self.go(*presses, "dark=120500:123500", "sensor=7", "limit=300000")
        self.assertEqual(times(run), [0, 240])
        self.assertTrue(any(241000 <= at <= 241040 for at, _ in run.at("read")))

    def test_without_disk_the_screen_says_it_and_the_measures_go_on(self) -> None:
        run = self.go("press=5000:A", "disk=0", "limit=130000")
        self.assertEqual(run.page_at(4000), "Soleil|50.0 %|sans fichier|A : démarrer")
        self.assertEqual(run.texts("page")[-1], "Soleil|50.0 %|sans fichier|A : pause")
        self.assertIn("120;50.0", run.texts("serial"))

    def test_a_refused_write_is_said_and_tried_again_at_the_next_measure(self) -> None:
        run = self.go("press=1000:A", "refuse=115000:130000", "limit=400000")
        self.assertEqual(run.file, HEADER + "\n0;50.0\n\n240;50.0\n360;50.0\n")
        self.assertEqual(run.page_at(200000), "Soleil|50.0 %|sans fichier|A : pause")
        self.assertEqual(run.page_at(390000), "Soleil|50.0 %|3 mesures|A : pause")

    def test_a_full_file_is_told_apart_and_never_tried_again(self) -> None:
        before = nearly_full()
        run = self.go("press=1000:A", "press=2400000:A", "limit=2500000", file=before)
        self.assertTrue(run.file.startswith(before + "\n0;50.0\n"))
        self.assertTrue(MAX_BYTES - 12 < len(run.file) <= MAX_BYTES)
        self.assertIn("2280;50.0", run.texts("serial"))
        self.assertEqual(run.page_at(2300000), "Soleil|50.0 %|fichier plein|A : pause")
        self.assertEqual(run.texts("page")[-1], "Soleil|50.0 %|fichier plein|A : reprendre")

    def test_a_file_already_full_at_start_is_told_before_a(self) -> None:
        full = nearly_full() + "43200;50.0\n" * 2
        run = self.go("press=100:A", "limit=5000", file=full)
        self.assertEqual(run.texts("page")[-1], "Soleil|50.0 %|fichier plein|A : démarrer")

    def test_the_file_of_another_program_is_never_written_after_the_choice(self) -> None:
        run = self.go("press=100:A", "press=5000:A", "limit=130000", file="autre;fichier\n")
        self.assertEqual(run.file, "autre;fichier\n")
        self.assertIn("120;50.0", run.texts("serial"))

    def test_the_press_that_answers_the_recorder_does_not_start(self) -> None:
        run = self.go("press=100:A", "limit=70000", file="autre;fichier\n")
        self.assertTrue(run.texts("page")[-1].endswith("A : démarrer"))

    def test_the_page_is_drawn_only_when_it_changes(self) -> None:
        pages = self.go("press=1000:A", "limit=100000").texts("page")
        self.assertTrue(all(a != b for a, b in pairwise(pages)))

    def test_the_time_goes_on_after_49_days(self) -> None:
        # The milliseconds of a 32-bit counter come back to 0 after 49.7 days.
        run = self.go("press=70000:A", "sensor=60000", "limit=4400000000", "disk=0")
        last = [text for text in run.texts("serial") if text.endswith(";50.0")][-1]
        self.assertGreater(int(last.split(";")[0]), 4_300_000)


if __name__ == "__main__":
    unittest.main()
