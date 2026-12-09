// Relevé des thermo-hygromètres Xiaomi LYWSD03MMC à portée, reçus par BLE :
// jusqu'à 8 capteurs et 100 mesures chacun. Pour le capteur choisi, l'écran
// montre la courbe d'une grandeur, son minimum et son maximum, la dernière
// valeur et le temps écoulé depuis le démarrage. A change de capteur, B change
// de grandeur : température, humidité, tension de la pile, pile en %.
//
// Le Xiaomi doit avoir le micrologiciel pvvx (https://github.com/pvvx/ATC_MiThermometer),
// dans l'un de ses formats : « custom » (pvvx), « atc1441 » ou BTHome v2 non chiffré.
// Le micrologiciel Xiaomi d'origine chiffre ses données : il est ignoré.
//
// Portage du programme activites/ble-thermometer-scanner de micropython-steami-sample et
// de son module xiaomi_ble.py (ici xiaomi_ble.h et xiaomi_ble.cpp). Les mesures
// sont gardées en entiers (centièmes de degré et de %, mV, %) : 6,4 ko pour les
// 8 x 100 mesures, sans perte. Corrections de l'original : un appui tenu sur A
// ou B ne fait plus défiler toutes les 100 ms (un appui = un pas), et l'heure
// de chaque mesure, jamais affichée, n'est plus gardée.

#include <STM32duinoBLE.h>
#include <SteamiScreen.h>
#include <SteamiButtons.h>
#include "xiaomi_ble.h"

const uint32_t DUREE_ECOUTE_MS = 250;
const uint32_t PAUSE_ECOUTE_MS = 100;
const int MAX_DATA_PER_SENSOR = 100;      // mesures gardées par capteur
const int MAX_SENSORS = 8;                // capteurs gardés en mémoire

// Noms BLE des capteurs à suivre, avant nullptr ; aucun : tous les thermomètres lisibles.
const char* const CAPTEURS_SUIVIS[] = {nullptr};

// Les grandeurs, leur initiale à l'écran, leur unité et leur échelle de stockage.
const int NB_GRANDEURS = 4;
const char* const INITIALES[NB_GRANDEURS] = {"T", "H", "B", "B"};  // temperature, humidity, batteryLevel, batteryPercentage
const char* const UNITES[NB_GRANDEURS] = {"C", "%", "V", "%"};
const float ECHELLES[NB_GRANDEURS] = {100, 100, 1000, 1};
const int16_t ABSENTE = INT16_MIN;        // mesure absente de la trame (None en Python)

struct Capteur {
  char adresse[18];
  char nom[21];
  int16_t mesures[MAX_DATA_PER_SENSOR][NB_GRANDEURS];
  int debut;                              // la plus ancienne mesure (tampon circulaire)
  int nombre;
};

Capteur capteurs[MAX_SENSORS];
int nbCapteurs = 0;
int indexCapteur = 0;
int indexGrandeur = 0;

SteamiScreen ecran;
SteamiButtons boutons;

bool ecoute = false;
uint32_t debutEtape = 0;
uint32_t debutProgramme = 0;

// Une longueur de l'écran de 128 px ramenée à l'écran réel.
int u(int v) {
  return v * ecran.width() / 128;
}

// Épaisseur des traits : 1 sur 128 px, 2 sur 240 px.
int k() {
  return max(1, (ecran.width() + 64) / 128);
}

int16_t versEntier(float v, float echelle) {
  return isnan(v) ? ABSENTE : (int16_t)lroundf(v * echelle);
}

bool suivi(const char* nom) {
  if (CAPTEURS_SUIVIS[0] == nullptr) return true;
  for (int i = 0; CAPTEURS_SUIVIS[i] != nullptr; i++) {
    if (strcmp(CAPTEURS_SUIVIS[i], nom) == 0) return true;
  }
  return false;
}

void ecrireValeur(float v, int decimales) {
  if (isnan(v)) Serial.print("None");
  else Serial.print(v, decimales);
}

// Range une mesure ; un nouveau capteur est ignoré quand les 8 places sont prises.
void ranger(const char* adresse, const char* nom, const MesureXiaomi& m) {
  int i = 0;
  while (i < nbCapteurs && strcmp(capteurs[i].adresse, adresse) != 0) i++;
  if (i == nbCapteurs) {
    if (nbCapteurs >= MAX_SENSORS) return;
    Capteur& nouveau = capteurs[nbCapteurs++];
    strncpy(nouveau.adresse, adresse, sizeof nouveau.adresse - 1);
    nouveau.nom[0] = '\0';
    nouveau.debut = 0;
    nouveau.nombre = 0;
  }
  Capteur& c = capteurs[i];
  if (nom[0]) strncpy(c.nom, nom, sizeof c.nom - 1);
  const float valeurs[NB_GRANDEURS] = {m.temperature, m.humidite, m.tension, m.batterie};
  int place;
  if (c.nombre < MAX_DATA_PER_SENSOR) {
    place = (c.debut + c.nombre++) % MAX_DATA_PER_SENSOR;
  } else {                                // plein : la plus ancienne mesure est remplacée
    place = c.debut;
    c.debut = (c.debut + 1) % MAX_DATA_PER_SENSOR;
  }
  for (int g = 0; g < NB_GRANDEURS; g++) c.mesures[place][g] = versEntier(valeurs[g], ECHELLES[g]);

  Serial.print("-> ");
  Serial.print(c.nom[0] ? c.nom : c.adresse);
  Serial.print(" : ");
  ecrireValeur(m.temperature, 2);
  Serial.print(" C, ");
  ecrireValeur(m.humidite, 2);
  Serial.print(" %, pile ");
  ecrireValeur(m.batterie, 0);
  Serial.println(" %");
}

void ecouter() {
  BLEDevice d = BLE.available();
  while (d) {
    uint8_t trame[62];                    // annonce et réponse de scan
    int n = d.advertisementData(trame, sizeof trame);
    MesureXiaomi m;
    if (n > 0 && decoderXiaomi(trame, n, m) && strcmp(m.format, "mibeacon") != 0) {
      char adresse[18];
      if (m.mac[0]) {
        strcpy(adresse, m.mac);
      } else {
        String a = d.address();
        a.toUpperCase();
        strncpy(adresse, a.c_str(), sizeof adresse - 1);
        adresse[sizeof adresse - 1] = '\0';
      }
      String nom = d.hasLocalName() ? d.localName() : String("");
      const char* connu = nom.c_str();
      for (int i = 0; i < nbCapteurs && !connu[0]; i++) {
        if (strcmp(capteurs[i].adresse, adresse) == 0) connu = capteurs[i].nom;
      }
      if (suivi(connu)) ranger(adresse, nom.c_str(), m);
    }
    d = BLE.available();
  }
}

// Écoute 250 ms, pause 100 ms, comme l'original.
void radio() {
  if (ecoute) {
    ecouter();
    if (millis() - debutEtape >= DUREE_ECOUTE_MS) {
      BLE.stopScan();
      ecoute = false;
      debutEtape = millis();
    }
  } else if (millis() - debutEtape >= PAUSE_ECOUTE_MS) {
    BLE.scan(true);
    ecoute = true;
    debutEtape = millis();
  }
}

// Texte centré à la ligne y (8 px par caractère sur 128 px comme sur 240 px).
void centrer(const char* s, int y) {
  ecran.text(s, (ecran.width() - ecran.textWidth(s)) / 2, y);
}

// Renvoie le délai avant le prochain affichage.
uint32_t dessiner() {
  ecran.clear();
  if (nbCapteurs == 0) {
    ecran.text("Recherche...", SteamiAt::CENTER);
    ecran.show();
    return 2000;
  }
  if (indexCapteur >= nbCapteurs) indexCapteur = 0;
  const Capteur& c = capteurs[indexCapteur];
  int largeur = ecran.width();
  char ligne[32];

  // Rang du capteur et nombre de capteurs
  snprintf(ligne, sizeof ligne, "%d/%d", indexCapteur + 1, nbCapteurs);
  ecran.text(ligne, SteamiAt::N);

  // Nom du capteur choisi (sinon la fin de son adresse)
  const char* nom = c.nom[0] ? c.nom : c.adresse + strlen(c.adresse) - 8;
  centrer(nom, u(30));
  ecran.line(0, u(41), largeur - 1, u(41), STEAMI_DARK);

  // Valeurs de la grandeur choisie, sans les mesures absentes
  static float valeurs[MAX_DATA_PER_SENSOR];
  int n = 0;
  for (int i = 0; i < c.nombre; i++) {
    int16_t v = c.mesures[(c.debut + i) % MAX_DATA_PER_SENSOR][indexGrandeur];
    if (v != ABSENTE) valeurs[n++] = v / ECHELLES[indexGrandeur];
  }
  float mini = 0, maxi = 0;
  for (int i = 0; i < n; i++) {
    if (i == 0 || valeurs[i] < mini) mini = valeurs[i];
    if (i == 0 || valeurs[i] > maxi) maxi = valeurs[i];
  }

  // Courbe, entre y = u(46) et y = u(74), x dans le cercle
  int grapheX = u(6);
  int grapheL = u(122) - grapheX;
  int grapheBas = u(74);
  int grapheH = u(28);
  if (maxi != mini && n > 1) {
    for (int i = 1; i < n; i++) {
      int x1 = grapheX + (int)((i - 1) * grapheL / (float)(n - 1));
      int y1 = grapheBas - (int)((valeurs[i - 1] - mini) / (maxi - mini) * grapheH);
      int x2 = grapheX + (int)(i * grapheL / (float)(n - 1));
      int y2 = grapheBas - (int)((valeurs[i] - mini) / (maxi - mini) * grapheH);
      for (int d = 0; d < k(); d++) {     // trait de k px d'épaisseur
        ecran.line(x1, y1 + d, x2, y2 + d, STEAMI_WHITE);
      }
    }
  } else {
    ecran.line(grapheX, u(60), grapheX + grapheL, u(60), STEAMI_WHITE);  // trait plat sans courbe
  }

  // Minimum et maximum, avec moins de décimales s'ils sont trop larges
  ecran.line(0, u(78), largeur - 1, u(78), STEAMI_DARK);
  // (String et non printf : le printf de la carte n'écrit pas les nombres à virgule.)
  String texteMin, texteMax;
  for (int decimales = 2; decimales >= 0; decimales--) {
    texteMin = String(mini, decimales) + " <";
    texteMax = "> " + String(maxi, decimales);
    if (ecran.textWidth(texteMin.c_str()) + ecran.textWidth(texteMax.c_str()) + 4
        <= largeur - 2 * u(6)) {
      break;
    }
  }
  int hauteurLigne = ecran.textHeight() + u(2);
  int y = u(78) + u(2);
  ecran.text(texteMin.c_str(), u(6), y);
  ecran.text(texteMax.c_str(), largeur - u(6) - ecran.textWidth(texteMax.c_str()), y);
  y += hauteurLigne;

  // Dernière valeur reçue
  if (n > 0) {
    String derniere = String(INITIALES[indexGrandeur]) + ": " + String(valeurs[n - 1], 2)
                      + UNITES[indexGrandeur];
    centrer(derniere.c_str(), y);
  }

  // Temps écoulé depuis le démarrage
  y += hauteurLigne - u(1);
  ecran.line(0, y, largeur - 1, y, STEAMI_DARK);
  snprintf(ligne, sizeof ligne, "%lus", (unsigned long)((millis() - debutProgramme) / 1000));
  ecran.text(ligne, SteamiAt::S);

  ecran.show();
  return 1000;
}

void setup() {
  Serial.begin(115200);
  ecran.begin();                          // en premier : l'image de l'écran demande beaucoup de RAM
  boutons.begin();
  if (!BLE.begin()) {
    Serial.println("BLE indisponible : vérifier la pile radio de la carte");
  }
  Serial.println("---Début du scan---");
  debutProgramme = millis();
}

void loop() {
  static uint32_t prochainAffichage = 0;
  radio();

  if (boutons.wasPressed(SteamiButton::A) && nbCapteurs > 0) {  // capteur suivant
    indexCapteur = (indexCapteur + 1) % nbCapteurs;
  }
  if (boutons.wasPressed(SteamiButton::B)) {                     // grandeur suivante
    indexGrandeur = (indexGrandeur + 1) % NB_GRANDEURS;
  }

  if ((int32_t)(millis() - prochainAffichage) >= 0) {
    prochainAffichage = millis() + dessiner();
  }
}
