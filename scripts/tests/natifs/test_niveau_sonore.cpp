// SPDX-License-Identifier: GPL-3.0-or-later
// Tests for examples/exao/niveau-sonore, on the real modules: what the screen shows.

#include "croquis.h"
#include "../../../examples/exao/niveau-sonore/niveau-sonore.ino"

static const std::string HEADER = "temps_s;reprise;lieu;niveau_db;max_db\n";

static void room() {
  SteamiMicrophone::sound = [](uint64_t) { return 60.0f; };
  SteamiMicrophone::mute = [] { return false; };
}

// On 128 px (V1a, V1b), run() refuses a title or a last line of more than 13 characters.
TEST(nothing_is_cut_on_the_small_screen_after_a_power_cut) {
  room();
  ecran.size = 128;
  Disk::data = HEADER + "0;0;1;nan;nan\n300;0;1;60.0;62.0\n";
  run(400, {});
  CHECK(contains(World::lit(0), "|Reprise : 30 s|A : attendre\n"));
}

TEST(nothing_is_cut_on_the_small_screen_without_a_disk) {
  room();
  ecran.size = 128;
  Disk::works = false;
  run(400, {A(10), A(100)});
  CHECK(contains(World::lit(0), "Sans fichier"));
}

TEST(the_missing_file_keeps_its_words_on_the_round_screen) {
  room();
  Disk::works = false;
  run(400, {A(10), A(100)});
  CHECK(contains(World::lit(0), "|Non enregistré\n"));
}
