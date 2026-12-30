// Module commun : modifier modules/suivi.cpp, puis lancer
// python3 scripts/sync-modules.py (voir modules/README.md).

#include "suivi.h"

namespace {

const uint16_t SECTORS = 32752;  // secteurs de 256 octets du fichier
const uint32_t DISK_MS = 10000;
const uint32_t DISK_PAUSE_MS = 500;
const int TRIES = 6;  // essais d'ouverture, puis de recherche (10 s chacun si disque muet)
const uint32_t RESUME_MS = 30000;
const uint32_t MESSAGE_MS = 2000;
const uint8_t SKIPS[] = {0, 1, 4};  // périodes sans essai après 1, 2, puis 3 refus et plus
const uint8_t ERASED = 0xFF;

// Lit un secteur ; essaie pendant 10 s.
bool readSectorPatiently(uint16_t number, uint8_t* sector) {
  const uint32_t start = millis();
  while (millis() - start < DISK_MS) {
    if (readFileSector(number, sector)) {
      return true;
    }
    delay(DISK_PAUSE_MS);
  }
  return false;
}

int countColumns(const char* text, size_t length) {
  int columns = 1;
  for (size_t i = 0; i < length; i++) {
    if (text[i] == ';') {
      columns++;
    }
  }
  return columns;
}

// Cherche, de la fin vers le début, une ligne de columns colonnes dans text, dont
// la dernière ligne finit à end (juste après son saut de ligne). S'arrête avant
// la toute première, peut-être commencée dans le secteur précédent (ou en-tête du
// fichier). Rend la fin de cette première ligne, ou 0 si line est remplie.
size_t searchBackwards(const char* text, size_t end, int columns, bool skipLast, char* line) {
  while (true) {
    size_t start = end - 1;
    while (start > 0 && text[start - 1] != '\n') {
      start--;
    }
    if (start == 0) {
      return end;
    }
    size_t length = end - 1 - start;
    if (length > 0 && text[start + length - 1] == '\r') {
      length--;
    }
    if (!skipLast && length > 0 && length < LONG_ROW_BYTES &&
        countColumns(text + start, length) == columns) {
      memcpy(line, text + start, length);
      line[length] = '\0';
      return 0;
    }
    skipLast = false;
    end = start;
  }
}

}  // namespace

LastLine findLastLine(const char* header, char* line) {
  // Un secteur, suivi de la fin d'une ligne commencée dedans.
  uint8_t window[FILE_SECTOR_BYTES + LONG_ROW_BYTES];
  if (!readSectorPatiently(0, window)) {
    return LastLine::NO_DISK;
  }
  if (!startsWithHeader(window, header)) {
    return LastLine::NONE;
  }
  // Dichotomie : le premier secteur vide (inutile si le fichier finit dans le
  // secteur 0).
  uint16_t low = 1;
  uint16_t high = memchr(window, ERASED, FILE_SECTOR_BYTES) != nullptr ? 1 : SECTORS;
  while (low < high) {
    const uint16_t middle = low + (high - low) / 2;
    if (!readSectorPatiently(middle, window)) {
      return LastLine::NO_DISK;
    }
    if (window[0] == ERASED) {
      high = middle;
    } else {
      low = middle + 1;
    }
  }
  // Du dernier secteur vers le premier, la dernière ligne finie qui a toutes ses
  // colonnes.
  const int columns = countColumns(header, strlen(header));
  char tail[LONG_ROW_BYTES];  // fin de la ligne commencée dans le secteur précédent
  size_t tailLength = 0;
  bool tooLong = false;  // cette ligne est trop longue pour être la nôtre
  while (low > 0) {
    low--;
    if (!readSectorPatiently(low, window)) {
      return LastLine::NO_DISK;
    }
    const void* erased = memchr(window, ERASED, FILE_SECTOR_BYTES);
    size_t length =
        erased != nullptr ? static_cast<const uint8_t*>(erased) - window : FILE_SECTOR_BYTES;
    memcpy(window + length, tail, tailLength);
    length += tailLength;
    const char* text = reinterpret_cast<const char*>(window);
    while (length > 0 && text[length - 1] != '\n') {
      length--;  // sans saut de ligne : ligne coupée
    }
    if (length == 0) {
      tailLength = 0;
      tooLong = false;
      continue;
    }
    const size_t firstEnd = searchBackwards(text, length, columns, tooLong, line);
    if (firstEnd == 0) {
      return LastLine::FOUND;
    }
    tooLong = firstEnd > LONG_ROW_BYTES;
    tailLength = tooLong ? 1 : firstEnd;
    memcpy(tail, text + firstEnd - tailLength, tailLength);
  }
  return LastLine::NONE;
}

void LongRecorder::begin(const char* name, const char* header, uint32_t periodS) {
  _recorder.message("Relevé", "...", nullptr, "Démarrage");
  _buttons.begin();
  open(name, header);
  _ready = _recorder.ready();
  // A compte à partir d'ici : oublier les appuis d'avant.
  _buttons.wasPressed(SteamiButton::A);
  _buttons.wasPressed(SteamiButton::B);
  bool found = false;
  if (_ready) {
    _recorder.message("Relevé", "...", nullptr, "Lecture", "du fichier");
    found = search(header);
  }
  _running = false;
  _started = false;
  _ms = 0;
  _restart = 0;
  _resumeMs = 0;
  _last = nullptr;
  if (found) {
    char* next = nullptr;
    _ms = (static_cast<int64_t>(strtoul(_lastLine, &next, 10)) + 1) * 1000;
    _restart = strtoul(next + 1, &next, 10) + 1;
    _last = *next == ';' ? next + 1 : next;
    _resumeMs = RESUME_MS;
  }
  _periodMs = periodS * 1000;
  _due = _ms;
  _retryMs = 0;
  _first = 0;
  _waiting = 0;
  _lost = 0;
  _refusals = 0;
  _skip = 0;
  _told = false;
  _millis = millis();
}

// Recorder abandonne à la première lecture en erreur : recommencer si le fichier
// est le bon.
void LongRecorder::open(const char* name, const char* header) {
  uint8_t sector[FILE_SECTOR_BYTES];
  bool same = false;
  for (int i = 0; i < TRIES; i++) {
    if (readSectorPatiently(0, sector)) {  // attend le disque
      same = startsWithHeader(sector, header);
    } else if (same) {
      continue;
    }
    // B demande l'effacement : s'il échoue, ne pas reprendre l'ancien fichier.
    const bool erase = _buttons.isPressed(SteamiButton::B);
    if (_recorder.begin(name, header) || _recorder.full() || erase || !same) {
      return;
    }
  }
  _recorder.message("Relevé", "--", nullptr, "Pas de disque");
}

// La dernière ligne du fichier. Disque muet : sans elle, temps_s serait faux, ne
// rien écrire.
bool LongRecorder::search(const char* header) {
  for (int i = 0; i < TRIES; i++) {
    const LastLine result = findLastLine(header, _lastLine);
    if (result != LastLine::NO_DISK) {
      return result == LastLine::FOUND;
    }
  }
  _recorder.stop();
  _ready = false;
  _recorder.message("Relevé", "--", nullptr, "Pas de disque");
  delay(MESSAGE_MS);
  return false;
}

void LongRecorder::showLost(const char* title, const char* detail1, const char* detail2) {
  if (_lost == 0) {
    _recorder.message(title, "--", nullptr, detail1, detail2);
    return;
  }
  char number[12];
  snprintf(number, sizeof(number), "%lu", static_cast<unsigned long>(_lost));
  _recorder.message(title, number, _lost > 1 ? "lignes perdues" : "ligne perdue", detail1,
                    detail2);
}

bool LongRecorder::update() {
  // Fichier plein : A n'est pas lu, il reste au croquis.
  return update(!full() && _buttons.wasPressed(SteamiButton::A));
}

bool LongRecorder::update(bool pressed) {
  const uint32_t now = millis();
  if (full()) {
    // Redessiné sans fin : le croquis a pu dessiner par-dessus.
    if (!_told || now - _toldMs >= MESSAGE_MS) {
      _told = true;
      _toldMs = now;
      showLost("Fichier plein", "Copier le CSV", "puis B efface");
    }
    return false;
  }
  // La soustraction reste juste quand millis() revient à 0.
  const uint32_t step = now - _millis;
  _millis = now;
  if (_started) {
    _ms += step;
  }
  if (_resumeMs > 0) {
    _resumeMs = pressed || step >= _resumeMs ? 0 : _resumeMs - step;
    _running = !pressed && _resumeMs == 0;
  } else if (pressed) {
    _running = !_running;
    _skip = 0;  // essai immédiat : la carte est peut-être bientôt débranchée
    _retryMs = _ms;
  }
  if (!_running) {
    if (_waiting > 0 && _ms >= _retryMs) {
      _retryMs = _ms + _periodMs;
      writeWaiting();
    }
    return false;
  }
  _started = true;
  const int64_t late = _ms - _due;
  if (late < 0) {
    return false;
  }
  _due += (late / _periodMs + 1) * _periodMs;  // échéances manquées sautées
  return true;
}

void LongRecorder::restartPeriod() {
  if (_started) {
    _due = _ms + _periodMs;
  }
}

bool LongRecorder::record(const char* values) {
  char line[LONG_ROW_BYTES];
  size_t used = snprintf(line, sizeof(line), "%lu;%lu", static_cast<unsigned long>(timeS()),
                         static_cast<unsigned long>(_restart));
  // Recopie les valeurs une par une : « nan » donne une case vide.
  const char* field = values;
  while (field != nullptr) {
    const char* end = strchr(field, ';');
    size_t length = end != nullptr ? end - field : strlen(field);
    if (isNanField(field, length)) {
      length = 0;
    }
    if (used + 1 + length >= sizeof(line)) {
      Serial.println("Ligne trop longue");
      return false;
    }
    line[used++] = ';';
    memcpy(line + used, field, length);
    used += length;
    field = end != nullptr ? end + 1 : nullptr;
  }
  line[used] = '\0';

  if (!_ready) {
    return _recorder.record(line);  // console seulement
  }
  const bool lose = _waiting == WAITING_MAX;
  if (lose) {
    dropOldest();
    _lost++;
  }
  strcpy(_lines[(_first + _waiting) % WAITING_MAX], line);
  _waiting++;
  if (lose) {
    if (_recorder.smallScreen()) {
      showLost("Relevé", "Écriture", "refusée");
    } else {
      showLost("Relevé", "Écriture refusée");
    }
    delay(MESSAGE_MS);
  }
  return writeWaiting();
}

void LongRecorder::dropOldest() {
  _first = (_first + 1) % WAITING_MAX;
  _waiting--;
}

// Écrit les lignes en attente, sauf pendant les périodes sans essai. Vrai si tout
// est écrit.
bool LongRecorder::writeWaiting() {
  if (_skip > 0) {
    _skip--;
    return false;
  }
  _recorder.retry();
  while (_waiting > 0) {
    if (!_recorder.record(_lines[_first])) {
      if (full()) {
        _lost += _waiting;
        _waiting = 0;
        _ready = false;
        _running = false;
        showLost("Fichier plein", "Copier le CSV", "puis B efface");
        return false;
      }
      _skip = SKIPS[_refusals];
      if (_refusals < 2) {
        _refusals++;
      }
      return false;
    }
    dropOldest();
  }
  _refusals = 0;
  return true;
}
