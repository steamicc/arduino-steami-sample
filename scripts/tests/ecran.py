# SPDX-License-Identifier: GPL-3.0-or-later
"""What the round screen can show of a page, for the tests of the sketches of examples/exao/.

Checked by drawing every page of these tests with the real SteamiScreen (STeaMi 0.110.0). On 128 px
(V1a, V1b), a title or a last line is cut after 13 characters; the lines between them hold 14. On
240 px (V1c), 14 characters are whole everywhere, and 16 on a last line.

Every page is checked for 128 px, even when the sketch runs on 240 px: a text that is too long is
refused in any test. The only exceptions are the texts below, which the sketch replaces by shorter
ones on 128 px. A test with a width of 128 must then show the replacement.
"""

from __future__ import annotations

import re

NARROW = 128  # px, the screen of the V1a and V1b
WIDE = 240

# Texts kept for 240 px only: those of releve.cpp and suivi.cpp, then those of each sketch.
MODULES = ("A : sans fichier", "Enregistrement", "Écriture refusée")
WIDE_ONLY = {
    "assechement-sol": ("Capteur absent", r"Reprise : \d\d s"),
    "inverse-carre": ("A point B fond",),
    "position-temps": ("Position-temps",),
    "station-meteo": ("Capteur absent", r"Reprise : \d\d s"),
    "temps-reaction": ("distrait : (oui|non)",),
}


def check_page(sketch: str, title: str, details: list[str], width: int = WIDE) -> None:
    """Refuse a page with a text that the screen would cut. `details`: the lines at the bottom."""
    wide_only = MODULES + WIDE_ONLY.get(sketch, ())
    for text, limit in [(title, 13), *((line, 14) for line in details[:-1]), (details[-1], 13)]:
        if width > NARROW and any(re.fullmatch(pattern, text) for pattern in wide_only):
            continue
        assert len(text) <= limit, f"{sketch}: cut on 128 px: {text!r}"
