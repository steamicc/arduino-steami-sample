// SPDX-License-Identifier: GPL-3.0-or-later
// Tests for modules/suivi.cpp, on the real releve.cpp, ported from scripts/tests/test_suivi.py of
// micropython-steami-sample.

#include "essai.h"
#include "suivi.h"

static const std::string HEADER = "temps_s;reprise;lieu;niveau_db";
static const std::string START = HEADER + "\n";

static LongRecorder recorder(screen, buttons);

static void open(uint32_t periodS = 60) {
  Disk::sectorMs = 200;
  recorder.begin("BRUIT", HEADER.c_str(), periodS);
}
static bool press() {
  buttons.press(SteamiButton::A);
  return recorder.update();
}
// Calls update() every second; returns how many times a line was due.
static int wait(int seconds) {
  int due = 0;
  for (int i = 0; i < seconds; i++) {
    delay(1000);
    due += recorder.update();
  }
  return due;
}
// Goes to the next period and writes its line.
static bool nextLine(const std::string& values) {
  for (int i = 0; i < 10000; i++) {
    delay(1000);
    if (recorder.update()) return recorder.record(values.c_str());
  }
  fail(__LINE__, "no line is due");
  return false;
}
static std::string N(int i) { return std::to_string(i); }

// Lines "60 i;0;3;i" of a file of this activity.
static std::string series(int n, int first = 0) {
  std::string all;
  for (int i = first; i < n; i++) all += N(60 * i) + ";0;3;" + N(i) + "\n";
  return all;
}
static std::string last() { return recorder.last() == nullptr ? "none" : recorder.last(); }
static std::string x(size_t n) { return std::string(n, 'x'); }

// Gives the number of the first read of the search of the last line, on a file already there.
static int searchFrom(const std::string& data) {
  int first = 0;
  Disk::data = data;
  screen.onShow = [&first] {
    if (screen.lastSays("Lecture")) first = Disk::reads.size() + 1;
  };
  open();
  screen.onShow = nullptr;
  Disk::reads.clear();
  return first;
}

// --- pace ---

TEST(first_start_waits_for_a) {
  open();
  CHECK(recorder.ready() && !recorder.running());
  EQUAL(last(), S("none"));
  EQUAL(Disk::data, START);
  EQUAL(wait(300), 0);
  EQUAL(recorder.resumeIn(), 0u);
  CHECK(press());
  CHECK(recorder.running());
  CHECK(recorder.record("1;60.5"));
  EQUAL(Disk::data, START + "0;0;1;60.5\n");
  CHECK(!recorder.update());
}

TEST(one_line_per_period) {
  open(10);
  press();
  EQUAL(wait(100), 10);
  EQUAL(recorder.timeS(), 100u);
}

TEST(pause_counts_in_the_time) {
  open();
  press();
  recorder.record("1;60");
  wait(30);
  CHECK(!press());
  CHECK(!recorder.running());
  EQUAL(wait(90), 0);
  CHECK(press());  // the line missed during the pause, once
  recorder.record("1;61");
  nextLine("1;62");
  EQUAL(Disk::data, START + "0;0;1;60\n120;0;1;61\n180;0;1;62\n");
}

TEST(time_stays_right_beyond_the_limit_of_millis) {
  open(600);
  press();
  recorder.record("1;60");
  for (int i = 0; i < 60 * 24 * 6; i++) {  // 60 days: millis() wraps after 49.7 days
    delay(600000);
    CHECK(recorder.update());
  }
  recorder.record("1;61");
  EQUAL(Disk::writes.back(), S("5184000;0;1;61"));
}

TEST(resume_beyond_the_limit_of_millis) {
  Disk::data = START + "5184000;0;1;61\n";
  open();
  EQUAL(wait(30), 1);
  recorder.record("1;62");
  EQUAL(Disk::writes.back(), S("\n5184001;1;1;62"));
}

TEST(deadlines_do_not_drift) {
  Disk::writeMs = 300;
  open();
  int lines = 0;
  bool due = press();
  while (lines < 1000) {
    if (due) {
      CHECK(recorder.record("1;60"));
      lines++;
    }
    delay(70);
    due = recorder.update();
  }
  EQUAL(Disk::writes.back(), S("59940;0;1;60"));
}

TEST(missed_deadlines_are_skipped) {
  open();
  press();
  delay(200000);
  CHECK(recorder.update());
  CHECK(!recorder.update());
  EQUAL(wait(39), 0);
  EQUAL(wait(1), 1);  // 240 s: back on the fixed deadlines
}

TEST(restart_period_waits_for_a_whole_period) {
  open();
  recorder.restartPeriod();  // before the start: the first line still comes at once
  CHECK(press());
  wait(40);
  recorder.restartPeriod();
  EQUAL(Disk::writes.size(), 1u);
  EQUAL(wait(59), 0);
  EQUAL(wait(1), 1);
}

// --- resume ---

TEST(resume_after_a_reboot) {
  Disk::data = START + "60;0;3;60\n120;0;3;61.2\n";
  open();
  EQUAL(last(), S("3;61.2"));
  CHECK(screen.said("Lecture"));
  EQUAL(recorder.resumeIn(), 30u);
  EQUAL(wait(29), 0);
  CHECK(!recorder.running());
  EQUAL(recorder.resumeIn(), 1u);
  EQUAL(wait(1), 1);
  CHECK(recorder.running());
  EQUAL(recorder.resumeIn(), 0u);
  recorder.record("3;62");
  nextLine("3;63");
  EQUAL(join(Disk::writes), S("\n121;1;3;62|181;1;3;63"));
}

TEST(a_stops_the_resume) {
  Disk::data = START + "120;0;3;61.2\n";
  open();
  wait(10);
  CHECK(!press());
  EQUAL(recorder.resumeIn(), 0u);
  EQUAL(wait(600), 0);
  EQUAL(Disk::writes.size(), 0u);
  CHECK(press());
  recorder.record("3;62");
  EQUAL(Disk::writes.back(), S("\n121;1;3;62"));
}

TEST(resume_ignores_a_cut_line) {
  Disk::data = START + "120;0;3;61.2\n180;0;3;6";
  open();
  EQUAL(last(), S("3;61.2"));
  wait(30);
  recorder.record("3;62");
  EQUAL(Disk::data, START + "120;0;3;61.2\n180;0;3;6\n121;1;3;62\n");
}

TEST(resume_ignores_a_cut_line_ended_by_a_line_break) {
  Disk::data = START + "120;0;3;61.2\n18\n";
  open();
  EQUAL(last(), S("3;61.2"));
}

TEST(resume_reads_a_line_across_two_sectors) {
  const std::string line = "120;0;3;61.2\n";
  for (size_t size = 505; size < 530; size++) {
    Disk::data = START + "60;0;1;";
    Disk::data += x(size - Disk::data.size() - line.size() - 1) + "\n" + line;
    EQUAL(Disk::data.size(), size);
    open();
    EQUAL(last(), S("3;61.2"));
  }
}

// A line longer than a row is never ours, whatever the sectors it covers: the one before is taken.
TEST(resume_skips_a_line_longer_than_a_row) {
  for (size_t length : {90, 100, 200, 255, 256, 257, 300, 600, 900}) {
    for (size_t shift = 0; shift < 60; shift++) {
      Disk::data = START + "0;0;1;" + x(shift) + "\n120;0;3;61.2\n180;0;1;" + x(length) + "\n";
      char line[LONG_ROW_BYTES];
      CHECK(findLastLine(HEADER.c_str(), line) == LastLine::FOUND);
      EQUAL(S(line), S("120;0;3;61.2"));
    }
  }
}

// Every position of the end of the file against the sectors, with complete and cut lines.
TEST(last_line_is_right_for_any_length_of_file) {
  const std::string all = START + series(60);
  for (size_t size = START.size(); size <= all.size(); size++) {
    Disk::data = all.substr(0, size);
    const size_t end = Disk::data.rfind('\n');
    const size_t start = Disk::data.rfind('\n', end - 1);
    char line[LONG_ROW_BYTES] = "none";
    findLastLine(HEADER.c_str(), line);
    EQUAL(S(line), start == std::string::npos ? S("none")
                                              : Disk::data.substr(start + 1, end - start - 1));
  }
}

TEST(last_line_finds_the_end_of_a_long_file_in_few_reads) {
  Disk::data = START + series(20000);
  char line[LONG_ROW_BYTES];
  CHECK(findLastLine(HEADER.c_str(), line) == LastLine::FOUND);
  EQUAL(S(line), S("1199940;0;3;19999"));
  CHECK(Disk::reads.size() < 25);
}

TEST(last_line_of_any_header) {
  Disk::data = "releve;lieu;lumiere_pct\n1;1;40\n2;5;12\n";
  char line[LONG_ROW_BYTES];
  CHECK(findLastLine("releve;lieu;lumiere_pct", line) == LastLine::FOUND);
  EQUAL(S(line), S("2;5;12"));
}

TEST(no_last_line_without_a_line_of_this_activity) {
  char line[LONG_ROW_BYTES];
  for (const std::string& content : {S(""), START, HEADER, S("autre;x;y;z\n1;2;3;4\n"),
                                     HEADER + "x\n1;2;3;4\n"}) {
    Disk::data = content;
    CHECK(findLastLine(HEADER.c_str(), line) == LastLine::NONE);
  }
  Disk::works = false;
  CHECK(findLastLine(HEADER.c_str(), line) == LastLine::NO_DISK);
}

TEST(resume_skips_empty_lines) {
  Disk::data = START + "120;0;3;61.2\n\n\n\n";
  open();
  EQUAL(last(), S("3;61.2"));
}

TEST(resume_keeps_the_empty_cells) {
  Disk::data = START + "120;4;3;\n";
  open();
  EQUAL(last(), S("3;"));
  wait(30);
  recorder.record("3;nan");
  EQUAL(Disk::writes.back(), S("\n121;5;3;"));
}

TEST(resume_reads_crlf_lines) {
  Disk::data = HEADER + "\r\n120;0;3;61.2\r\n";
  open();
  EQUAL(last(), S("3;61.2"));
}

TEST(resume_with_the_header_alone_waits_for_a) {
  Disk::data = START;
  open();
  EQUAL(last(), S("none"));
  EQUAL(recorder.resumeIn(), 0u);
  EQUAL(wait(60), 0);
  CHECK(press());
  recorder.record("1;60");
  EQUAL(Disk::writes.back(), S("\n0;0;1;60"));
}

// --- silent disk ---

TEST(resume_survives_a_failed_read_at_any_time) {
  for (int number = 1; number < 24; number++) {
    Disk::data = START + series(200);
    Disk::reads.clear();
    Disk::errors = {number};
    open();
    CHECK(recorder.ready());
    EQUAL(last(), S("3;199"));
    EQUAL(wait(30), 1);
    CHECK(recorder.record("3;200"));
    EQUAL(Disk::writes.back(), S("\n11941;1;3;200"));
  }
}

TEST(resume_waits_for_a_disk_silent_during_the_search) {
  Disk::muteAt = searchFrom(START + series(200)) + 2;
  Disk::muteMs = 12000;
  open();
  CHECK(recorder.ready());
  EQUAL(last(), S("3;199"));
  EQUAL(recorder.resumeIn(), 30u);
}

TEST(search_that_never_ends_is_told_and_writes_nothing) {
  Disk::muteAt = searchFrom(START + series(200)) + 2;
  Disk::muteMs = 600000;
  const uint64_t start = Clock::ms;
  open();
  CHECK(Clock::ms - start < 90000);
  CHECK(!recorder.ready());
  EQUAL(last(), S("none"));
  EQUAL(recorder.resumeIn(), 0u);
  CHECK(screen.lastSays("Pas de disque"));
  wait(600);
  press();
  CHECK(!recorder.record("3;200"));
  EQUAL(Disk::writes.size(), 0u);  // never a line with a wrong time
}

TEST(resume_waits_for_a_disk_silent_while_the_file_is_opened) {
  Disk::data = START + series(200);
  Disk::muteAt = 4;
  Disk::muteMs = 25000;
  open();
  CHECK(recorder.ready());
  EQUAL(last(), S("3;199"));
  EQUAL(recorder.resumeIn(), 30u);
}

TEST(file_that_never_opens_is_told_and_writes_nothing) {
  Disk::data = START + series(200);
  Disk::muteAt = 4;
  Disk::muteMs = 600000;
  const uint64_t start = Clock::ms;
  open();
  CHECK(Clock::ms - start < 90000);
  CHECK(!recorder.ready());
  CHECK(screen.lastSays("Pas de disque"));
  wait(600);
  EQUAL(Disk::writes.size(), 0u);
}

TEST(disk_absent_at_start_is_tried_for_ten_seconds) {
  Disk::works = false;
  const uint64_t start = Clock::ms;
  open();
  CHECK(Clock::ms - start >= 10000 && Clock::ms - start < 15000);
  CHECK(screen.lastSays("Pas de disque"));
  CHECK(!recorder.ready());
  CHECK(press());
  Serial.out.clear();
  CHECK(!recorder.record("1;nan"));
  EQUAL(Serial.out, S("0;0;1;\n"));  // the console still gets the lines
  EQUAL(recorder.waiting(), 0);
}

TEST(disk_that_answers_after_five_seconds_is_used) {
  Disk::data = START + "120;0;3;61.2\n";
  Disk::muteUntil = Clock::ms + 5000;
  open();
  CHECK(recorder.ready());
  EQUAL(last(), S("3;61.2"));
  CHECK(!screen.said("Pas de disque"));
}

// --- buttons at start ---

TEST(refused_erasing_is_not_followed_by_a_resume) {
  Disk::data = START + "120;0;3;61.2\n";
  buttons.held[1] = true;
  Disk::clearWorks = false;
  Disk::onClear = [] { buttons.held[1] = false; };  // B is released during the erasing
  open();
  CHECK(!recorder.ready());
  EQUAL(last(), S("none"));
  CHECK(screen.lastSays("impossible"));
}

TEST(b_held_at_start_erases_and_waits_for_a) {
  Disk::data = START + "120;0;3;61.2\n";
  buttons.held[1] = true;
  open();
  CHECK(recorder.ready());
  EQUAL(recorder.resumeIn(), 0u);
  EQUAL(Disk::data, START);
}

TEST(a_pressed_before_the_first_update_stops_the_resume) {
  Disk::data = START + "120;0;3;61.2\n";
  open();
  CHECK(!press());
  EQUAL(wait(600), 0);
}

TEST(a_counts_as_soon_as_the_screen_says_reading) {
  Disk::data = START + series(200);
  screen.onShow = [] {
    if (screen.lastSays("Lecture")) buttons.press(SteamiButton::A);
  };
  open();
  EQUAL(recorder.resumeIn(), 30u);
  EQUAL(wait(600), 0);
}

TEST(a_pressed_before_the_reading_does_not_count) {
  Disk::data = START + "120;0;3;61.2\n";
  buttons.isPressed(SteamiButton::A);  // the sketch already called the buttons
  screen.onShow = [] {
    if (screen.lastSays("Démarrage")) buttons.press(SteamiButton::A);
  };
  open();
  EQUAL(wait(30), 1);
}

// --- refused lines ---

TEST(nan_becomes_an_empty_cell) {
  open();
  press();
  CHECK(recorder.record("nan;5"));
  EQUAL(Disk::writes.back(), S("0;0;;5"));
}

TEST(a_line_too_long_is_refused) {
  open();
  press();
  CHECK(!recorder.record(x(120).c_str()));
  EQUAL(recorder.waiting(), 0);
  CHECK(recorder.record((x(89) + ";").c_str()));  // 4 + 90 = 94 bytes
}

TEST(refused_lines_are_written_later_in_order) {
  open();
  press();
  recorder.record("1;0");
  std::vector<std::string> tried;
  Disk::onWrite = [&tried] { tried.push_back(N(recorder.timeS() / 60)); };
  Disk::writesLeft = 0;
  for (int i = 1; i < 16; i++) {
    CHECK(!nextLine("1;" + N(i)));
    EQUAL(recorder.waiting(), min(i, 10));
  }
  EQUAL(join(tried), S("1|2|4|9|14"));  // 1, 2, then 5 periods between two attempts
  CHECK(recorder.ready());
  Disk::writesLeft = -1;
  for (int i = 16; i < 20; i++) EQUAL(nextLine("1;" + N(i)), i == 19);
  EQUAL(recorder.waiting(), 0);
  std::string wanted = START + "0;0;1;0\n\n";
  for (int i = 10; i < 20; i++) wanted += N(60 * i) + ";0;1;" + N(i) + "\n";
  EQUAL(Disk::data, wanted);
  tried.clear();
  Disk::writesLeft = 0;
  nextLine("1;20");
  nextLine("1;21");
  EQUAL(join(tried), S("20|21"));  // the spacing starts again after a success
}

TEST(pause_writes_the_waiting_lines_at_once) {
  open();
  press();
  Disk::writesLeft = 0;
  recorder.record("1;0");
  for (int i = 1; i < 6; i++) nextLine("1;" + N(i));
  Disk::writesLeft = -1;
  CHECK(!press());
  CHECK(!recorder.running());
  EQUAL(recorder.waiting(), 0);
  EQUAL(recorder.lost(), 0u);
  EQUAL(Disk::writes.size(), 7u);
}

TEST(refused_lines_are_tried_again_during_a_pause) {
  open();
  press();
  Disk::writesLeft = 0;
  recorder.record("1;0");
  std::vector<std::string> tried;
  Disk::onWrite = [&tried] { tried.push_back(N(recorder.timeS() / 60)); };
  press();
  EQUAL(wait(900), 0);
  EQUAL(join(tried), S("0|2|7|12"));
  Disk::writesLeft = -1;
  EQUAL(wait(300), 0);
  EQUAL(recorder.waiting(), 0);
  CHECK(press());  // the line missed during the pause is still due
  CHECK(recorder.record("1;1"));
}

TEST(a_lost_line_is_told_on_the_screen) {
  open();
  press();
  Disk::writesLeft = 0;
  recorder.record("1;0");
  for (int i = 1; i < 10; i++) nextLine("1;" + N(i));
  EQUAL(recorder.waiting(), 10);
  CHECK(!screen.said("Écriture refusée"));
  for (int i = 1; i < 3; i++) {
    const uint64_t start = Clock::ms;
    recorder.record("1;1");
    CHECK(Clock::ms - start >= 2000);  // long enough to be read
    EQUAL(recorder.waiting(), 10);
    EQUAL(join(screen.shown.back()), "Relevé|" + N(i) + "|Écriture refusée");
  }
}

// On 128 px (V1a, V1b), "Écriture refusée" is cut on one line.
TEST(a_lost_line_is_told_on_two_lines_on_the_small_screen) {
  screen.size = 128;
  open();
  press();
  Disk::writesLeft = 0;
  recorder.record("1;0");
  for (int i = 1; i < 10; i++) nextLine("1;" + N(i));
  recorder.record("1;1");
  EQUAL(join(screen.shown.back()), S("Relevé|1|Écriture|refusée"));
}

// --- full file ---

static std::string fullPage(const std::string& lost) {
  return "Fichier plein|" + lost + "|Copier le CSV|puis B efface";
}
static std::string nearlyFull(size_t size) {
  std::string data = START;
  while (size - data.size() > 60 + 13) data += "60;0;1;" + x(42) + "\n";
  data += "60;0;1;" + x(size - data.size() - 13 - 8) + "\n120;0;3;61.2\n";
  EQUAL(data.size(), size);
  return data;
}

TEST(full_file_stops_the_record_and_says_so) {
  open(300);
  int written = 0;
  bool due = press();
  while (!recorder.full()) {
    if (due) written += recorder.record("1;60.5");
    delay(1000);
    due = recorder.update();
  }
  EQUAL(std::count(Disk::data.begin(), Disk::data.end(), '\n'), written + 1);
  CHECK(written > 600);
  CHECK(Disk::data.size() > 15900 && Disk::data.size() <= 16000);
  CHECK(!recorder.ready() && !recorder.running());
  EQUAL(recorder.lost(), 1u);
  EQUAL(join(screen.shown.back()), fullPage("1"));
  const std::string before = Disk::data;
  for (int i = 0; i < 3; i++) {  // the message comes back over what the sketch draws
    screen.clear();
    screen.title("Niveau");
    screen.show();
    EQUAL(wait(2), 0);
    EQUAL(join(screen.shown.back()), fullPage("1"));
  }
  CHECK(!press());
  CHECK(!recorder.running());
  EQUAL(wait(3600), 0);
  CHECK(!recorder.record("1;61"));
  EQUAL(Disk::data, before);
  EQUAL(recorder.lost(), 1u);
}

TEST(full_file_during_a_pause_says_so) {
  Disk::data = nearlyFull(15880);
  open();
  wait(30);
  Disk::writesLeft = 0;
  recorder.record(("3;" + x(70)).c_str());
  CHECK(!recorder.full());
  EQUAL(recorder.waiting(), 1);
  CHECK(!press());  // the refused attempt counted in the size: no room is left
  CHECK(recorder.full() && !recorder.ready());
  EQUAL(recorder.waiting(), 0);
  EQUAL(join(screen.shown.back()), fullPage("1"));
}

TEST(full_file_loses_the_waiting_lines_and_counts_them) {
  Disk::data = nearlyFull(15880);
  open();
  wait(30);
  Disk::writesLeft = 0;
  unsigned lines = 0;
  while (!recorder.full()) {
    nextLine("3;" + x(40));
    lines++;
  }
  CHECK(lines > 1);
  EQUAL(recorder.lost(), lines);
  EQUAL(recorder.waiting(), 0);
  EQUAL(join(screen.shown.back()), fullPage(N(lines)));
}

TEST(file_full_at_start_says_so_when_a_goes_on_without_it) {
  Disk::data = nearlyFull(15950);
  screen.onShow = [] {
    if (screen.lastSays("B : effacer")) buttons.press(SteamiButton::A);
  };
  open();
  CHECK(recorder.full() && !recorder.ready());
  EQUAL(recorder.resumeIn(), 0u);
  CHECK(!recorder.update());
  EQUAL(join(screen.shown.back()), fullPage("--"));
  CHECK(!press());
  EQUAL(wait(600), 0);
  EQUAL(Disk::data, nearlyFull(15950));
}

TEST(never_writes_in_the_file_of_another_activity) {
  const std::string old = "temps_s;reprise;temperature_c;humidite_pct\n600;0;21;40\n";
  Disk::data = old;
  screen.onShow = [] {
    if (screen.lastSays("Autre fichier") || screen.lastSays("B : effacer")) {
      buttons.press(SteamiButton::A);
    }
  };
  open();
  CHECK(!recorder.ready());
  EQUAL(last(), S("none"));
  press();
  for (int i = 0; i < 20; i++) {
    recorder.record("1;1");
    wait(60);
  }
  EQUAL(Disk::data, old);
}

// --- a sketch that reads A itself, and the black page ---

TEST(update_with_a_press_does_not_read_a) {
  open();
  recorder.update(true);
  CHECK(recorder.running());
  buttons.press(SteamiButton::A);
  delay(1000);
  recorder.update(false);
  CHECK(recorder.running());
  CHECK(buttons.wasPressed(SteamiButton::A));  // left to the sketch
}

TEST(a_black_page_shows_no_message_and_the_recording_goes_on) {
  open();
  press();
  CHECK(recorder.record("1;60"));
  recorder.setDark(true);
  const size_t pages = screen.shown.size();
  Disk::writesLeft = 0;
  for (int i = 0; i < 12; i++) CHECK(!nextLine("1;61"));  // lines are lost
  CHECK(recorder.lost() > 0);
  Disk::writesLeft = -1;
  while (!nextLine("1;62")) {
  }
  for (int i = 0; i < 1500 && !recorder.full(); i++) nextLine("1;63");
  CHECK(recorder.full());
  wait(10);
  EQUAL(screen.shown.size(), pages);
  recorder.setDark(false);
  wait(3);
  CHECK(screen.lastSays("Fichier plein"));
}
