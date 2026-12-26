// SPDX-License-Identifier: GPL-3.0-or-later
// Tests for examples/exao/chambre-nuit, on the real modules, ported from
// scripts/tests/test_chambre_nuit.py of micropython-steami-sample.

#include "croquis.h"
#include "../../../examples/exao/chambre-nuit/chambre-nuit.ino"

static const std::string HEADER =
    "temps_s;reprise;lumiere_pct;niveau_db;max_db;temperature_c;humidite_pct\n";
static const std::string AIR = "20.0;50.6";  // 24.7 °C and 38 % read by the warm board

static double second(uint64_t ms) { return (ms - World::start) / 1000.0; }
static void light(std::function<float(double)> at) {
  JacdacLightSensor::light = [at] { return at(World::now()); };
}
static void sound(std::function<float(double)> at) {
  SteamiMicrophone::sound = [at](uint64_t ms) { return at(second(ms)); };
}
static void mute(double from, double to) {
  SteamiMicrophone::mute = [from, to] { return World::now() >= from && World::now() < to; };
}
static void room() {
  light([](double) { return 12.5f; });
  sound([](double) { return 60.0f; });
  mute(0, 0);
}
static World::Event disk(double at, int writesLeft) {
  return {at, [writesLeft] { Disk::writesLeft = writesLeft; }};
}
static void fill(int lines) {
  Disk::data = HEADER;
  for (int n = 0; n < lines; n++)
    Disk::data += std::to_string(n * 120) + ";0;0.0015;40.0;45.0;" + AIR + "\n";
}

// --- the file ---

TEST(one_line_every_two_minutes_with_the_four_measures) {
  room();
  run(250, {A(5)});
  EQUAL(Disk::name, S("CHAMBRE.CSV"));
  EQUAL(Disk::data, HEADER + "0;0;12.5000;;;" + AIR + "\n120;0;12.5000;60.0;60.0;" + AIR +
                        "\n240;0;12.5000;60.0;60.0;" + AIR + "\n");
}

TEST(a_very_low_light_is_not_written_as_zero) {
  room();
  light([](double) { return 100 / 65535.0f; });
  run(130, {A(5)});
  EQUAL(column(2), S("0.0015|0.0015"));
}

TEST(the_light_is_the_mean_of_the_period) {
  room();
  light([](double s) { return s < 5 ? 90.0f : s < 65 ? 20.0f : 40.0f; });
  run(250, {A(5)});
  const float mean = atof(rows()[1].c_str() + S("120;0;").size());
  CHECK(mean > 29 && mean < 31);
  CHECK(contains(rows()[0], ";20.0000;") && contains(rows()[2], ";40.0000;"));
}

TEST(the_sound_averages_the_energy_and_keeps_the_loudest_second) {
  room();
  sound([](double s) { return s >= 65 ? 80.0f : 60.0f; });
  run(130, {A(5)});
  const float level = atof(column(3).c_str() + 1);
  CHECK(level > 76.8 && level < 77.2);
  EQUAL(column(4), S("|80.0"));
}

TEST(less_than_half_of_the_sound_gives_empty_cells) {
  room();
  mute(10, 100);
  run(250, {A(5)});
  EQUAL(rows()[1], S("120;0;12.5000;;;") + AIR);
  EQUAL(column(3), S("||60.0"));
}

TEST(the_light_is_read_every_five_seconds) {
  room();
  run(125, {A(5)});
  int n = 0;
  for (const uint64_t at : JacdacLightSensor::reads) n += second(at) >= 5.5;
  CHECK(n == 23 || n == 24);
}

static void soundBefore(double start) {
  room();
  sound([start](double s) { return s < start ? 90.0f : 50.0f; });
  run(130, {A(start)});
  EQUAL(column(3), S("|50.0"));
  EQUAL(column(4), S("|50.0"));
}
TEST(the_sound_before_the_start_is_not_counted) { soundBefore(5.5); }
TEST(the_sound_of_the_second_of_the_start_is_not_counted) { soundBefore(5.9); }

TEST(a_pause_drops_the_period_and_a_whole_one_follows) {
  room();
  sound([](double s) { return s >= 200 && s < 230 ? 90.0f : 50.0f; });
  run(370, {A(5), B(220), A(230), A(240)});
  EQUAL(column(0), S("0|120|235|355"));
  EQUAL(column(4), S("|50.0||50.0"));
}

static void storedOffset(SteamiChip chip) {
  room();
  Air::chip = chip;
  Air::stored = -5;
  run(20, {A(5)});
  EQUAL(Disk::data, HEADER + "0;0;12.5000;;;" + AIR + "\n");
}
TEST(a_stored_calibration_is_not_added_on_v1c) { storedOffset(SteamiChip::BME280); }
TEST(a_stored_calibration_is_not_added_with_wsen_hids) { storedOffset(SteamiChip::WSEN_HIDS); }
TEST(a_stored_calibration_is_not_added_with_wsen_pads) { storedOffset(SteamiChip::WSEN_PADS); }

TEST(a_whole_night_fits_in_the_file) {
  room();
  light([](double) { return 100.0f; });  // the longest lines
  Disk::writeMs = 2000;
  run(14 * HOUR, {A(5)}, 1000);
  CHECK(rows().size() >= 14 * 30);
  CHECK(Disk::data.size() <= 16000);
  EQUAL(contains(World::lit(0), "Fichier plein"), false);
}

// --- the Light Sensor ---

TEST(without_the_module_the_rest_is_recorded_and_the_screen_says_it) {
  room();
  light([](double) { return NAN; });
  run(135, {A(10)});
  CHECK(startsWith(World::page(9), "Chambre|--|pas de module|"));
  EQUAL(Disk::data, HEADER + "0;0;;;;" + AIR + "\n120;0;;60.0;60.0;" + AIR + "\n");
}

TEST(the_module_unplugged_in_the_night_comes_back_alone) {
  room();
  light([](double s) { return s >= 120 && s < 380 ? NAN : 12.5f; });
  run(620, {A(5)});
  EQUAL(column(2), S("12.5000|12.5000|||12.5000|12.5000"));
  EQUAL(World::lit(40), S(""));
}

// --- the screen ---

TEST(the_page_shows_the_light_the_sound_and_the_temperature) {
  room();
  run(20, {A(10)});
  EQUAL(World::page(9), S("Chambre|12.5|%|60 dB 20.0 °C|A : démarrer"));
  EQUAL(World::page(18), S("Chambre|12.5|%|60 dB 20.0 °C|0 min"));
}

static void showsLight(float value, const char* text) {
  room();
  light([value](double) { return value; });
  run(5, {});
  CHECK(startsWith(World::page(4), S("Chambre|") + text + "|%|"));
}
TEST(the_dark_is_shown_as_0) { showsLight(0, "0"); }
TEST(one_step_of_the_module_is_not_shown_as_0) { showsLight(100 / 65535.0f, "0.0015"); }
TEST(four_decimals_under_1_percent) { showsLight(0.2f, "0.2000"); }
TEST(one_decimal_above_1_percent) { showsLight(3.14159f, "3.1"); }

TEST(the_page_turns_black_after_the_start_and_stays_black) {
  room();
  run(2 * HOUR, {A(5)}, 200);
  CHECK(World::page(30) != BLACK);
  EQUAL(World::page(37), BLACK);
  EQUAL(World::lit(37), S(""));
  EQUAL(rows().size(), 60u);
}

TEST(the_page_stays_lit_before_the_start_and_during_a_pause) {
  room();
  run(400, {A(200), A(210)});
  CHECK(contains(World::page(199), "A : démarrer"));
  CHECK(contains(World::page(399), "A : reprendre"));
}

static void lightsThePageOnly(World::Event press) {
  room();
  run(500, {A(5), press});
  CHECK(contains(World::page(302), "|4 min"));
  EQUAL(World::page(335), BLACK);
  EQUAL(column(0), S("0|120|240|360|480"));
}
TEST(a_on_a_black_page_lights_it_and_does_nothing_else) { lightsThePageOnly(A(300)); }
TEST(b_on_a_black_page_lights_it_and_does_nothing_else) { lightsThePageOnly(B(300)); }

TEST(a_press_in_the_same_minute_draws_the_page_again) {
  room();
  run(50, {A(5), B(40)});
  EQUAL(World::page(39), BLACK);
  EQUAL(World::page(42), S("Chambre|12.5|%|60 dB 20.0 °C|0 min"));
}

TEST(a_second_press_on_a_makes_the_pause) {
  room();
  run(500, {A(5), A(300), A(305)});
  CHECK(contains(World::page(499), "A : reprendre"));
  EQUAL(column(0), S("0|120|240"));
}

TEST(b_on_a_lit_page_keeps_it_longer) {
  room();
  run(300, {A(5), B(25)});
  CHECK(World::page(50) != BLACK);
  EQUAL(World::lit(57), S(""));
}

TEST(a_press_during_a_write_lights_the_page_only) {
  room();
  Disk::writeMs = 2000;
  run(300, {A(5), A(126.5)});
  CHECK(contains(World::page(130), "|2 min"));
  EQUAL(rows().size(), 3u);
}

TEST(a_press_just_after_a_is_read_makes_no_pause) {
  room();
  pressAfterReading(SteamiButton::A, 100);
  run(200, {A(5)});
  CHECK(contains(World::page(102), "|1 min"));
  EQUAL(World::page(199), BLACK);
  EQUAL(column(0), S("0|120"));
}

TEST(a_is_read_once_a_turn) {
  room();
  ReadsOfA::count();
  run(100, {A(5)});
  CHECK(ReadsOfA::perTurn.size() > 100);
  EQUAL(ReadsOfA::most(), 1);
}

// --- the faults ---

TEST(a_silent_microphone_is_told_and_tried_again) {
  room();
  mute(0, 10);
  run(20, {});
  CHECK(contains(World::page(9), "|Micro muet|"));
  CHECK(contains(World::page(18), "|60 dB 20.0 °C|"));
}

TEST(a_silent_thermometer_is_told_and_gives_empty_cells) {
  room();
  Air::present = false;
  run(135, {A(10)});
  CHECK(contains(World::page(9), "|Capteur muet|"));
  EQUAL(rows()[1], S("120;0;12.5000;60.0;60.0;;"));
}

TEST(both_silent_sensors_are_told) {
  room();
  Air::present = false;
  mute(0, 1e9);
  run(15, {A(10)});
  CHECK(contains(World::page(9), "|Son, T° muets|"));
}

TEST(refused_then_lost_lines_do_not_light_the_room) {
  room();
  run(2 * HOUR, {A(5), disk(60, 0), disk(HOUR, -1), B(2 * HOUR - 10)}, 200);
  EQUAL(World::lit(40, 2 * HOUR - 11), S(""));
  CHECK(contains(World::page(2 * HOUR - 1), " perdue"));
}

TEST(waiting_lines_are_told) {
  room();
  run(140, {A(5), disk(60, 0), B(130)});
  CHECK(startsWith(World::page(139), "1 en attente|"));
}

TEST(an_absent_disk_is_told_before_the_start) {
  room();
  Disk::works = false;
  run(100, {A(60)});
  CHECK(startsWith(World::page(50), "Non enregistré|"));
  EQUAL(Disk::data, S(""));
}

TEST(a_file_full_in_the_night_does_not_light_the_room) {
  room();
  fill(454);
  run(2 * HOUR, {A(2 * HOUR - 10)}, 200);
  CHECK(Disk::data.size() > 15800 && Disk::data.size() <= 16000);
  EQUAL(World::lit(120, 2 * HOUR - 11), S(""));
  const std::string morning = World::lit(2 * HOUR - 10);
  CHECK(startsWith(morning, "Fichier plein|"));
  EQUAL(contains(morning, "Chambre"), false);
}

TEST(a_press_on_a_full_file_page_is_not_kept_for_later) {
  room();
  fill(454);
  run(HOUR, {A(1800), A(1810)}, 200);
  CHECK(startsWith(World::page(1838), "Fichier plein|"));
  EQUAL(World::lit(1842), S(""));
}

TEST(a_file_full_at_the_start_keeps_its_message) {
  room();
  fill(463);
  run(300, {A(10)});
  CHECK(startsWith(World::page(299), "Fichier plein|"));
}

TEST(after_a_power_cut_the_recording_goes_on_alone_then_turns_black) {
  room();
  Disk::data = HEADER + "0;0;1.0000;;;" + AIR + "\n120;0;1.0000;40.0;45.0;" + AIR + "\n";
  run(200, {});
  CHECK(contains(World::lit(0), "Reprise : "));
  EQUAL(column(0), S("0|120|121|241"));
  EQUAL(column(1), S("0|0|1|1"));
  EQUAL(World::lit(80), S(""));
}

// On 128 px (V1a, V1b), run() refuses a title or a last line of more than 13 characters.
TEST(nothing_is_cut_on_the_small_screen_after_a_power_cut) {
  room();
  ecran.size = 128;
  Disk::data = HEADER + "0;0;1.0000;;;" + AIR + "\n";
  run(200, {});
  CHECK(contains(World::lit(0), "Reprise 30 s"));
}

TEST(nothing_is_cut_on_the_small_screen_without_a_disk) {
  room();
  ecran.size = 128;
  Disk::works = false;
  run(200, {A(10), A(100)});
  CHECK(contains(World::lit(0), "Sans fichier"));
}
