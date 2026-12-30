// Enregistre des mesures dans le fichier CSV du disque USB de la carte et sur
// la console série. Jumeau de modules/releve.py de micropython-steami-sample :
// mêmes fichiers, mêmes messages, mêmes limites.
//
// Module commun : la version de référence est dans modules/, chaque croquis en
// garde une copie (voir modules/README.md).
//
//   SteamiScreen ecran;
//   SteamiButtons boutons;
//   Recorder releve(ecran, boutons);
//
//   // dans setup(), après ecran.begin()
//   releve.begin("REACTION", "essai;temps_ms");
//   releve.record("1;312");
//
// La puce DAPLink de la carte ne garde QU'UN SEUL fichier utilisateur, partagé
// par tous les programmes : begin() le nomme <name>.CSV. Il lit d'abord le
// début du fichier :
// - vide : il écrit l'en-tête ;
// - même en-tête : les lignes s'ajoutent à la suite, même après un
//   redémarrage. La première écriture commence par un saut de ligne : une ligne
//   vide sépare donc les séries de deux démarrages, et une ligne coupée par une
//   panne de courant est terminée ;
// - fichier d'une autre activité : l'écran dit « Autre fichier ». B l'efface et
//   crée le nouveau, A continue sans fichier (console seulement) ;
// - B tenu pendant le démarrage, JUSQU'AU MESSAGE « Effacement » : le fichier
//   est effacé tout de suite.
//
// Taille limitée à 16 000 octets, tous démarrages cumulés : l'écriture ralentit
// avec la taille du fichier sur les anciennes versions du DAPLink. Une écriture
// qui dépasserait n'est pas envoyée, et l'écran garde « Fichier plein ».
//
// Écarts avec le module MicroPython :
// - begin() fait ce que faisait le constructeur (un objet global est construit
//   avant l'initialisation de la carte) ;
// - les boutons sont ceux du croquis, au lieu d'un objet créé en plus ;
// - une ligne est un texte déjà mis en forme, au lieu d'une suite de valeurs ;
// - recordAll() demande chaque ligne à une fonction, au lieu d'un générateur, et
//   refuse les lignes de plus de 118 octets.

#ifndef RELEVE_H
#define RELEVE_H

#include <Arduino.h>
#include <SteamiButtons.h>
#include <SteamiScreen.h>

const uint32_t FILE_MAX_BYTES = 16000;  // tous démarrages cumulés
const size_t FILE_SECTOR_BYTES = 256;
const size_t BLOCK_BYTES = 240;  // une écriture, sauts de ligne compris
const size_t ROW_BYTES = 120;    // tampon d'une ligne de recordAll() ; plein, la ligne est refusée

// Écrit la ligne numéro index d'une série dans row (size octets au plus, zéro
// final compris), sans saut de ligne.
typedef void (*RowWriter)(int index, char* row, size_t size);

// Un fichier <name>.CSV sur le disque USB, plus la console série.
class Recorder {
 public:
  // Ne touche à aucun composant : tout se passe dans begin().
  Recorder(SteamiScreen& screen, SteamiButtons& buttons) : _screen(screen), _buttons(buttons) {}

  // Ouvre le fichier et rend ready(). Peut attendre une réponse sur A ou B.
  // header doit rester en mémoire (un texte entre guillemets convient).
  bool begin(const char* name, const char* header);

  // Le fichier est ouvert. Devient faux dès qu'une écriture échoue : les lignes
  // suivantes vont seulement sur la console, sauf après retry().
  bool ready() const { return _ready; }

  // Le fichier est plein : plus rien ne s'écrit jusqu'au redémarrage avec B.
  bool full() const { return _full; }

  // Écrit une ligne (238 octets au plus) dans le fichier et sur la console. Rend
  // faux si une valeur est « nan » (rien n'est alors écrit ni affiché), si la
  // ligne est trop longue ou si l'écriture échoue.
  bool record(const char* line);

  // Écrit une série gardée en mémoire : total lignes, demandées une par une à
  // writeRow, en blocs de 240 octets au plus, avec l'avancement en % à l'écran.
  // Rend le nombre de lignes écrites : LA SÉRIE EST COMPLÈTE S'IL VAUT total.
  // Une ligne qui contient « nan » est sautée. Une ligne de plus de 118 octets,
  // qui serait coupée, est refusée : elle n'est ni écrite ni comptée, et la
  // console dit « Ligne trop longue ». Après un échec, l'écran dit « Écriture
  // impossible » et la suite va seulement sur la console.
  int recordAll(int total, RowWriter writeRow);

  // Autorise un nouvel essai après une écriture refusée, et rend ready(). N'écrit
  // rien. Rend faux si le fichier est plein ou si begin() ne l'a pas ouvert : on
  // n'écrit jamais dans le fichier d'une autre activité.
  bool retry();

  // Arrête l'enregistrement jusqu'au redémarrage (console seulement).
  void stop();

  // Page noire : aucun message ne s'affiche plus, jusqu'à setDark(false). Pour un
  // relevé de nuit, où une panne ne doit pas éclairer la pièce. La page elle-même
  // est effacée et redessinée par le croquis.
  void setDark(bool dark) { _dark = dark; }

  // Écran de 128 px (V1a, V1b) : le titre et la dernière ligne y sont coupés après 13
  // caractères.
  bool smallScreen() { return _screen.width() < 200; }

  // Montre un message, sauf si la page est noire : titre, valeur (unité facultative),
  // deux détails au plus.
  void message(const char* title, const char* value, const char* unit, const char* detail1,
               const char* detail2 = nullptr);

  // Taille du fichier en octets, écritures refusées comprises.
  uint32_t size() const { return _size; }

 private:
  bool failure(const char* detail1, const char* detail2 = nullptr);
  bool askErase(const char* title);
  bool fits(size_t bytes) const { return _size + bytes <= FILE_MAX_BYTES; }
  void stopFull();
  void showProgress(int done, int total);
  int flushBlock(size_t bytes, int count, int done, int total);

  SteamiScreen& _screen;
  SteamiButtons& _buttons;
  bool _ready = false;
  bool _full = false;
  bool _opened = false;  // begin() a ouvert le fichier de cette activité
  bool _dark = false;    // page noire : aucun message
  bool _lead = false;    // la prochaine écriture commence par un saut de ligne
  uint32_t _size = 0;
  char _block[BLOCK_BYTES + 1];
};

// Met value en forme avec decimals décimales, ou « nan » sans mesure, et rend
// text (16 octets au moins). À utiliser au lieu de dtostrf(), qui écrit « 0.0 »
// pour NAN : une panne passerait pour une mesure.
char* formatNumber(float value, uint8_t decimals, char* text);

// --- Partagé avec suivi.cpp ----------------------------------------------

// Lit un secteur de 256 octets du fichier (0xFF après la fin). Faux sans réponse.
bool readFileSector(uint16_t number, uint8_t* sector);

// Le début du fichier est-il cet en-tête, suivi d'une fin de ligne ?
bool startsWithHeader(const uint8_t* sector, const char* header);

// Vrai si le champ de length caractères est « nan » (espaces et casse ignorés).
bool isNanField(const char* field, size_t length);

#endif
