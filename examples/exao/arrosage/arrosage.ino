// ExAO : arroser une plante sans la noyer, avec une régulation tout ou rien.
//
// D'après la fiche Automatiser l'arrosage d'une plante du projet The Dexter Lab
// (Wiki@LAB), CC BY-SA 4.0.
//
// Le module Moisture Sensor mesure l'humidité du sol toutes les 2 secondes. Après 5
// mesures de suite sous le seuil bas, le module Relay met la pompe en marche 3 secondes :
// c'est une dose. Le programme attend 10 minutes que l'eau se répartisse, puis juge à
// nouveau. Il s'arrête d'arroser au seuil haut et ne recommence que sous le seuil bas.
//
// A démarre la régulation, A la met en pause et arrête aussitôt la pompe. En pause
// seulement, la croix déplace les deux seuils : haut et bas de 1 point, droite et gauche
// de 5 (jusqu'au redémarrage).
//
// Le « % » est une échelle du capteur, de sec (0) à mouillé (100), et non une teneur en
// eau. Les réglages au début du programme sont des valeurs de départ, non essayées. Pour
// les choisir : noter la valeur en terre sèche, verser une dose, chronométrer jusqu'à ce
// que la valeur se stabilise (ATTENTE_S), noter la hausse (REMONTEE : entre les variations
// d'une terre au repos et cette hausse).
//
// La pompe s'arrête, et l'écran le dit :
// - « Capteur absent » : aucune dose, reprise seule au rebranchement ;
// - « Vérifier l'eau » : 3 doses sans que l'humidité monte de 2 points. Réservoir vide,
//   tuyau débranché ou sonde sortie du pot : tout vérifier, puis appuyer sur A ;
// - « Limite 24 h » : 12 doses en 24 heures ; la suite attend. Un redémarrage remet ce
//   compte à zéro.
// Le programme ouvre le relais au démarrage, en pause et à chaque mesure hors d'une dose.
//
// ATTENTION. Ne jamais laisser la pompe en service sans surveillance. Si le câble du
// relais se débranche, ou si la carte se bloque, s'éteint ou redémarre pendant une dose,
// il peut rester fermé et la pompe vider le réservoir. « Pompe à couper » : le relais ne
// confirme pas qu'il est ouvert ; couper tout de suite l'alimentation de la pompe. Y
// prévoir un interrupteur, prendre un réservoir dont toute l'eau peut couler sans dégât,
// et poser le pot dans un bac.
//
// Si le programme se bloque, le chien de garde du microcontrôleur redémarre la carte (en
// 5 secondes environ pendant une dose, 30 sinon), et le démarrage ouvre le relais, s'il
// répond. La régulation reste alors en pause. Ce secours ne remplace pas la surveillance.
//
// Avant de téléverser un autre programme, d'appuyer sur Reset ou de débrancher la carte :
// A (pause), et vérifier que la pompe est arrêtée. Un autre programme n'ouvre pas le
// relais.
//
// Eau et électricité : poser la carte, les modules et l'alimentation de la pompe au-dessus
// du réservoir et loin de lui ; garder au sec l'électronique de la sonde. Placer la sortie
// du tuyau plus haut que l'eau du réservoir, sinon l'eau peut couler pompe arrêtée.
//
// Matériel : modules Moisture Sensor (Climate Action Kit), Relay et Power avec son chargeur
// (kit B de KittenBot) ; petite pompe de 5 V avec une diode de roue libre et sa propre
// alimentation, nettement sous 1 A (maximum du contact) même au démarrage. Le contact coupe
// un des fils de la pompe ; vérifier qu'il est ouvert au repos : le module annonce son état
// sans le garantir. Jamais le secteur. Ne brancher sur la carte ni la pompe, ni la Breakout
// Board du Climate Action Kit.
//
// Une ligne par minute (PERIODE_S) et deux par dose, dans ARROSE.CSV sur le disque USB et
// sur la console série (115200 bauds) : temps_s;humidite_sol_pct;pompe;doses. temps_s
// compte depuis le premier appui sur A, pauses comprises ; pompe : 1 au début d'une dose,
// 0 relais ouvert, vide si ce n'est pas confirmé ; doses : nombre depuis le démarrage.
// Capteur absent : case vide. Rien en pause. Après un redémarrage, appuyer sur A : la suite
// s'ajoute ; B tenu au démarrage jusqu'à « Effacement » vide le fichier. La carte ne garde
// qu'un seul fichier : si celui d'un autre programme est là, B l'efface, A continue sans
// fichier. Pour le voir sur le lecteur STEAMI : A (pause), débrancher USB et batterie,
// rebrancher. Limite : 16 000 octets, au moins 14 heures. Plein ou absent, la régulation
// continue.
//
// Fichiers à garder ensemble : releve.h et releve.cpp doivent rester dans le dossier du
// croquis, à côté de arrosage.ino ; sans eux, il ne compile pas.
//
// Même programme en MicroPython : exao/arrosage de micropython-steami-sample. Le fichier
// d'un langage se continue dans l'autre.

#include <IWatchdog.h>
#include <SteamiBoard.h>
#include <SteamiButtons.h>
#include <SteamiJacdac.h>
#include <SteamiScreen.h>

#include "releve.h"

const int SEUIL_BAS = 15;        // arroser au-dessous (en %)
const int ECART = 25;            // seuil haut = seuil bas + écart
const int DOSE_S = 3;            // durée d'une dose
const int ATTENTE_S = 600;       // repos après une dose
const int CONFIRMATIONS = 5;     // mesures de suite sous le seuil
const int DOSES_SANS_EFFET = 3;  // puis arrêt
const int REMONTEE = 2;          // hausse attendue, en points
const int DOSES_PAR_JOUR = 12;   // au plus, sur 24 heures
const int PERIODE_S = 60;        // une ligne du fichier par minute

const int DOSE_MAX_S = 10;  // même si DOSE_S est plus grand
const uint32_t HEURE_MS = 3600UL * 1000;
const uint32_t MESURE_MS = 2000;
const uint32_t COUPURE_MS = 3000;  // essais pour ouvrir le relais
const uint32_t PAUSE_MS = 20;
const uint32_t PAUSE_DOSE_MS = 5;
// Chien de garde, en microsecondes. Hors d'une dose, il laisse finir l'écriture la plus
// lente (la bibliothèque y renonce après 20 s environ) ; 32 s est son maximum.
const uint32_t CHIEN_US = 30000000;
const uint32_t CHIEN_DOSE_US = 5000000;
const uint32_t CLASSE_RELAIS = 0x183FE656;  // le service « relay » de Jacdac...
const uint16_t REGISTRE_ACTIF = 0x01;       // ... et son registre : 0, contact ouvert

SteamiScreen ecran;
SteamiButtons boutons;
JacdacMoistureSensor capteur;
JacdacRelay relais;
Recorder releve(ecran, boutons);

// Décide des doses.
class Regulation {
 public:
  Regulation() { deplacer(0); }

  int bas() const { return _bas; }
  int haut() const { return _bas + _ecart; }
  int doses() const { return _doses; }
  bool alarme() const { return _alarme; }
  bool limite() const { return _limite; }

  void deplacer(int pas) { _bas = constrain(_bas + pas, 1, 100 - _ecart); }

  void reprendre() {
    _arrose = false;
    _nombreVues = 0;
    _repere = 0;
    _sansEffet = 0;
    _aVerifier = false;
    _alarme = false;
    _limite = false;
  }

  // Vrai s'il faut une dose maintenant.
  bool juger(float humidite, uint64_t instantMs) {
    _limite = false;
    if (_alarme || instantMs < _attente) {
      return false;
    }
    if (!(humidite < (_arrose ? haut() : bas()))) {  // vrai aussi sans mesure (NAN)
      _nombreVues = 0;
      if (!isnan(humidite) && _arrose) {
        reprendre();  // seuil haut atteint
      }
      return false;
    }
    _vues[_nombreVues] = humidite;
    _nombreVues++;
    if (_nombreVues < CONFIRMATIONS) {
      return false;
    }
    _mediane = mediane();  // contre le bruit
    // Garde les dernières : la mesure suivante peut suffire, si une limite retient la dose.
    for (int i = 1; i < CONFIRMATIONS; i++) {
      _vues[i - 1] = _vues[i];
    }
    _nombreVues--;
    if (_aVerifier) {
      _aVerifier = false;
      if (_mediane >= _repere + REMONTEE) {
        _sansEffet = 0;
      } else {
        _sansEffet++;
        _alarme = _sansEffet >= DOSES_SANS_EFFET;
      }
    }
    _arrose = true;
    while (_nombreRecentes > 0 && instantMs - _recentes[0] >= 24ULL * HEURE_MS) {
      for (int i = 1; i < _nombreRecentes; i++) {
        _recentes[i - 1] = _recentes[i];
      }
      _nombreRecentes--;
    }
    _limite = _nombreRecentes >= DOSES_PAR_JOUR;
    return !(_alarme || _limite);
  }

  // Une dose commence.
  void compter(uint64_t instantMs) {
    _doses++;
    _recentes[_nombreRecentes] = instantMs;
    _nombreRecentes++;
    _nombreVues = 0;
    _aVerifier = true;
    if (_sansEffet == 0 || instantMs - _attente > HEURE_MS) {  // le sol a séché depuis
      _repere = _mediane;
    }
  }

  // Pas de jugement avant cet instant.
  void attendre(uint64_t instantMs) { _attente = instantMs; }

 private:
  // La valeur du milieu des mesures vues.
  float mediane() const {
    float triees[CONFIRMATIONS];
    for (int i = 0; i < CONFIRMATIONS; i++) {
      int j = i;
      while (j > 0 && triees[j - 1] > _vues[i]) {
        triees[j] = triees[j - 1];
        j--;
      }
      triees[j] = _vues[i];
    }
    return triees[CONFIRMATIONS / 2];
  }

  const int _ecart = constrain(ECART, 1, 99);
  int _bas = SEUIL_BAS;
  int _doses = 0;
  uint64_t _recentes[DOSES_PAR_JOUR + 1];  // doses des dernières 24 heures
  int _nombreRecentes = 0;
  uint64_t _attente = 0;
  bool _arrose = false;        // jusqu'au seuil haut
  float _vues[CONFIRMATIONS];  // mesures de suite sous le seuil
  int _nombreVues = 0;
  float _mediane = 0;
  float _repere = 0;  // humidité avant les doses sans effet
  int _sansEffet = 0;
  bool _aVerifier = false;  // une dose attend son jugement
  bool _alarme = false;
  bool _limite = false;
};

Regulation regulation;
bool coupe = false;     // le relais a répondu qu'il est ouvert
bool marche = false;    // en pause sinon
bool commence = false;  // A a été appuyé une fois
float humidite = NAN;
uint64_t tempsMs = 0;  // depuis le premier appui sur A
uint64_t echeance = 0;
uint32_t avant = 0;
uint32_t mesure = 0;
char page[100] = "";  // la page affichée

// Le module répond que son contact est ouvert. relais.isOn() ne suffit pas : elle rend
// faux aussi quand il ne répond pas.
bool relaisOuvert() {
  const String id = relais.deviceId();  // vide sans module
  JacdacBus::Guard garde(Jacdac);       // la liste des modules ne change pas pendant la recherche
  for (size_t i = 0; i < Jacdac.deviceCount(); i++) {
    const JacdacDevice module = Jacdac.device(i);
    char texte[2 * JACDAC_ID_SIZE + 1];
    jacdacHexId(module.id, texte);
    if (id == texte) {
      uint8_t actif = 1;
      uint8_t taille = 1;
      return Jacdac.get(module, module.index(CLASSE_RELAIS), REGISTRE_ACTIF, &actif, taille) &&
             taille == 1 && actif == 0;
    }
  }
  return false;
}

// Vrai si le relais répond qu'il est ouvert ; débranché, il peut rester fermé.
bool couper(bool insister = false) {
  const uint32_t debut = millis();
  while (insister || relais.isConnected()) {
    IWatchdog.reload();
    relais.off();
    if (relaisOuvert()) {
      return true;
    }
    if (millis() - debut >= COUPURE_MS) {
      break;
    }
    delay(PAUSE_MS);
  }
  return false;
}

void avancer() {
  const uint32_t maintenant = millis();
  if (commence) {
    tempsMs += maintenant - avant;
  }
  avant = maintenant;
}

// etatPompe : « 1 », « 0 », ou vide quand l'ouverture du relais n'est pas confirmée.
void ecrire(uint64_t instantMs, float valeur, const char* etatPompe) {
  char texte[16] = "";
  if (!isnan(valeur)) {
    formatNumber(valeur, 1, texte);
  }
  char ligne[60];
  snprintf(ligne, sizeof(ligne), "%lu;%s;%s;%d", (unsigned long)(instantMs / 1000), texte,
           etatPompe, regulation.doses());
  IWatchdog.reload();
  releve.record(ligne);
}

// 14 caractères au plus par ligne de détail, 13 sur la dernière (écran de 128 px).
void afficher(bool pompe = false) {
  const bool alarme = marche && regulation.alarme();
  const char* titre = alarme ? "Arrêt" : "Arrosage";
  char etat[24];
  if (pompe) {
    strcpy(etat, "Pompe : marche");
  } else if (!coupe) {
    titre = "Relais absent";
    strcpy(etat, "Pompe à couper");
  } else if (isnan(humidite)) {
    strcpy(etat, "Capteur absent");
  } else if (!marche) {
    snprintf(etat, sizeof(etat), "%d à %d %%", regulation.bas(), regulation.haut());
  } else if (alarme) {
    strcpy(etat, "Vérifier l'eau");
  } else if (regulation.limite()) {
    strcpy(etat, "Limite 24 h");
  } else {
    snprintf(etat, sizeof(etat), "Doses : %d", regulation.doses());
  }
  const char* action = alarme ? "A : reprendre" : marche ? "A : arrêter" : "A : démarrer";
  const char* fichier = nullptr;
  if (!releve.ready()) {
    fichier = releve.full() ? "fichier plein" : "sans fichier";
  }
  char valeur[16] = "--";
  if (!isnan(humidite)) {
    formatNumber(humidite, 1, valeur);
  }

  char nouvelle[sizeof(page)];
  snprintf(nouvelle, sizeof(nouvelle), "%s|%s|%s|%s|%s", titre, valeur, etat,
           fichier != nullptr ? fichier : "", action);
  if (strcmp(nouvelle, page) == 0) {
    return;
  }
  strcpy(page, nouvelle);
  ecran.clear();
  ecran.title(titre);
  // Sur l'écran de 128 px (V1a, V1b), 10 px plus haut : l'unité toucherait les détails.
  ecran.value(valeur, isnan(humidite) ? nullptr : "%", SteamiAt::CENTER, nullptr, STEAMI_WHITE, 2,
              ecran.width() < 200 ? -10 : 0);
  if (fichier != nullptr) {
    ecran.subtitle(etat, fichier, action);
  } else {
    ecran.subtitle(etat, action);
  }
  ecran.show();
}

// Une dose. Pompe en marche : ni écriture, ni écran, ni mesure, et rien sur le bus I2C, qui
// retarderaient l'arrêt s'ils se bloquaient.
void arroser() {
  afficher(true);
  if (boutons.wasPressed(SteamiButton::A)) {  // rien n'a coulé : dose non comptée
    marche = false;
    return;
  }
  avancer();
  regulation.compter(tempsMs);
  const uint64_t depart = tempsMs;
  const float valeur = humidite;
  const uint32_t duree = min(DOSE_S, DOSE_MAX_S) * 1000;
  bool arret = false;
  coupe = false;
  IWatchdog.set(CHIEN_DOSE_US);
  const uint32_t debut = millis();
  relais.on();
  while (!arret && millis() - debut < duree) {
    delay(PAUSE_DOSE_MS);
    IWatchdog.reload();
    // La broche elle-même : wasPressed() lit aussi la croix, sur le bus I2C.
    arret = digitalRead(A_BUTTON) == LOW;
  }
  coupe = couper();
  IWatchdog.set(CHIEN_US);
  avancer();
  regulation.attendre(tempsMs + ATTENTE_S * 1000ULL);
  if (boutons.wasPressed(SteamiButton::A) || arret) {  // lu, l'appui ne relancera rien
    marche = false;
  }
  humidite = capteur.moisture();
  afficher();  // avant l'écriture, lente
  ecrire(depart, valeur, "1");
  ecrire(tempsMs, humidite, coupe ? "0" : "");
}

// Points demandés par la croix ; oublie les appuis lus.
int lireCroix() {
  int pas = 0;
  if (boutons.wasPressed(SteamiButton::UP)) {
    pas += 1;
  }
  if (boutons.wasPressed(SteamiButton::DOWN)) {
    pas -= 1;
  }
  if (boutons.wasPressed(SteamiButton::RIGHT)) {
    pas += 5;
  }
  if (boutons.wasPressed(SteamiButton::LEFT)) {
    pas -= 5;
  }
  return pas;
}

void setup() {
  Serial.begin(115200);
  coupe = couper(true);  // avant tout : il a pu rester fermé
  if (IWatchdog.isReset(true)) {
    Serial.println("Programme bloqué : redémarrage par le chien de garde");
  }
  ecran.begin();
  boutons.begin();
  releve.begin("ARROSE", "temps_s;humidite_sol_pct;pompe;doses");
  IWatchdog.begin(CHIEN_US);  // après l'effacement du fichier et la question sur A et B
  humidite = capteur.moisture();
  boutons.wasPressed(SteamiButton::A);  // oublie les appuis du démarrage
  lireCroix();
  avant = millis();
  mesure = avant;
  afficher();
}

void loop() {
  IWatchdog.reload();
  avancer();
  const bool appui = boutons.wasPressed(SteamiButton::A);
  const int pas = lireCroix();
  if (appui) {
    if (marche && !regulation.alarme()) {
      marche = false;
    } else {
      if (!marche) {
        echeance = tempsMs;
      }
      marche = true;
      commence = true;
      regulation.reprendre();
    }
  } else if (pas != 0 && !marche) {
    regulation.deplacer(pas);
  }

  if (appui || pas != 0 || millis() - mesure >= MESURE_MS) {
    mesure = millis();
    coupe = couper();  // un relais rebranché est vu ici
    humidite = capteur.moisture();
    if (marche) {
      if (tempsMs >= echeance) {
        const uint64_t periodeMs = PERIODE_S * 1000ULL;
        echeance = (tempsMs / periodeMs + 1) * periodeMs;
        releve.retry();  // après une écriture refusée
        ecrire(tempsMs, humidite, coupe ? "0" : "");
        avancer();
      }
      if (coupe && regulation.juger(humidite, tempsMs)) {
        arroser();
      }
    }
    afficher();
  }
  delay(PAUSE_MS);
}
