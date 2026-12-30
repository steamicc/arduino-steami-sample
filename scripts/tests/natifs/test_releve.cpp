// SPDX-License-Identifier: GPL-3.0-or-later
// Tests for modules/releve.cpp, ported from scripts/tests/test_releve.py of
// micropython-steami-sample.

#include "essai.h"
#include "releve.h"

static const std::string HEADER = "essai;temps_s";
static const std::string START = HEADER + "\n";

static Recorder recorder(screen, buttons);
static bool open() { return recorder.begin("REACTION", HEADER.c_str()); }

// The answer to « Autre fichier » or « Fichier plein ».
static void answer(SteamiButton button) {
  screen.onShow = [button] {
    if (screen.lastSays("B : effacer")) buttons.press(button);
  };
}
static std::string x(size_t n) { return std::string(n, 'x'); }

// The content of a file of this activity, `size` bytes long, header first.
static std::string fileOf(size_t size) {
  std::string data = START;
  while (size - data.size() > 60) data += x(49) + "\n";
  data += x(size - data.size() - 1) + "\n";
  EQUAL(data.size(), size);
  return data;
}

// Rows "i;1000+i", as the Python tests.
static void numbered(int i, char* row, size_t size) { snprintf(row, size, "%d;%d", i, 1000 + i); }
static std::string numberedRows(int n) {
  std::string all;
  for (int i = 0; i < n; i++) all += std::to_string(i) + ";" + std::to_string(1000 + i) + "\n";
  return all;
}

// --- console ---

// The DAPLink loses characters of the console when the bridge interrupts it (57 lines out of 72
// on a V1c, on 2026-12-30): a line must be sent before the exchange starts.
TEST(the_console_is_sent_before_any_exchange_with_the_disk) {
  CHECK(open());
  CHECK(recorder.record("1;312"));
  CHECK(recorder.record("2;298"));
  EQUAL(recorder.recordAll(100, numbered), 100);
  EQUAL(Disk::overlaps, 0);
}

// --- opening ---

TEST(opens_the_named_file_and_writes_the_header_once) {
  CHECK(open());
  CHECK(recorder.ready());
  EQUAL(Disk::name, S("REACTION.CSV"));
  EQUAL(Disk::data, START);
  EQUAL(Serial.out, START);
  CHECK(open());
  EQUAL(Disk::data, START);
}

TEST(b_held_at_start_erases_the_file) {
  Disk::data = START + "1;2\n";
  buttons.held[1] = true;
  CHECK(open());
  EQUAL(Disk::data, START);
  CHECK(screen.said("Effacement"));
}

TEST(b_held_with_another_file_erases_without_asking) {
  Disk::data = "autre;en-tete\n1;2\n";
  buttons.held[1] = true;
  CHECK(open());
  EQUAL(Disk::data, START);
  CHECK(!screen.said("Autre fichier"));
}

TEST(b_held_with_an_empty_file_says_erasing_but_erases_nothing) {
  buttons.held[1] = true;
  CHECK(open());
  CHECK(screen.said("Effacement"));
  EQUAL(Disk::clears, 0);
  EQUAL(Disk::data, START);
}

TEST(failed_erase_says_so_and_stops_the_recording) {
  Disk::data = START + "1;2\n";
  Disk::clearWorks = false;
  buttons.held[1] = true;
  CHECK(!open());
  EQUAL(join(screen.shown.back()), S("Relevé|--|Effacement|impossible"));
  Serial.out.clear();
  CHECK(!recorder.record("3;4"));
  EQUAL(Serial.out, S("3;4\n"));
  EQUAL(Disk::data, START + "1;2\n");
  CHECK(!recorder.retry());
}

TEST(another_file_asks_and_b_erases_it) {
  Disk::data = "essai;signal;distraction;temps_ms\n1;son;non;250\n";
  answer(SteamiButton::B);
  CHECK(open());
  EQUAL(join(screen.shown[0]), S("Autre fichier|?|B : effacer|A : sans fichier"));
  EQUAL(Disk::data, START);
  EQUAL(Disk::name, S("REACTION.CSV"));
}

// On 128 px (V1a, V1b), a last line is cut after 13 characters.
TEST(the_small_screen_has_shorter_messages) {
  screen.size = 128;
  Disk::data = "autre;en-tete\n1;2\n";
  answer(SteamiButton::B);
  CHECK(open());
  EQUAL(join(screen.shown[0]), S("Autre fichier|?|B : effacer|A : continuer"));
  EQUAL(recorder.recordAll(2, numbered), 2);
  EQUAL(join(screen.shown.back()), S("Relevé|100 %|Écriture..."));
}

TEST(another_file_asks_and_a_leaves_it_intact) {
  const std::string old = "essai;signal;distraction;temps_ms\n1;son;non;250\n";
  Disk::data = old;
  answer(SteamiButton::A);
  CHECK(!open());
  CHECK(!recorder.full());
  EQUAL(Disk::name, S(""));
  Serial.out.clear();
  CHECK(!recorder.record("1;2"));
  EQUAL(Serial.out, S("1;2\n"));
  CHECK(!recorder.retry());
  CHECK(!recorder.record("3;4"));
  EQUAL(Disk::data, old);
}

// The buttons belong to the sketch: a press on B made long before must not erase the file.
TEST(a_press_before_the_question_does_not_answer_it) {
  Disk::data = "autre;en-tete\n1;2\n";
  buttons.isPressed(SteamiButton::A);  // the first call, made by the sketch
  buttons.press(SteamiButton::B);
  answer(SteamiButton::A);
  CHECK(!open());
  EQUAL(Disk::data, S("autre;en-tete\n1;2\n"));
}

TEST(a_header_that_only_starts_like_ours_is_another_file) {
  Disk::data = HEADER + "_x\n";
  answer(SteamiButton::A);
  CHECK(!open());
}

TEST(same_header_followed_by_crlf_is_the_same_file) {
  Disk::data = HEADER + "\r\n1;2\r\n";
  CHECK(open());
  EQUAL(Disk::writes.size(), 0u);
}

TEST(refused_header_makes_the_recorder_not_ready) {
  Disk::writesLeft = 0;
  CHECK(!open());
  CHECK(screen.said("Pas de disque"));
  CHECK(!recorder.retry());
}

TEST(refused_name_makes_the_recorder_not_ready) {
  Disk::nameRefused = true;
  CHECK(!open());
  CHECK(screen.said("Pas de disque"));
  EQUAL(Disk::writes.size(), 0u);
}

TEST(without_disk_it_says_so_two_seconds_and_still_prints) {
  Disk::works = false;
  const uint64_t start = Clock::ms;
  CHECK(!open());
  CHECK(Clock::ms - start >= 2000);
  EQUAL(join(screen.shown.back()), S("Relevé|--|Pas de disque"));
  Serial.out.clear();
  CHECK(!recorder.record("1;2"));
  EQUAL(recorder.recordAll(2, numbered), 0);
  EQUAL(Serial.out, S("1;2\n0;1000\n1;1001\n"));
  CHECK(!recorder.retry());
}

// Reading a sector could block the I2C bus on a DAPLink of 2024: never ask.
TEST(an_old_daplink_is_never_asked_for_a_sector) {
  Disk::configZone = false;
  CHECK(!open());
  EQUAL(Disk::reads.size(), 0u);
  CHECK(screen.said("Pas de disque"));
}

// --- record() ---

TEST(record_writes_a_line_to_the_file_and_the_console) {
  open();
  Serial.out.clear();
  CHECK(recorder.record("1;0.25"));
  EQUAL(Disk::data, START + "1;0.25\n");
  EQUAL(Serial.out, S("1;0.25\n"));
}

TEST(first_write_after_reopening_starts_with_a_line_break) {
  Disk::data = START + "1;2\n";
  open();
  EQUAL(Disk::writes.size(), 0u);
  recorder.record("3;4");
  recorder.record("5;6");
  EQUAL(join(Disk::writes), S("\n3;4|5;6"));
}

TEST(a_cut_last_line_is_ended_by_the_line_break) {
  Disk::data = START + "1;2\n3;";
  open();
  recorder.record("5;6");
  EQUAL(Disk::data, START + "1;2\n3;\n5;6\n");
}

TEST(record_ignores_a_nan_value) {
  open();
  Serial.out.clear();
  for (const char* line : {"1;nan", "NaN;1", "1; nan ;2", "nan"}) CHECK(!recorder.record(line));
  EQUAL(Disk::data, START);
  EQUAL(Serial.out, S(""));
  CHECK(recorder.record("nana;banane"));
}

TEST(a_failed_write_makes_the_recorder_not_ready) {
  open();
  Disk::works = false;
  CHECK(!recorder.record("1;2"));
  CHECK(!recorder.ready());
}

TEST(a_line_too_long_is_refused_and_changes_nothing) {
  open();
  CHECK(!recorder.record(x(239).c_str()));
  CHECK(recorder.ready());
  CHECK(recorder.record(x(238).c_str()));
}

// dtostrf() of the STM32 core writes 0.0 for NAN: a missing measure would look like a real one.
TEST(format_number_writes_nan_without_a_measure) {
  char text[16];
  EQUAL(S(formatNumber(NAN, 1, text)), S("nan"));
  EQUAL(S(formatNumber(21.25f, 2, text)), S("21.25"));
  EQUAL(S(formatNumber(-3.0f, 1, text)), S("-3.0"));
}

// --- recordAll() ---

TEST(record_all_joins_the_rows_in_one_write) {
  open();
  Serial.out.clear();
  EQUAL(recorder.recordAll(2, numbered), 2);
  EQUAL(Disk::writes.size(), 2u);
  EQUAL(Disk::data, START + numberedRows(2));
  EQUAL(Serial.out, numberedRows(2));
}

TEST(record_all_on_a_reopened_file_starts_with_a_line_break) {
  Disk::data = START + "1;2\n";
  open();
  EQUAL(recorder.recordAll(2, numbered), 2);
  EQUAL(join(Disk::writes), S("\n0;1000\n1;1001"));
}

TEST(record_all_writes_blocks_of_at_most_240_bytes) {
  open();
  EQUAL(recorder.recordAll(100, numbered), 100);
  const size_t blocks = Disk::writes.size() - 1;
  CHECK(blocks >= 3 && blocks <= 5);
  for (const std::string& block : Disk::writes) CHECK(block.size() + 1 <= 240);
  EQUAL(Disk::data, START + numberedRows(100));
}

// 'xxxxxxxxx;1' = 11 bytes, 12 with its line break: 20 rows fill a block of 240 bytes.
static void twelve(int, char* row, size_t size) { snprintf(row, size, "xxxxxxxxx;1"); }

TEST(a_block_of_exactly_240_bytes_stays_one_block) {
  open();
  EQUAL(recorder.recordAll(20, twelve), 20);
  EQUAL(Disk::writes.size(), 2u);
  EQUAL(Disk::writes[1].size() + 1, 240u);
}

TEST(one_more_row_starts_a_second_block) {
  open();
  EQUAL(recorder.recordAll(21, twelve), 21);
  EQUAL(Disk::writes.size(), 3u);
}

TEST(the_leading_line_break_counts_in_the_first_block) {
  Disk::data = START + "1;2\n";
  open();
  EQUAL(recorder.recordAll(20, twelve), 20);  // 1 + 240 bytes: two blocks
  EQUAL(Disk::writes.size(), 2u);
  for (const std::string& block : Disk::writes) CHECK(block.size() + 1 <= 240);
}

TEST(record_all_skips_nan_rows) {
  open();
  EQUAL(recorder.recordAll(4, [](int i, char* row, size_t size) {
    snprintf(row, size, i % 2 == 0 ? "%d;1" : "%d;nan", i);
  }), 2);
  EQUAL(Disk::data, START + "0;1\n2;1\n");
}

// snprintf() cuts a row that does not fit in ROW_BYTES: 118 bytes at most.
static void longSecondRow(int i, char* row, size_t size) {
  snprintf(row, size, "%0*d;7", i == 1 ? 150 : 1, i);
}

TEST(record_all_refuses_a_cut_row_and_is_not_complete) {
  open();
  Serial.out.clear();
  EQUAL(recorder.recordAll(3, longSecondRow), 2);
  EQUAL(Serial.out, S("0;7\nLigne trop longue\n2;7\n"));
  EQUAL(Disk::data, START + "0;7\n2;7\n");
  CHECK(recorder.ready());
}

TEST(a_row_of_118_bytes_is_written_and_one_of_119_is_refused) {
  open();
  EQUAL(recorder.recordAll(1, [](int, char* row, size_t size) {
    snprintf(row, size, "%s", x(118).c_str());
  }), 1);
  EQUAL(Disk::data, START + x(118) + "\n");
  EQUAL(recorder.recordAll(1, [](int, char* row, size_t size) {
    snprintf(row, size, "%s", x(119).c_str());
  }), 0);
  EQUAL(Disk::data, START + x(118) + "\n");
}

TEST(record_all_stops_writing_after_a_failed_block) {
  open();
  Disk::writesLeft = 1;
  Serial.out.clear();
  const int written = recorder.recordAll(100, numbered);
  CHECK(written > 0 && written < 100);
  CHECK(!recorder.ready());
  EQUAL(Disk::data, START + numberedRows(written));
  EQUAL(Serial.out, numberedRows(100));
  EQUAL(join(screen.shown.back()), S("Relevé|--|Écriture|impossible"));
}

TEST(a_single_block_refused_never_shows_100_percent) {
  open();
  Disk::writesLeft = 0;
  EQUAL(recorder.recordAll(2, numbered), 0);
  EQUAL(join(screen.shown.back()), S("Relevé|--|Écriture|impossible"));
  CHECK(!screen.said("100 %"));
}

TEST(progress_is_drawn_before_each_write) {
  open();
  const size_t before = screen.shown.size();
  std::vector<int> seen;
  Disk::onWrite = [&seen] { seen.push_back(atoi(screen.shown.back()[1].c_str())); };
  recorder.recordAll(100, numbered);
  EQUAL(seen[0], 0);
  for (size_t i = 1; i < seen.size(); i++) CHECK(seen[i] > seen[i - 1] && seen[i] < 100);
  EQUAL(join(screen.shown.back()), S("Relevé|100 %|Enregistrement"));
  EQUAL(screen.shown.size() - before, seen.size() + 1);
}

TEST(an_empty_series_writes_and_shows_nothing) {
  open();
  const size_t before = screen.shown.size();
  EQUAL(recorder.recordAll(0, numbered), 0);
  EQUAL(screen.shown.size(), before);
  EQUAL(Disk::writes.size(), 1u);
}

// --- retry() ---

TEST(retry_allows_a_new_attempt_with_a_line_break) {
  open();
  Disk::writesLeft = 0;
  CHECK(!recorder.record("1;2"));
  CHECK(recorder.retry());
  EQUAL(Disk::writes.size(), 1u);  // retry() writes nothing
  Disk::writesLeft = -1;
  CHECK(recorder.record("3;4"));
  EQUAL(Disk::writes.back(), S("\n3;4"));
}

TEST(retry_has_no_effect_when_ready) {
  open();
  CHECK(recorder.retry());
  recorder.record("1;2");
  EQUAL(join(Disk::writes), HEADER + "|1;2");
}

TEST(retry_after_a_failed_record_all_resumes) {
  open();
  Disk::writesLeft = 0;
  EQUAL(recorder.recordAll(1, numbered), 0);
  Disk::writesLeft = -1;
  CHECK(recorder.retry());
  EQUAL(recorder.recordAll(1, numbered), 1);
  EQUAL(Disk::writes.back(), S("\n0;1000"));
}

TEST(stop_forbids_a_retry) {
  open();
  recorder.stop();
  CHECK(!recorder.ready());
  CHECK(!recorder.retry());
}

// --- the line after B held ---

TEST(b_held_leaves_no_blank_line) {
  Disk::data = START + "1;2\n";
  buttons.held[1] = true;
  open();
  recorder.recordAll(2, numbered);
  EQUAL(Disk::data, START + numberedRows(2));
}

// --- the size limit ---

TEST(the_size_of_an_existing_file_is_found) {
  for (size_t size : {20, 255, 256, 257, 512, 1000, 7424, 7680, 7900, 15872, 15900}) {
    Disk::data = fileOf(size);
    Disk::reads.clear();
    CHECK(open());
    EQUAL(recorder.size(), size);
    CHECK(Disk::reads.size() <= 9);  // a binary search, not a full read
  }
}

TEST(a_line_right_at_the_limit_is_written) {
  Disk::data = fileOf(15900);
  open();
  CHECK(recorder.record(x(98).c_str()));  // 1 + 98 + 1 = 100 bytes
  EQUAL(Disk::data.size(), 16000u);
  CHECK(!recorder.full());
}

TEST(one_byte_over_the_limit_is_not_sent_and_says_full) {
  Disk::data = fileOf(15900);
  open();
  CHECK(!recorder.record(x(99).c_str()));
  EQUAL(Disk::data.size(), 15900u);
  CHECK(!recorder.ready() && recorder.full());
  EQUAL(join(screen.shown.back()), S("Fichier plein|--|Copier le CSV|puis B efface"));
  CHECK(!recorder.record("1"));
  CHECK(!recorder.retry());
}

TEST(a_refused_write_counts_against_the_limit) {
  Disk::data = fileOf(15900);
  open();
  Disk::writesLeft = 0;
  CHECK(!recorder.record(x(58).c_str()));  // 60 bytes, refused but counted
  CHECK(!recorder.full());
  Disk::writesLeft = -1;
  CHECK(recorder.retry());
  CHECK(!recorder.record(x(58).c_str()));  // 15900 + 60 + 60 > 16000
  CHECK(recorder.full());
}

TEST(record_all_writes_the_blocks_that_fit_then_stops) {
  Disk::data = fileOf(15800);
  open();
  Serial.out.clear();
  const int written = recorder.recordAll(100, numbered);
  CHECK(written > 0 && written < 100);
  CHECK(Disk::data.size() <= 16000);
  EQUAL(Disk::data, fileOf(15800) + "\n" + numberedRows(written));
  CHECK(recorder.full() && !recorder.ready());
  EQUAL(screen.shown.back()[0], S("Fichier plein"));
  EQUAL(Serial.out, numberedRows(100));  // the rest still goes to the console
}

// 'xxxxxxxx;1' = 10 bytes, 11 with its line break: 1 + 9 * 11 = 100 bytes, exactly the room.
static void eleven(int, char* row, size_t size) { snprintf(row, size, "xxxxxxxx;1"); }

TEST(record_all_fills_the_file_to_the_last_byte) {
  Disk::data = fileOf(15900);
  open();
  EQUAL(recorder.recordAll(10, eleven), 9);  // the tenth row does not fit
  EQUAL(Disk::data.size(), 16000u);
  CHECK(recorder.full());
}

TEST(a_file_already_full_asks_and_b_erases_it) {
  Disk::data = fileOf(15950);
  answer(SteamiButton::B);
  CHECK(open());
  EQUAL(join(screen.shown[0]), S("Fichier plein|?|B : effacer|A : sans fichier"));
  CHECK(!recorder.full());
  EQUAL(Disk::data, START);
}

TEST(a_file_already_full_asks_and_a_goes_on_without_file) {
  Disk::data = fileOf(16100);
  answer(SteamiButton::A);
  CHECK(!open());
  CHECK(recorder.full());
  CHECK(!recorder.retry());
  EQUAL(Disk::data, fileOf(16100));
}

TEST(a_file_with_room_does_not_ask) {
  Disk::data = fileOf(15890);
  CHECK(open());
  CHECK(!screen.said("Fichier plein"));
}

TEST(b_held_erases_a_full_file_without_asking) {
  Disk::data = fileOf(16100);
  buttons.held[1] = true;
  CHECK(open());
  CHECK(!screen.said("Fichier plein"));
  EQUAL(Disk::data, START);
}
