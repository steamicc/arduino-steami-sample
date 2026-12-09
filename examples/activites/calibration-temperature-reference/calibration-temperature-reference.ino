// Activité « Calibrer les capteurs », outil de l'enseignant : corriger le capteur de
// référence. Portage du programme MicroPython activites/calibration-temperature-reference
// de micropython-steami-sample :
// https://github.com/steamicc/micropython-steami-sample/blob/main/examples/activites/calibration-temperature-reference/main.py
//
// CE CROQUIS MODIFIE LA CARTE : il écrit la correction du capteur de température de
// référence (BME280 sur une V1c, WSEN-HIDS sur une V1a ou une V1b) dans la zone de
// configuration du DAPLink, sous la clé tc. Les autres réglages de la zone (nom de la
// carte, révision, autres calibrations) sont gardés. La bibliothèque applique ensuite
// cette correction d'elle-même : SteamiTemperature donne la valeur corrigée.
//
// Le croquis affiche en continu la mesure du capteur seul (moyenne des 10 dernières
// secondes). Quand elle ne bouge plus, MENU la retient ; A et B règlent alors la valeur
// d'un thermomètre posé à côté de la carte (pas de 0,1 °C), MENU la valide. Il
// affiche la correction, valeur corrigée = mesure + décalage avec décalage = référence -
// mesure (gain 1). A l'enregistre, B annule sans rien écrire. Il relit ensuite la zone
// et affiche la correction relue.
//
// À lancer après l'exemple calibrate_temperature de la bibliothèque STeaMi, si celui-ci
// sert aussi : il aligne les autres capteurs de la carte sur le capteur de référence, et
// remet la correction de ce dernier à gain 1 et décalage 0, ce qui effacerait celle de ce
// croquis.
//
// Attendre une dizaine de minutes avant d'appuyer sur MENU, carte et thermomètre loin d'une
// main, d'une lampe ou d'un ordinateur. La carte chauffe : la correction contient cet
// échauffement et ne vaut que pour la même utilisation de la carte.
//
// L'ouverture et l'enregistrement de la zone reprennent les fonctions openConfig() et
// saveConfig() de l'exemple calibrate_temperature de la bibliothèque STeaMi (relecture
// d'une zone vide, zone qui n'est pas du JSON, nouvel essai après un échec d'écriture),
// avec leurs messages en anglais. Sans zone de configuration, avec une zone illisible,
// sur une révision inconnue, quand le capteur ne répond pas ou quand le décalage dépasse
// 15 °C (plus sûrement une erreur de saisie ou de thermomètre), rien n'est écrit.
// Moniteur série à 115200 bauds.

#include <Arduino.h>
#include <SteamiBME280.h>
#include <SteamiBoard.h>
#include <SteamiButtons.h>
#include <SteamiConfig.h>
#include <SteamiDaplinkBridge.h>
#include <SteamiScreen.h>
#include <SteamiWsenHids.h>
#include <math.h>

const int NB_MESURES = 10;  // moyenne glissante, une mesure par seconde
const uint32_t PERIODE_MS = 1000;
const float PAS_C = 0.1f;
const float DECALAGE_MAX_C = 15.0f;  // au-delà, une erreur de saisie ou de thermomètre

SteamiScreen ecran;
SteamiButtons boutons;

// --- Zone de configuration (exemple calibrate_temperature, recopié, indenté à 2) --

SteamiDaplinkBridge bridge(Steami.wire());  // the board's internal I2C bus
SteamiConfig storedConfig(bridge);

// Loads the config zone; nullptr, after a message, when it cannot be used. The
// sketch reads the zone itself, with the SteamiConfig it saves.
SteamiConfig* openConfig() {
  if (!bridge.begin()) {
    Serial.println("DAPLink bridge not detected.");
    return nullptr;
  }
  if (!storedConfig.begin()) {
    Serial.println("No config zone: update the DAPLink firmware of the board.");
    return nullptr;
  }
  // A failed first read of the zone looks like an empty zone, and save() would then erase
  // the other settings: read an empty zone again before trusting it.
  for (uint8_t attempt = 0; attempt < 3; attempt++) {
    if (attempt > 0) {
      delay(200);
    }
    if (!storedConfig.load()) {
      Serial.println("The config zone does not hold valid JSON: nothing changed.");
      return nullptr;
    }
    if (!storedConfig.isEmpty()) {
      return &storedConfig;
    }
  }
  // Still empty: refuse when the board config (read at startup or now, on demand) holds settings.
  const SteamiConfig* boardConfig = Steami.config();
  if (boardConfig != nullptr && !boardConfig->isEmpty()) {
    Serial.println(
      "The config zone reads empty, but the board read it at startup: "
      "nothing changed, reset the board and try again.");
    return nullptr;
  }
  Serial.println("The config zone is empty: a new one is written.");
  return &storedConfig;
}

// save() erases the config zone, then writes it: when the write fails after the erase, the
// zone is left empty or partial, and the settings it held are lost unless they are saved again.
// They are still in memory, so save again before giving up. True once saved.
bool saveConfig(SteamiConfig& config) {
  for (uint8_t attempt = 0; attempt < 3; attempt++) {
    if (attempt > 0) {
      delay(200);
      Serial.println("Saving again...");
    }
    if (config.save()) {
      return true;
    }
    const SteamiConfig::SaveError error = config.lastSaveError();
    Serial.print("\nSave failed: ");
    Serial.print(SteamiConfig::saveErrorText(error));
    Serial.println(".");
    if (!SteamiConfig::saveErrorMayHaveEmptiedZone(error)) {
      Serial.println("The config zone was not changed: nothing saved.");
      return false;
    }
  }
  Serial.println(
    "The config zone may now be empty: the settings it held (board name, revision, "
    "calibrations) are lost and must be saved again. Run this sketch again; if it reports "
    "that the zone does not hold valid JSON, erase the zone first "
    "with the erase_config example.");
  return false;
}

// --- Affichage de lignes centrées (show_lines du programme MicroPython) ----

// Vrai si le texte, centré, haut de h pixels à partir de la ligne y, tient dans le
// cercle de l'écran.
bool dansLeCercle(const String& texte, int y, int h) {
  long cy = ecran.centerY();
  long dy = max(labs(y - cy), labs(y + h - 1 - cy));
  long w = ecran.textWidth(texte.c_str());
  long r = ecran.radius();
  return w * w + 4 * dy * dy <= 4 * r * r;
}

// Dessine n lignes centrées, empilées au milieu de l'écran. ecart : espace entre deux
// lignes, en huitièmes de la hauteur du texte ; sur l'écran rond, il diminue jusqu'à 0
// pour que toutes les lignes tiennent dans le cercle.
void afficherLignes(const String lignes[], int n, int ecart = 2) {
  int h = ecran.textHeight();
  int pas = h;
  int haut = 0;
  for (int g = ecart; g >= 0; g--) {
    pas = h + h * g / 8;
    haut = (ecran.height() - (n - 1) * pas - h) / 2;
    bool tout = true;
    for (int i = 0; i < n && tout; i++) {
      tout = dansLeCercle(lignes[i], haut + i * pas, h);
    }
    if (tout) {
      break;
    }
  }
  for (int i = 0; i < n; i++) {
    const char* t = lignes[i].c_str();
    ecran.text(t, (ecran.width() - ecran.textWidth(t)) / 2, haut + i * pas);
  }
}

// Efface l'écran, dessine les lignes et l'affiche.
void afficher(const String lignes[], int n) {
  ecran.clear();
  afficherLignes(lignes, n);
  ecran.show();
}

// Texte de v avec `decimales` décimales, précédé de son signe si `avecSigne`. Une valeur
// qui s'arrondit à zéro s'écrit « 0.000 » ou « +0.000 », jamais « -0.000 ».
String nombre(float v, int decimales, bool avecSigne = false) {
  String texte = String(v, decimales);
  if (texte.startsWith("-") && texte.toFloat() == 0) {
    texte.remove(0, 1);
  }
  return (avecSigne && !isnan(v) && !texte.startsWith("-") ? "+" : "") + texte;
}

// --- Calculs (module calibration.py du programme MicroPython) ---------------

// Moyenne des valeurs qui ne sont pas NAN ; NAN s'il n'y en a aucune.
float moyenne(const float valeurs[], int n) {
  float somme = 0;
  int compte = 0;
  for (int i = 0; i < n; i++) {
    if (!isnan(valeurs[i])) {
      somme += valeurs[i];
      compte++;
    }
  }
  return compte > 0 ? somme / compte : NAN;
}

// Texte d'une valeur de nbPas pas, avec son unité.
String texteValeur(long nbPas, float pas, const char* unite, int decimales) {
  float valeur = nbPas * pas;
  String texte = decimales == 0 ? String(lroundf(valeur)) : String(valeur, decimales);
  return texte + " " + unite;
}

// Fait régler une valeur aux boutons : A retire pas, B ajoute pas, MENU valide. La valeur
// part de depart ; elle est gardée comme un nombre entier de pas, pour que 0,1 ajouté
// trois fois donne bien 0,3.
float saisirValeur(const char* titre, float depart, float pas, const char* unite,
                   int decimales) {
  long nbPas = lroundf(depart / pas);
  while (true) {
    String lignes[] = {titre, texteValeur(nbPas, pas, unite, decimales), "A- B+ MENU ok"};
    afficher(lignes, 3);
    SteamiButton touche = boutons.waitForPress();
    if (touche == SteamiButton::A) {
      nbPas--;
    } else if (touche == SteamiButton::B) {
      nbPas++;
    } else if (touche == SteamiButton::MENU) {
      return nbPas * pas;
    }
  }
}

// --- Outil ------------------------------------------------------------------------

void arreter(const char* console, const String lignes[], int n) {
  Serial.println(console);
  afficher(lignes, n);
  while (true) {
    delay(1000);
  }
}

void setup() {
  Serial.begin(115200);
  ecran.begin();
  boutons.begin();

  if (!Steami.begin()) {
    String l[] = {"Revision", "inconnue"};
    arreter("Révision de carte inconnue : appeler Steami.begin(SteamiRelease::V1C) (ou V1B, V1A).", l,
            2);
  }

  const char* nom = STEAMI_CONFIG_SENSOR_BME280;
  SteamiBME280* bme = nullptr;
  SteamiWsenHids* hids = nullptr;
  if (Steami.release() == SteamiRelease::V1C) {
    bme = Steami.bme280();
  } else {
    nom = STEAMI_CONFIG_SENSOR_WSEN_HIDS;
    hids = Steami.wsenHids();
  }
  if (bme == nullptr && hids == nullptr) {
    String l[] = {"Pas de capteur"};
    Serial.print("Le capteur de référence ");
    Serial.print(nom);
    arreter(" ne répond pas.", l, 1);
  }

  SteamiConfig* config = openConfig();
  if (config == nullptr) {
    String l[] = {"Zone de config", "inutilisable"};
    arreter("Rien n'a été écrit.", l, 2);
  }

  // Mesurer le capteur seul (setTemperatureOffset(0) remet aussi le gain à 1).
  if (bme != nullptr) {
    bme->setTemperatureOffset(0.0f);
  } else {
    hids->setTemperatureOffset(0.0f);
  }

  // Comme le croquis des élèves : moyenne des 10 dernières secondes, affichée en continu,
  // jusqu'à MENU. Attendre qu'elle ne bouge plus avant d'appuyer.
  Serial.println("Attendre que la mesure soit stable (une dizaine de minutes), puis MENU.");
  float mesures[NB_MESURES];
  int nbMesures = 0;
  float mesure = NAN;
  uint32_t dernier = millis() - PERIODE_MS;
  while (true) {
    if (millis() - dernier >= PERIODE_MS) {
      dernier = millis();
      if (nbMesures == NB_MESURES) {
        memmove(mesures, mesures + 1, (NB_MESURES - 1) * sizeof(float));
        nbMesures--;
      }
      mesures[nbMesures++] = bme != nullptr ? bme->temperature() : hids->temperature();
      mesure = moyenne(mesures, nbMesures);
      if (isnan(mesure)) {
        String l[] = {"Mesure", "impossible"};
        afficher(l, 2);
      } else {
        String l[] = {"Carte (C)", nombre(mesure, 1), "MENU : reference"};
        afficher(l, 3);
      }
    }
    if (boutons.wasPressed(SteamiButton::MENU)) {
      mesure = moyenne(mesures, nbMesures);
      if (nbMesures == NB_MESURES && !isnan(mesure)) {
        break;
      }
      Serial.print("Pas encore ");
      Serial.print(NB_MESURES);
      Serial.println(" mesures valides : attendre, puis MENU.");
      if (nbMesures < NB_MESURES) {
        String l[] = {"Patienter", "encore " + String(NB_MESURES - nbMesures) + " s"};
        afficher(l, 2);
        delay(PERIODE_MS);
      }
    }
    delay(50);
  }
  Serial.print("Capteur ");
  Serial.print(nom);
  Serial.print(" : ");
  Serial.print(mesure, 2);
  Serial.print(" °C (moyenne sur ");
  Serial.print(NB_MESURES);
  Serial.println(" s)");

  float reference = saisirValeur("Thermometre", roundf(mesure * 10) / 10, PAS_C, "C", 1);
  float decalage = reference - mesure;
  if (fabsf(decalage) > DECALAGE_MAX_C) {
    String l[] = {"Decalage", "trop grand", "rien ecrit"};
    Serial.print("Décalage de ");
    if (decalage >= 0) {
      Serial.print("+");
    }
    Serial.print(decalage, 2);
    Serial.print(" °C, au-delà de ");
    Serial.print(DECALAGE_MAX_C, 0);
    arreter(" °C : rien n'a été écrit. Vérifier le thermomètre et la valeur saisie.", l, 3);
  }
  String texte = nombre(decalage, 2, true);
  Serial.print("Référence ");
  Serial.print(reference, 1);
  Serial.print(" °C : décalage à enregistrer = ");
  Serial.print(texte);
  Serial.println(" °C (gain 1).");
  String choix[] = {"Decalage", texte + " C", "A : enregistrer", "B : annuler"};
  afficher(choix, 4);

  while (true) {
    SteamiButton touche = boutons.waitForPress();
    if (touche == SteamiButton::B) {
      String l[] = {"Annule"};
      arreter("Annulé : rien n'a été écrit.", l, 1);
    }
    if (touche == SteamiButton::A) {
      break;
    }
  }

  config->setTemperatureCalibration(nom, 1.0f, decalage);
  if (hids != nullptr) {
    // La bibliothèque lit l'ancienne clé "hts" quand "hid" est neutre : la retirer, comme
    // l'exemple calibrate_temperature.
    config->clearTemperatureCalibration(STEAMI_CONFIG_SENSOR_HTS221);
  }
  if (!saveConfig(*config)) {
    String l[] = {"Echec"};
    arreter("Échec de l'enregistrement.", l, 1);
  }

  TemperatureCalibration relue;
  if (!config->load() || !config->getTemperatureCalibration(nom, relue)) {
    String l[] = {"Relecture", "impossible"};
    arreter("La zone de configuration ne se relit pas.", l, 2);
  }
  String relu = nombre(relue.offset, 2, true);
  Serial.print("Enregistré et relu : ");
  Serial.print(nom);
  Serial.print(" gain=");
  Serial.print(relue.gain, 4);
  Serial.print(" décalage=");
  Serial.print(relu);
  Serial.println(" °C.");
  String l[] = {"Enregistre", relu + " C"};
  afficher(l, 2);
}

void loop() {}
