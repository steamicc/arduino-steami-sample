// Module commun : modifier modules/releve.cpp, puis lancer
// python3 scripts/sync-modules.py (voir modules/README.md).

#include "releve.h"

#include <SteamiBoard.h>
#include <SteamiDaplinkBridge.h>
#include <SteamiDaplinkFlash.h>

namespace {

const uint32_t MESSAGE_MS = 2000;
const uint32_t BRIEF_MS = 500;
const uint32_t PAUSE_MS = 20;
const uint8_t ERASED = 0xFF;
const uint32_t FULL_MARGIN = 100;  // moins d'octets libres au démarrage : fichier déjà plein

// Le pont vers la puce DAPLink, sur le bus I2C interne. Gardé après la première
// réponse : Steami.daplinkBridge() interroge la puce à chaque appel.
//
// La puce fait aussi passer la console : pendant un échange, elle peut perdre des
// caractères de la ligne en cours d'envoi. D'où l'attente de la fin de l'envoi.
SteamiDaplinkBridge* fileBridge() {
  Serial.flush();
  static SteamiDaplinkBridge* bridge = nullptr;
  if (bridge == nullptr) {
    SteamiDaplinkBridge* found = Steami.daplinkBridge();
    // Un DAPLink de 2024 refuse les numéros de secteur sur 2 octets : la lecture
    // qui suit pourrait bloquer le bus. Vérifié ici une fois pour toutes.
    if (found != nullptr && found->hasConfigZone()) {
      bridge = found;
    }
  }
  return bridge;
}

// Ajoute length octets à la fin du fichier. SteamiUsbFile::writeLine() enverrait
// le saut de ligne à part : une commande (environ 150 ms) de plus par écriture.
bool appendToFile(const char* text, size_t length) {
  SteamiDaplinkBridge* bridge = fileBridge();
  if (bridge == nullptr) {
    return false;
  }
  SteamiDaplinkFlash flash(*bridge);
  return flash.write(reinterpret_cast<const uint8_t*>(text), length) == length;
}

// L'effacement dure de 0,4 s à 1 s environ jusqu'à 16 000 octets.
bool clearFile() {
  SteamiDaplinkBridge* bridge = fileBridge();
  if (bridge == nullptr) {
    return false;
  }
  SteamiDaplinkFlash flash(*bridge);
  return flash.clearFlash();
}

bool nameFile(const char* name) {
  SteamiDaplinkBridge* bridge = fileBridge();
  if (bridge == nullptr) {
    return false;
  }
  SteamiDaplinkFlash flash(*bridge);
  return flash.setFilename(name, "CSV");
}

// Place du premier octet effacé d'un secteur ; FILE_SECTOR_BYTES s'il est plein.
size_t endInSector(const uint8_t* sector) {
  size_t i = 0;
  while (i < FILE_SECTOR_BYTES && sector[i] != ERASED) {
    i++;
  }
  return i;
}

// Taille du fichier, par dichotomie sur ses secteurs ; FILE_MAX_BYTES + 1 quand il
// dépasse la limite. Faux sans réponse du disque.
bool findFileSize(uint32_t& size) {
  uint8_t sector[FILE_SECTOR_BYTES];
  const uint16_t last = FILE_MAX_BYTES / FILE_SECTOR_BYTES + 1;
  if (!readFileSector(last, sector)) {
    return false;
  }
  if (endInSector(sector) == FILE_SECTOR_BYTES) {
    size = FILE_MAX_BYTES + 1;
    return true;
  }
  // Le secteur high contient une fin ; ceux d'avant low sont pleins.
  uint16_t low = 0;
  uint16_t high = last;
  while (low < high) {
    const uint16_t middle = (low + high) / 2;
    if (!readFileSector(middle, sector)) {
      return false;
    }
    if (endInSector(sector) < FILE_SECTOR_BYTES) {
      high = middle;
    } else {
      low = middle + 1;
    }
  }
  if (!readFileSector(low, sector)) {
    return false;
  }
  size = low * FILE_SECTOR_BYTES + endInSector(sector);
  return true;
}

bool hasNan(const char* line) {
  while (true) {
    const char* end = strchr(line, ';');
    if (isNanField(line, end != nullptr ? end - line : strlen(line))) {
      return true;
    }
    if (end == nullptr) {
      return false;
    }
    line = end + 1;
  }
}

}  // namespace

// --- Partagé avec suivi.cpp ------------------------------------------------

bool readFileSector(uint16_t number, uint8_t* sector) {
  SteamiDaplinkBridge* bridge = fileBridge();
  if (bridge == nullptr) {
    return false;
  }
  SteamiDaplinkFlash flash(*bridge);
  return flash.readSector(number, sector);
}

bool startsWithHeader(const uint8_t* sector, const char* header) {
  const size_t length = strlen(header);
  if (length >= FILE_SECTOR_BYTES || memcmp(sector, header, length) != 0) {
    return false;
  }
  return sector[length] == '\n' || sector[length] == '\r';
}

bool isNanField(const char* field, size_t length) {
  while (length > 0 && isspace(static_cast<unsigned char>(field[0]))) {
    field++;
    length--;
  }
  while (length > 0 && isspace(static_cast<unsigned char>(field[length - 1]))) {
    length--;
  }
  return length == 3 && strncasecmp(field, "nan", 3) == 0;
}

char* formatNumber(float value, uint8_t decimals, char* text) {
  if (isnan(value)) {
    return strcpy(text, "nan");
  }
  return dtostrf(value, 1, decimals, text);
}

// --- Recorder ----------------------------------------------------------------

bool Recorder::begin(const char* name, const char* header) {
  _ready = false;
  _full = false;
  _opened = false;
  _lead = false;
  _size = 0;
  Serial.println(header);

  uint8_t sector[FILE_SECTOR_BYTES];
  if (!readFileSector(0, sector)) {
    return failure("Pas de disque");
  }
  bool empty = sector[0] == ERASED;
  const bool same = !empty && startsWithHeader(sector, header);

  _buttons.begin();
  bool erase = _buttons.isPressed(SteamiButton::B);
  if (!erase) {
    const char* title = nullptr;
    if (same) {
      if (!findFileSize(_size)) {
        return failure("Pas de disque");
      }
      if (_size > FILE_MAX_BYTES - FULL_MARGIN) {
        title = "Fichier plein";
      }
    } else if (!empty) {
      title = "Autre fichier";
    }
    if (title != nullptr) {
      if (!askErase(title)) {
        _full = same;
        return false;
      }
      erase = true;
    }
  }

  if (erase) {
    message("Relevé", "...", nullptr, "Effacement");
    if (empty) {
      delay(BRIEF_MS);
    } else if (!clearFile()) {
      return failure("Effacement", "impossible");
    }
    empty = true;
    _size = 0;
  }
  if (!nameFile(name)) {
    return failure("Pas de disque");
  }
  if (empty) {
    const size_t length = strlen(header);
    if (length >= BLOCK_BYTES) {
      return failure("En-tête", "trop long");
    }
    memcpy(_block, header, length);
    _block[length] = '\n';
    _size = length + 1;
    if (!appendToFile(_block, _size)) {
      return failure("Pas de disque");
    }
  }
  _lead = !empty;
  _opened = true;
  _ready = true;
  return true;
}

void Recorder::message(const char* title, const char* value, const char* unit, const char* detail1,
                       const char* detail2) {
  if (_dark) {
    return;
  }
  _screen.clear();
  _screen.title(title);
  _screen.value(value, unit);
  _screen.subtitle(detail1, detail2);
  _screen.show();
}

// Montre un échec pendant 2 s ; rend toujours faux.
bool Recorder::failure(const char* detail1, const char* detail2) {
  message("Relevé", "--", nullptr, detail1, detail2);
  delay(MESSAGE_MS);
  return false;
}

// Attend B (effacer : vrai) ou A (continuer sans fichier : faux).
bool Recorder::askErase(const char* title) {
  // Un appui d'avant la question n'y répond pas.
  _buttons.wasPressed(SteamiButton::A);
  _buttons.wasPressed(SteamiButton::B);
  message(title, "?", nullptr, "B : effacer", smallScreen() ? "A : continuer" : "A : sans fichier");
  while (true) {
    if (_buttons.wasPressed(SteamiButton::B)) {
      return true;
    }
    if (_buttons.wasPressed(SteamiButton::A)) {
      return false;
    }
    delay(PAUSE_MS);
  }
}

bool Recorder::record(const char* line) {
  if (hasNan(line)) {
    return false;
  }
  Serial.println(line);
  const size_t length = strlen(line);
  if (!_ready || length + 2 > BLOCK_BYTES) {
    return false;
  }
  size_t bytes = 0;
  if (_lead) {
    _block[bytes++] = '\n';
  }
  memcpy(_block + bytes, line, length);
  bytes += length;
  _block[bytes++] = '\n';
  if (!fits(bytes)) {
    stopFull();
    return false;
  }
  _size += bytes;  // une écriture refusée compte aussi
  if (!appendToFile(_block, bytes)) {
    _ready = false;
    return false;
  }
  _lead = false;
  return true;
}

void Recorder::stopFull() {
  _ready = false;
  _full = true;
  message("Fichier plein", "--", nullptr, "Copier le CSV", "puis B efface");
}

bool Recorder::retry() {
  if (_ready) {
    return true;
  }
  if (_full || !_opened) {
    return false;
  }
  _ready = true;
  _lead = true;  // la ligne refusée a pu être écrite en partie
  return true;
}

void Recorder::stop() {
  _ready = false;
  _opened = false;
}

void Recorder::showProgress(int done, int total) {
  char percent[8];
  snprintf(percent, sizeof(percent), "%d %%",
           static_cast<int>(static_cast<int64_t>(done) * 100 / total));
  message("Relevé", percent, nullptr, smallScreen() ? "Écriture..." : "Enregistrement");
}

// Écrit le bloc, après avoir montré l'avancement ; rend le nombre de lignes écrites.
int Recorder::flushBlock(size_t bytes, int count, int done, int total) {
  if (!fits(bytes)) {
    stopFull();
    return 0;
  }
  showProgress(done, total);
  _size += bytes;  // une écriture refusée compte aussi
  if (!appendToFile(_block, bytes)) {
    _ready = false;
    message("Relevé", "--", nullptr, "Écriture", "impossible");
    return 0;
  }
  _lead = false;
  return count;
}

int Recorder::recordAll(int total, RowWriter writeRow) {
  int written = 0;
  size_t bytes = 0;  // octets du bloc, sauts de ligne compris
  int count = 0;     // lignes du bloc
  size_t cap = BLOCK_BYTES;
  int start = 0;  // lignes déjà traitées quand le bloc a commencé
  char row[ROW_BYTES];
  for (int i = 0; i < total; i++) {
    row[0] = '\0';
    writeRow(i, row, sizeof(row));
    const size_t length = strlen(row);
    // Tampon plein : la fin de la ligne a sans doute été coupée par snprintf().
    if (length >= sizeof(row) - 1) {
      Serial.println("Ligne trop longue");
      continue;
    }
    if (hasNan(row)) {
      continue;
    }
    Serial.println(row);
    if (!_ready) {
      continue;
    }
    if (count > 0 && bytes + length + 1 > cap) {
      written += flushBlock(bytes, count, start, total);
      count = 0;
      if (!_ready) {
        continue;
      }
    }
    if (count == 0) {
      start = i;
      bytes = 0;
      if (_lead) {
        _block[bytes++] = '\n';
      }
      cap = min<size_t>(BLOCK_BYTES, FILE_MAX_BYTES - _size);  // ne pas dépasser la limite
    }
    memcpy(_block + bytes, row, length);
    bytes += length;
    _block[bytes++] = '\n';
    count++;
  }
  if (count > 0 && _ready) {
    written += flushBlock(bytes, count, start, total);
    if (_ready) {
      showProgress(total, total);
    }
  }
  return written;
}
