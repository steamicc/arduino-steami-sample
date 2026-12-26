// Relevés de plusieurs heures ou plusieurs jours : rythme, pause, reprise après
// une coupure de courant. Jumeau de modules/suivi.py de
// micropython-steami-sample ; s'appuie sur releve.h.
//
// Module commun : la version de référence est dans modules/, chaque croquis en
// garde une copie, avec celle de releve (voir modules/README.md).
//
//   SteamiScreen ecran;
//   SteamiButtons boutons;
//   LongRecorder suivi(ecran, boutons);
//
//   void setup() {
//     Serial.begin(115200);
//     ecran.begin();
//     suivi.begin("BRUIT", "temps_s;reprise;lieu;niveau_db", 60);
//   }
//   void loop() {
//     if (suivi.update()) {
//       suivi.record("1;60.5");
//     }
//     if (suivi.full()) {
//       return;  // ne rien dessiner : l'écran garde « Fichier plein »
//     }
//   }
//
// Le fichier commence par deux colonnes communes : temps_s (secondes depuis le
// départ, pauses comprises, durée des coupures non comprise) et reprise (0, puis
// 1 de plus à chaque redémarrage). L'en-tête donné à begin() les contient : c'est
// la première ligne du fichier, en entier.

#ifndef SUIVI_H
#define SUIVI_H

#include <Arduino.h>
#include <SteamiButtons.h>
#include <SteamiScreen.h>

#include "releve.h"

const int WAITING_MAX = 10;        // lignes en attente d'écriture
const size_t LONG_ROW_BYTES = 96;  // une ligne, colonnes communes et zéro final compris

enum class LastLine : uint8_t { FOUND, NONE, NO_DISK };

// Cherche la dernière ligne complète du fichier, avec toutes ses colonnes, et la
// copie dans line (LONG_ROW_BYTES octets). NONE : pas de ligne, ou fichier d'une
// autre activité. header est la première ligne du fichier, en entier.
LastLine findLastLine(const char* header, char* line);

// Dit quand écrire une ligne, et l'écrit dans <name>.CSV.
class LongRecorder {
 public:
  // Ne touche à aucun composant : tout se passe dans begin().
  LongRecorder(SteamiScreen& screen, SteamiButtons& buttons)
      : _buttons(buttons), _recorder(screen, buttons) {}

  // Ouvre le fichier et cherche où le relevé s'était arrêté. Dure quelques
  // secondes, une minute au plus si le disque ne répond pas. header doit rester en
  // mémoire (un texte entre guillemets convient) et commencer par temps_s;reprise;
  void begin(const char* name, const char* header, uint32_t periodS = 60);

  // À appeler à chaque tour de loop() : traite le bouton A et le temps. Vrai quand
  // une ligne est à écrire. Les échéances manquées sont sautées.
  bool update();

  // De même, pour un croquis qui lit A lui-même : pressed dit si A vient d'être
  // appuyé. Lire A deux fois par tour laisserait passer ici des appuis destinés au
  // croquis.
  bool update(bool pressed);

  // Écrit temps_s;reprise;values. Une valeur « nan » donne une case vide. Vrai si
  // tout est écrit. Une ligne refusée attend, avec les suivantes (10 au plus : la
  // plus ancienne est alors perdue, et l'écran le dit pendant 2 s) ; nouvel essai
  // après 1, 2, puis 5 périodes, et dès le passage en pause.
  bool record(const char* values);

  // Repart pour une période entière, sans écrire. Sans effet avant le premier départ.
  void restartPeriod();

  // Page noire : aucun message ne s'affiche jusqu'à setDark(false), et le relevé
  // continue. Pour un relevé de nuit ; le croquis efface et redessine la page.
  void setDark(bool dark) { _recorder.setDark(dark); }

  // Le fichier est ouvert ; faux, rien ne s'enregistre et l'écran doit le dire.
  bool ready() const { return _ready; }
  // Fichier plein : le relevé est fini, update() redessine « Fichier plein ».
  bool full() const { return _recorder.full(); }
  bool running() const { return _running; }
  // Les valeurs de la dernière ligne du fichier au démarrage, sans les colonnes
  // communes (« 3;61.2 »), ou nullptr.
  const char* last() const { return _last; }
  int waiting() const { return _waiting; }  // lignes en attente d'écriture
  uint32_t lost() const { return _lost; }   // lignes qui ne seront jamais écrites
  uint32_t timeS() const { return _ms / 1000; }
  // Secondes avant la reprise automatique ; 0 sans décompte.
  uint32_t resumeIn() const { return (_resumeMs + 999) / 1000; }

 private:
  void open(const char* name, const char* header);
  bool search(const char* header);
  bool writeWaiting();
  void dropOldest();
  void showLost(const char* title, const char* detail1, const char* detail2 = nullptr);

  SteamiButtons& _buttons;
  Recorder _recorder;
  bool _ready = false;
  bool _running = false;
  bool _started = false;
  // Sur 64 bits : la durée totale, reprises comprises, peut dépasser les 49 jours
  // où millis() revient à 0.
  int64_t _ms = 0;
  int64_t _due = 0;
  int64_t _retryMs = 0;  // prochain essai pendant une pause
  uint32_t _periodMs = 60000;
  uint32_t _resumeMs = 0;
  uint32_t _restart = 0;
  uint32_t _millis = 0;  // millis() du dernier update()
  uint32_t _toldMs = 0;  // millis() du dernier message « Fichier plein »
  bool _told = false;
  char _lines[WAITING_MAX][LONG_ROW_BYTES];  // file d'attente circulaire
  int _first = 0;
  int _waiting = 0;
  uint32_t _lost = 0;
  uint8_t _refusals = 0;
  uint8_t _skip = 0;  // périodes à passer sans essai
  char _lastLine[LONG_ROW_BYTES];
  const char* _last = nullptr;
};

#endif
