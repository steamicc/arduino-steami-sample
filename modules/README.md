# Common modules

This folder holds the **reference copy** of the files shared by several sketches. An Arduino sketch
compiles its own folder only, so each sketch that needs a module holds **its own copy**, next to its
`.ino`.

The rule:

- Edit a module **here only**, never in a sketch.
- Run `python3 scripts/sync-modules.py` to copy it into every sketch that already holds a file of
  the same name.
- `scripts/tests/test_sync_modules.py`, run by the CI, fails when a copy differs from the reference,
  or when a sketch holds a `.h` without its `.cpp`.

To use a module in a new sketch, copy its two files next to the `.ino`.

The modules are the twins of the ones of
[micropython-steami-sample](https://github.com/steamicc/micropython-steami-sample/tree/main/modules):
same files, same messages, same limits. `scripts/tests/test_modules_natifs.py` compiles them with
g++, on a fake disk and a fake clock, and runs the tests of `scripts/tests/natifs/`. Four whole
sketches of `exao/` are tested in the same way: `chambre-nuit`, `agitation-nuit`, `station-meteo`
and `assechement-sol`.

## `releve`: `Recorder`

Records the measures of the ExAO activities (`examples/exao/`): each line goes to `<name>.CSV` on the
USB disk of the board (`;` separator) and to the serial console.

```cpp
SteamiScreen ecran;
SteamiButtons boutons;
Recorder releve(ecran, boutons);

void setup() {
  Serial.begin(115200);
  ecran.begin();
  releve.begin("REACTION", "essai;temps_ms");
}
```

The DAPLink chip keeps **one user file only**, shared by every program. `begin(name, header)` reads
its start:

- empty: it writes the header;
- same header: the lines are appended, even after a restart, after an empty line;
- another file: the screen says « Autre fichier »; B erases it and creates the new one, A goes on
  without a file (console only) and leaves the old file intact;
- B held at start-up, **until the message « Effacement »**: the file is erased at once.

**The file is limited to 16,000 bytes**, all start-ups together. A write that would go over it is not
sent, and the screen keeps « Fichier plein ». A file with less than 100 bytes free at start-up gives
the same choice as « Autre fichier ».

- `ready()`: the file is open. `false` without a disk and after any failed write: the next lines are
  only printed. `full()`: the file is full, until a restart with B.
- `record(line)`: writes one line, already formatted (238 bytes at most). `false`, nothing written,
  if a value is `nan`.
- `recordAll(total, writeRow)`: writes a series kept in memory. `writeRow(index, row, size)` formats
  each row, **118 bytes at most**; they are sent in blocks of at most 240 bytes, with the percentage
  on the screen. Returns the number of rows written: **the series is complete when it is equal to
  `total`**. A row with `nan` is skipped. A longer row, which would be cut, is refused: not written,
  not counted, and the console says « Ligne trop longue ».
- `retry()`: after a refused write, allows a new attempt and returns `ready()`. Never opens the file
  of another activity.
- `message(title, value, unit, detail1, detail2)`: shows a message, as those of the module.
- `setDark(true)`: black page, for a recording made at night: no message is shown until
  `setDark(false)`. The sketch clears and draws the page itself.
- `formatNumber(value, decimals, text)`: use it instead of `dtostrf()`, which writes `0.0` for `NAN`:
  a missing measure would look like a real one.

```cpp
void ecrireLigne(int i, char* ligne, size_t taille) {
  snprintf(ligne, taille, "%lu;%d", temps[i], distances[i]);
}

releve.retry();  // after a refused write: one new attempt for each series
bool complete = releve.recordAll(nombre, ecrireLigne) == nombre;
```

## `suivi`: `LongRecorder`

Paces the recordings that last hours or days, on top of `releve`: copy **the four files**. The first
two columns of the header are always `temps_s` (seconds since the start, pauses included, power cuts
not included) and `reprise` (0, then one more after each restart). The example at the top of
`suivi.h` shows the loop.

- Empty file: A starts, and the first line is due at once. A then pauses and goes on.
- File that already holds lines (restart, power cut): the recording goes on alone after 30 s, from
  the time of the last complete line plus 1 s. A during these 30 s stops the countdown.
- Disk that does not answer: tried for 10 s, then « Pas de disque ». If a read fails later, while the
  file of this activity is opened, each step is tried 6 times (about 1 min): a line written without
  the last one would have a wrong time.

Methods: `begin(name, header, periodS)`, `update()` (`true` when a line is due), `record(values)`
(`nan` gives an empty cell), `restartPeriod()`, `ready()`, `full()`, `running()`, `last()` (the
values of the last line of the file at start-up, or `nullptr`), `waiting()` (lines not written yet:
wait for 0 before unplugging the board), `lost()`, `timeS()`, `resumeIn()`. A refused line waits in
memory (10 at most) and is tried again after 1, 2, then 5 periods, and at once on a pause. A line may
be written twice: `temps_s` tells.

Black page, for a recording made at night: `setDark(true)` hides every message, the recording
goes on, and `setDark(false)` shows them again. If a press on A must only light the page, the
sketch reads A itself, **once a turn**, and gives it to `update(pressed)`: with a second reading
in `update()`, a press made between the two would sometimes pause the recording.

```cpp
void loop() {
  bool pause = boutons.wasPressed(SteamiButton::A);
  if (noir && pause) {
    noir = false;
    suivi.setDark(false);
    pause = false;
  }
  if (suivi.update(pause)) {
    suivi.record("1;60.5");
  }
}
```
