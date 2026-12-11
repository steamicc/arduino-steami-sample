# SPDX-License-Identifier: GPL-3.0-or-later
"""The mini-interpreter of the kit cyber servers is copied in each sketch folder.

An Arduino sketch folder is self-contained, so ch10-serveur and ch12-serveur each hold their own
calculatrice.h. The two copies must stay identical: ch12 differs from ch10 by its filter only.
"""

from __future__ import annotations

import unittest
from pathlib import Path

KIT = Path(__file__).resolve().parents[2] / "examples" / "kit-cyber"


class CalculatriceCopiesTest(unittest.TestCase):
    def test_the_two_copies_are_identical(self) -> None:
        ch10 = (KIT / "ch10-serveur" / "calculatrice.h").read_text(encoding="utf-8")
        ch12 = (KIT / "ch12-serveur" / "calculatrice.h").read_text(encoding="utf-8")
        self.assertEqual(ch10, ch12)


if __name__ == "__main__":
    unittest.main()
