// SPDX-License-Identifier: GPL-3.0-or-later
// Tests for examples/exao/agitation-nuit, on the real modules, ported from
// scripts/tests/test_agitation_nuit.py of micropython-steami-sample.

#include "croquis.h"
#include "../../../examples/exao/agitation-nuit/agitation-nuit.ino"

static const std::string HEADER = "temps_s;reprise;mouvements;max_g\n";

static void rest() { SteamiAccelerometer::norm = [] { return 1.0f; }; }
// The board at rest, except during a shock of 0.1 s at each time.
static void shocks(std::vector<double> times, float size = 0.2f, float still = 1) {
  SteamiAccelerometer::norm = [times, size, still] {
    for (const double t : times)
      if (World::now() >= t && World::now() < t + 0.1) return still + size;
    return still;
  };
}
static void silent(double from, double to) {
  SteamiAccelerometer::norm = [from, to] {
    return World::now() >= from && World::now() < to ? NAN : 1.0f;
  };
}
static std::string moves() { return column(2); }
static World::Event disk(double at, int writesLeft) {
  return {at, [writesLeft] { Disk::writesLeft = writesLeft; }};
}
static void fill(int lines) {
  Disk::data = HEADER;
  for (int n = 0; n < lines; n++) Disk::data += std::to_string(n * 60 + 10000) + ";0;12;0.123\n";
}

// --- the file ---

TEST(one_line_a_minute_and_the_start_has_empty_cells) {
  rest();
  run(130, {A(5)});
  EQUAL(Disk::name, S("AGITE.CSV"));
  EQUAL(Disk::data, HEADER + "0;0;;\n60;0;0;0.000\n120;0;0;0.000\n");
}

TEST(movements_and_the_largest_deviation_of_the_minute) {
  shocks({20, 30, 40});
  run(130, {A(5)});
  EQUAL(moves(), S("|3|0"));
  EQUAL(column(3).substr(0, 4), S("|0.2"));
}

TEST(a_lighter_board_moves_too) {
  shocks({20}, -0.3f);
  run(70, {A(5)});
  EQUAL(moves(), S("|1"));
}

TEST(close_shocks_are_one_movement) {
  shocks({20, 21.5, 23, 24.5, 26, 28.6});
  run(70, {A(5)});
  EQUAL(moves(), S("|2"));
}

TEST(a_movement_across_two_minutes_counts_in_both) {
  shocks({63, 64.5, 66, 67.5});
  run(130, {A(5)});
  EQUAL(moves(), S("|1|1"));
}

TEST(close_shocks_stay_one_movement_when_millis_wraps) {
  shocks({43.5, 45, 46.5});  // millis() goes back to 0 at 45 s
  run(70, {A(5)});
  EQUAL(moves(), S("|1"));
}

TEST(a_board_that_does_not_read_1_g_at_rest) {
  shocks({50}, 0.2f, 1.07f);
  run(100, {A(30)});
  EQUAL(moves(), S("|1"));
}

TEST(a_board_turned_over_does_not_move_for_ever) {
  SteamiAccelerometer::norm = [] { return World::now() < 100 ? 1.04f : 0.96f; };
  run(320, {A(30)});
  EQUAL(moves(), S("|0|1|0|0"));
}

TEST(what_moved_before_the_start_is_not_counted) {
  shocks({10, 20, 29});
  run(100, {A(30)});
  EQUAL(moves(), S("|0"));
}

TEST(a_pause_drops_its_minute) {
  shocks({80, 100}, 0.4f);
  run(200, {A(5), B(90), A(91), A(120)});
  EQUAL(moves(), S("|0||0"));
}

TEST(a_whole_night_fits_in_the_file) {
  SteamiAccelerometer::norm = [] {
    return static_cast<int64_t>(World::now() * 10) % 30 == 0 ? 1.2f : 1.0f;
  };
  run(12 * HOUR + 60, {A(5)}, 99);
  CHECK(rows().size() >= 12 * 60);
  CHECK(Disk::data.size() < 16000);
  EQUAL(contains(World::lit(0), "Fichier plein"), false);
}

// --- the silent sensor ---

TEST(a_silent_sensor_gives_empty_cells_and_not_0) {
  silent(0, 1e9);
  run(140, {A(10)});
  EQUAL(Disk::data, HEADER + "0;0;;\n60;0;;\n120;0;;\n");
  EQUAL(World::page(9), S("Agitation|--||Capteur muet|A : démarrer"));
}

TEST(a_sensor_silent_for_most_of_a_minute_then_back) {
  silent(70, 115);
  run(190, {A(5), B(100)});
  EQUAL(moves(), S("|0||0"));
  EQUAL(World::page(102), S("Agitation|--||Capteur muet|1 min"));
}

// --- the screen ---

TEST(the_deviation_is_live_before_the_start) {
  shocks({10, 20}, 0.12f);
  run(30, {});
  CHECK(contains(World::lit(10, 13), "Mouvement|0.1"));
  CHECK(startsWith(World::page(18), "Repos|0.00"));
  CHECK(contains(World::page(18), "|g|Seuil 0.05 g|A : démarrer"));
  EQUAL(Disk::data, HEADER);
}

TEST(the_page_turns_black_after_the_start_and_stays_black) {
  SteamiAccelerometer::norm = [] {
    return World::now() > 600 && World::now() < 900 ? NAN : World::now() > 1000 ? 1.3f : 1.0f;
  };
  run(2 * HOUR, {A(5)}, 200);
  CHECK(World::page(30) != BLACK);
  EQUAL(World::page(37), BLACK);
  EQUAL(World::lit(37), S(""));
}

TEST(the_page_stays_lit_before_the_start_and_during_a_pause) {
  rest();
  run(400, {A(200), A(210)});
  CHECK(contains(World::page(199), "A : démarrer"));
  CHECK(contains(World::page(399), "A : reprendre"));
}

static void lightsThePageOnly(World::Event press) {
  shocks({290});
  run(500, {A(5), press});
  CHECK(contains(World::page(302), "1 mouvement|4 min"));
  EQUAL(World::page(335), BLACK);
  EQUAL(column(0), S("0|60|120|180|240|300|360|420|480"));
}
TEST(a_on_a_black_page_lights_it_and_does_nothing_else) { lightsThePageOnly(A(300)); }
TEST(b_on_a_black_page_lights_it_and_does_nothing_else) { lightsThePageOnly(B(300)); }

TEST(the_morning_page_gives_the_total_of_the_night) {
  shocks({20, 100, 110, 400});
  run(1300, {A(5), B(1200)});
  CHECK(contains(World::page(1202), "4 mouvements|19 min"));
}

TEST(the_total_drops_the_minute_of_a_pause_like_the_file) {
  shocks({20, 80});
  run(300, {A(5), B(90), A(91), A(120), B(250)});
  CHECK(contains(World::page(252), "|1 mouvement|"));
}

TEST(a_total_above_999_still_fits) {
  SteamiAccelerometer::norm = [] {
    return static_cast<int64_t>(World::now() * 10) % 30 == 0 ? 1.2f : 1.0f;
  };
  run(2 * HOUR, {A(5), B(2 * HOUR - 10)}, 99);
  CHECK(contains(World::page(2 * HOUR - 5), "|Total : "));
}

TEST(a_second_press_on_a_makes_the_pause) {
  rest();
  run(500, {A(5), A(300), A(303)});
  CHECK(contains(World::page(499), "A : reprendre"));
  EQUAL(rows().size(), 5u);
}

TEST(a_press_just_after_a_is_read_makes_no_pause) {
  rest();
  pressAfterReading(SteamiButton::A, 300);
  run(500, {A(5)});
  CHECK(contains(World::page(302), "|4 min"));
  EQUAL(World::page(450), BLACK);
  EQUAL(rows().size(), 9u);
}

TEST(a_press_just_after_b_is_read_makes_no_pause) {
  rest();
  pressAfterReading(SteamiButton::B, 300);
  run(500, {A(5)});
  EQUAL(World::page(450), BLACK);
  EQUAL(rows().size(), 9u);
}

TEST(a_is_read_once_a_turn) {
  rest();
  ReadsOfA::count();
  run(100, {A(5)});
  CHECK(ReadsOfA::perTurn.size() > 100);
  EQUAL(ReadsOfA::most(), 1);
}

TEST(b_on_a_lit_page_keeps_it_longer) {
  rest();
  run(200, {A(5), B(25)});
  CHECK(World::page(50) != BLACK);
  EQUAL(World::lit(57), S(""));
}

// --- the disk ---

TEST(refused_then_lost_lines_do_not_light_the_room) {
  rest();
  run(HOUR, {A(5), disk(70, 0), disk(HOUR / 2, -1), B(HOUR - 10)}, 200);
  EQUAL(World::lit(40, HOUR - 11), S(""));
  CHECK(contains(World::page(HOUR - 1), " perdue"));
}

TEST(waiting_lines_are_told) {
  rest();
  run(75, {A(5), disk(50, 0), B(70)});
  CHECK(startsWith(World::page(74), "1 en attente|"));
}

TEST(the_message_of_a_lost_line_leaves_the_lit_page) {
  rest();
  run(715, {A(5), A(25), A(45), disk(50, 0), B(690)});
  CHECK(contains(World::lit(690), "Relevé|1|ligne perdue|Écriture refusée"));
  CHECK(startsWith(World::page(714), "10 en attente|"));
}

TEST(an_absent_disk_is_told_before_the_start) {
  rest();
  Disk::works = false;
  run(100, {A(60)});
  CHECK(startsWith(World::page(50), "Non enregistré|"));
  EQUAL(Disk::data, S(""));
  CHECK(contains(Serial.out, "0;0;;\n"));  // on the console
}

TEST(a_file_full_in_the_night_does_not_light_the_room) {
  rest();
  fill(925);
  run(HOUR, {A(HOUR - 10)}, 200);
  CHECK(Disk::data.size() > 15800 && Disk::data.size() <= 16000);
  EQUAL(World::lit(120, HOUR - 11), S(""));
  const std::string morning = World::lit(HOUR - 10);
  CHECK(startsWith(morning, "Fichier plein|1|ligne perdue|Copier le CSV|puis B efface\n"));
  EQUAL(contains(morning, "Repos"), false);
}

TEST(a_on_the_page_of_a_full_file_does_not_light_it_again_later) {
  rest();
  fill(925);
  run(HOUR, {B(HOUR - 100), A(HOUR - 90)}, 200);
  CHECK(startsWith(World::page(HOUR - 65), "Fichier plein|"));
  EQUAL(World::lit(HOUR - 55), S(""));
}

TEST(a_file_full_at_the_start_keeps_its_message) {
  rest();
  fill(935);
  run(300, {A(10)});
  CHECK(startsWith(World::page(299), "Fichier plein|"));
}

TEST(after_a_power_cut_the_recording_goes_on_alone_then_turns_black) {
  rest();
  Disk::data = HEADER + "0;0;;\n60;0;2;0.150\n";
  run(150, {});
  CHECK(contains(World::lit(0), "Repos|0.000|g|A : attendre|Reprise : "));
  EQUAL(Disk::data, HEADER + "0;0;;\n60;0;2;0.150\n\n61;1;;\n121;1;0;0.000\n");
  EQUAL(World::lit(80), S(""));
}

TEST(a_during_the_countdown_waits_for_another_press) {
  rest();
  Disk::data = HEADER + "0;0;;\n60;0;2;0.150\n";
  run(200, {A(10), A(100)});
  CHECK(contains(World::page(99), "A : reprendre"));
  EQUAL(column(0), S("0|60|61|121"));
}

// On 128 px (V1a, V1b), run() refuses a title or a last line of more than 13 characters.
TEST(nothing_is_cut_on_the_small_screen_after_a_power_cut) {
  rest();
  ecran.size = 128;
  Disk::data = HEADER + "0;0;;\n60;0;2;0.150\n";
  run(150, {});
  CHECK(contains(World::lit(0), "|Reprise 2"));  // the first page waits for a measure
}

TEST(the_message_of_a_lost_line_is_whole_on_the_small_screen) {
  rest();
  ecran.size = 128;
  run(715, {A(5), A(25), A(45), disk(50, 0), B(690)});
  CHECK(contains(World::lit(690), "Relevé|1|ligne perdue|Écriture|refusée"));
}

TEST(nothing_is_cut_on_the_small_screen_without_a_disk) {
  rest();
  ecran.size = 128;
  Disk::works = false;
  run(150, {A(10), A(100)});
  CHECK(contains(World::lit(0), "Sans fichier"));
}
