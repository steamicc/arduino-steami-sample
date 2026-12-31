# SPDX-License-Identifier: GPL-3.0-or-later
"""examples/exao/temps-reaction, compiled with g++ on fake board layers and a fake clock.

Same cases as scripts/tests/test_temps_reaction.py of micropython-steami-sample.
"""

from __future__ import annotations

import shutil
import unittest
from itertools import pairwise

from reaction_soleil import Run, Sketch

HEADER = "essai;signal;distraction;temps_ms"
FIVE = ["plan=react:250"] * 5
START = "press=50:A"


@unittest.skipUnless(shutil.which("g++"), "g++ is not installed")
class TempsReactionTest(unittest.TestCase):
    @classmethod
    def setUpClass(cls) -> None:
        cls.sketch = Sketch("temps-reaction")
        cls.addClassCleanup(cls.sketch.close)

    def go(self, *options: str, file: str | None = None) -> Run:
        return self.sketch.run("button=1", *options, file=file)

    def said(self, run: Run, text: str) -> bool:
        return any(text in page.split("|") for page in run.texts("page"))

    def test_a_series_of_five_records_five_trials_and_shows_the_mean(self) -> None:
        run = self.go(START, *FIVE)
        self.assertEqual(run.texts("name"), ["REACTION.CSV"])
        self.assertEqual(run.file.split("\n")[0], HEADER)
        rows = run.rows()
        self.assertEqual([row[0] for row in rows], ["1", "2", "3", "4", "5"])
        for row in rows:
            self.assertEqual(row[1:3], ["son", "non"])
            self.assertTrue(245 <= int(row[3]) <= 260, row)
        mean = sum(int(row[3]) for row in rows) // 5
        self.assertIn(f"Son|{mean} ms|moyenne|distrait : non", run.texts("page"))
        self.assertEqual(run.texts("tone"), ["880 200"] * 5)
        self.assertEqual(set(run.texts("random")), {"2000 5001"})  # the upper bound is excluded

    def test_the_signal_comes_after_the_time_drawn(self) -> None:
        waits = [2000, 3500, 5000, 2750, 4999]
        run = self.go(START, *[f"wait={ms}" for ms in waits], *FIVE)
        seen = [on - drawn for (on, _), (drawn, _) in zip(run.at("tone"), run.at("random"), strict=True)]
        self.assertEqual(len(seen), 5)
        for wait, delay in zip(waits, seen, strict=True):
            self.assertTrue(wait <= delay <= wait + 3, seen)

    def test_random_is_seeded_before_each_series_from_the_time_of_the_press(self) -> None:
        run = self.go(START, "press=30000:A", *FIVE, *FIVE)
        draws = [kind for kind, _, _ in run.events if kind in ("seed", "random")]
        self.assertEqual(draws, (["seed"] + ["random"] * 5) * 2)
        self.assertEqual(len(set(run.texts("seed"))), 2)

    def test_the_mean_is_rounded_down(self) -> None:
        times = [201, 202, 233, 254, 299]
        run = self.go(START, *[f"plan=react:{ms}" for ms in times])
        written = [int(row[3]) for row in run.rows()]
        self.assertNotEqual(sum(written) % 5, 0)
        self.assertTrue(self.said(run, f"{sum(written) // 5} ms"))

    def test_a_press_before_the_signal_is_too_early_and_the_trial_is_redone(self) -> None:
        run = self.go(START, "plan=early:500", *FIVE)
        self.assertTrue(self.said(run, "Trop tôt"))
        self.assertIn("Trop tôt", run.texts("serial"))
        self.assertEqual(len(run.rows()), 5)
        self.assertEqual(len(run.at("tone")), 5)  # the early trial gave no signal

    def test_a_reaction_under_100_ms_is_too_early_and_not_recorded(self) -> None:
        run = self.go(START, "plan=react:60", *FIVE)
        self.assertTrue(self.said(run, "Trop tôt"))
        self.assertEqual(len(run.rows()), 5)
        self.assertTrue(all(int(row[3]) >= 100 for row in run.rows()))

    def test_a_reaction_of_100_ms_counts(self) -> None:
        run = self.go(START, "plan=react:98", "plan=react:99", "plan=react:100", *FIVE)
        times = [int(row[3]) for row in run.rows()]
        self.assertEqual(min(times), 100)

    def test_no_press_in_three_seconds_is_no_answer_and_redone(self) -> None:
        run = self.go(START, "plan=none:0", *FIVE)
        self.assertTrue(self.said(run, "Pas de réponse"))
        self.assertEqual(len(run.rows()), 5)

    def test_an_answer_counts_until_three_seconds(self) -> None:
        run = self.go(START, "plan=react:2900", "plan=react:3100", *FIVE)
        self.assertTrue(2900 <= int(run.rows()[0][3]) <= 2903)
        self.assertEqual(len(run.rows()), 5)
        self.assertTrue(all(int(row[3]) < 260 for row in run.rows()[1:]))
        late = [at for at, text in run.at("page") if "Pas de réponse" in text]
        self.assertEqual(len(late), 1)
        self.assertTrue(3000 <= late[0] - run.at("tone")[1][0] <= 3003)

    def test_a_result_and_a_refusal_stay_2_s_and_the_mean_4_s(self) -> None:
        run = self.go(START, "plan=early:500", "plan=none:0", *FIVE)
        pages = run.at("page")
        shown: dict[str, list[int]] = {}
        for (start, text), (end, _) in pairwise(pages):
            shown.setdefault(text.split("|")[2], []).append(end - start)
        for detail in ("Trop tôt", "Pas de réponse", *[f"{k}/5" for k in range(1, 6)]):
            self.assertEqual(len(shown[detail]), 1, detail)
            self.assertTrue(2000 <= shown[detail][0] <= 2010, (detail, shown[detail]))
        self.assertEqual(len(shown["moyenne"]), 1)
        self.assertTrue(4000 <= shown["moyenne"][0] <= 4010, shown["moyenne"])

    def test_a_press_while_the_mean_is_shown_is_forgotten(self) -> None:
        mean = next(at for at, text in self.go(START, *FIVE).at("page") if "moyenne" in text)
        for button in ("A", "UP", "DOWN", "LEFT", "RIGHT"):
            with self.subTest(button=button):
                run = self.go(START, f"press={mean + 1000}:{button}", *FIVE)
                after = [text for at, text in run.at("page") if at > mean]
                self.assertEqual(after, ["Son|--|A : démarrer|distrait : non"])

    def test_a_held_for_10_s_starts_one_series_and_answers_nothing(self) -> None:
        run = self.go("press=50:A:10000", "limit=12000")
        self.assertEqual(run.rows(), [])
        self.assertFalse(self.said(run, "Trop tôt"))
        self.assertTrue(self.said(run, "Pas de réponse"))

    def test_the_press_that_starts_the_series_is_not_an_answer(self) -> None:
        run = self.go(START, "press=51:A", *FIVE)
        self.assertEqual(len(run.rows()), 5)
        self.assertFalse(self.said(run, "Trop tôt"))

    def test_a_press_while_a_result_is_shown_is_not_an_answer(self) -> None:
        run = self.go(START, "press=3000:A", *FIVE)
        self.assertTrue(run.page_at(3000).endswith("|1/5|distrait : non"))
        self.assertFalse(self.said(run, "Trop tôt"))

    def test_the_settings_are_frozen_during_the_series(self) -> None:
        run = self.go(START, "press=3000:RIGHT", "press=3100:UP", *FIVE)
        self.assertTrue(all(row[1:3] == ["son", "non"] for row in run.rows()))

    def test_right_and_up_change_the_signal_and_the_distraction_at_rest(self) -> None:
        run = self.go("press=10:RIGHT", "press=20:UP", "press=200:A", *FIVE)
        self.assertEqual(len(run.rows()), 5)
        self.assertTrue(all(row[1:3] == ["lumiere", "oui"] for row in run.rows()))
        self.assertEqual(run.texts("tone"), [])

    def test_left_and_down_change_them_too_and_back(self) -> None:
        both = ["press=10:LEFT", "press=20:DOWN", "press=100:RIGHT", "press=200:UP"]
        run = self.go(*both, "press=400:A", *FIVE)
        self.assertIn("Lumière|--|A : démarrer|distrait : oui", run.texts("page"))
        self.assertTrue(all(row[1:3] == ["son", "non"] for row in run.rows()))

    def test_the_led_is_off_after_200_ms_without_delaying_the_read(self) -> None:
        run = self.go("press=10:LEFT", "press=200:A", *["plan=react:350"] * 5)
        led = run.at("led")
        self.assertEqual([text for _, text in led], ["green", "off"] * 5)
        for (on, _), (off, _) in zip(led[::2], led[1::2], strict=True):
            self.assertTrue(200 <= off - on < 230)
        self.assertTrue(all(345 <= int(row[3]) <= 360 for row in run.rows()))

    def test_the_led_is_off_after_a_quick_answer_or_a_refusal(self) -> None:
        run = self.go("press=10:LEFT", "press=200:A", "plan=react:50", *["plan=react:150"] * 5)
        self.assertEqual(run.texts("led"), ["green", "off"] * 6)
        for (on, _), (off, _) in zip(run.at("led")[::2], run.at("led")[1::2], strict=True):
            self.assertLess(off - on, 200)

    def test_the_signal_is_in_the_title_and_the_distraction_on_the_last_line(self) -> None:
        run = self.go("press=10:LEFT", "press=20:UP", "press=200:A", *FIVE)
        first = run.rows()[0][3]
        self.assertIn("Lumière|--|A : démarrer|distrait : oui", run.texts("page"))
        self.assertIn(f"Lumière|{first} ms|1/5|distrait : oui", run.texts("page"))

    def test_nothing_is_cut_on_the_small_screen(self) -> None:
        # Run() refuses the texts that would be cut.
        presses = ["press=100:A", "press=200:UP", "press=300:A"]
        run = self.go("width=128", *presses, *FIVE, file="autre;fichier\n")
        self.assertEqual(run.texts("page")[0], "Autre fichier|?|B : effacer|A : continuer")
        self.assertIn("Son|--|A : démarrer|distrait non", run.texts("page"))
        self.assertIn("Son|--|A : démarrer|distrait oui", run.texts("page"))

    def test_without_disk_the_counter_stays_with_a_short_note(self) -> None:
        run = self.go("press=2500:A", "disk=0", *FIVE)
        self.assertEqual(run.file, "")
        for k in range(1, 6):
            self.assertTrue(self.said(run, f"{k}/5 sans fich."))
        self.assertIn("5;son;non;", "".join(run.texts("serial")))

    def test_a_failing_write_keeps_the_counter_with_the_note(self) -> None:
        run = self.go("press=50:A", "refuse=5000:7000", *FIVE)
        self.assertTrue(self.said(run, "1/5"))
        self.assertTrue(self.said(run, "2/5 sans fich."))
        self.assertTrue(self.said(run, "5/5 sans fich."))  # until the restart
        self.assertEqual(len(run.rows()), 1)

    def test_the_file_of_another_program_left_intact_keeps_the_counter(self) -> None:
        run = self.go("press=100:A", "press=300:A", *FIVE, file="autre;fichier\n")
        self.assertEqual(run.file, "autre;fichier\n")
        self.assertTrue(self.said(run, "2/5 sans fich."))

    def test_a_full_file_keeps_the_counter_with_the_short_note(self) -> None:
        full = HEADER + "\n" + ("x" * 49 + "\n") * 319
        run = self.go("press=100:A", "press=300:A", *FIVE, file=full)
        self.assertEqual(run.file, full)
        self.assertTrue(self.said(run, "Fichier plein"))
        self.assertTrue(self.said(run, "3/5 sans fich."))

    def test_a_restart_adds_its_trials_after_an_empty_line(self) -> None:
        before = HEADER + "\n1;son;non;312\n"
        run = self.go(START, *FIVE, file=before)
        self.assertTrue(run.file.startswith(before + "\n1;son;non;2"))
        self.assertEqual(len(run.rows()), 6)

    def test_b_held_at_start_erases_the_file(self) -> None:
        for before in (HEADER + "\n1;son;non;312\n", "autre;fichier\n"):
            with self.subTest(before=before):
                run = self.go("press=0:B:3000", "limit=20000", file=before)
                self.assertEqual(run.file, HEADER + "\n")
                pages = ["Relevé|...|Effacement", "Son|--|A : démarrer|distrait : non"]
                self.assertEqual(run.texts("page"), pages)


if __name__ == "__main__":
    unittest.main()
