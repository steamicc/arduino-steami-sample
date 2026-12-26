// SPDX-License-Identifier: GPL-3.0-or-later
// Tests for examples/exao/confort-pieces, on the real modules: what the screen shows.

#include "croquis.h"
#include "../../../examples/exao/confort-pieces/confort-pieces.ino"

static const std::string HEADER = "temps_s;reprise;temperature_c;humidite_pct\n";

// On 128 px (V1a, V1b), run() refuses a title or a last line of more than 13 characters.
TEST(nothing_is_cut_on_the_small_screen_after_a_power_cut) {
  ecran.size = 128;
  Disk::data = HEADER + "0;0;20.0;50.0\n600;0;20.0;50.0\n";
  run(700, {});
  CHECK(contains(World::lit(0), "Reprise 30 s"));
}

TEST(nothing_is_cut_on_the_small_screen_without_a_disk) {
  ecran.size = 128;
  Disk::works = false;
  run(700, {A(10), A(100)});
  CHECK(contains(World::lit(0), "Sans fichier"));
}

TEST(the_countdown_keeps_its_colon_on_the_round_screen) {
  Disk::data = HEADER + "0;0;20.0;50.0\n";
  run(60, {});
  CHECK(contains(World::lit(0), "|Reprise : 30 s\n"));
}
