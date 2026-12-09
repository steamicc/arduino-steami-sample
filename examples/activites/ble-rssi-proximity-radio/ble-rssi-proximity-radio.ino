// Détecteur de proximité BLE, version simplifiée : deux cartes avec le même
// croquis. Tenir UP pendant le compte à rebours de 10 s du démarrage : la carte
// devient la balise « Beacon_M1 ». Sinon elle devient le scanner, qui moyenne le
// RSSI de la balise (2 mesures) et l'affiche en jauge de proximité de 0 à 100 %
// (rouge au-dessus de 70 %, claire au-dessus de 40 %, grise en dessous),
// redessinée toutes les 3 réceptions.
//
// Version simplifiée de activites/ble-rssi-proximity, écrite avec SteamiRadio de
// la bibliothèque STeaMi : ble-rssi-proximity est la version complète, qui montre
// comment ça marche vraiment (STM32duinoBLE, trame écrite octet par octet).
// Jumelle du programme MicroPython main-vittascience.py de
// activites/ble-rssi-proximity (micropython-steami-sample). La balise annonce le
// nom seul, toutes les 50 ms, en annonce non connectable : la même trame que
// ble-rssi-proximity et les programmes MicroPython, donc une balise et un scanner
// de versions différentes se comprennent. Elle diffère de ble-rssi-proximity :
//   - le scanner regarde toutes les 50 ms si une annonce de la balise est
//     arrivée : il compte une mesure de RSSI par tour au plus, la dernière reçue,
//     au lieu de chaque annonce.
//
// Matériel : 2 cartes STeaMi, radio BLE, bouton UP du D-PAD et écran de la carte.

#include <STeaMi.h>
#include <SteamiRadio.h>

const char NOM_BALISE[] = "Beacon_M1";
const int RSSI_SAMPLES = 2;  // peu de mesures : réaction rapide
const int RSSI_MIN = -90;    // dBm : loin
const int RSSI_MAX = -30;    // dBm : tout près
const int CHOIX_MODE_S = 10;

SteamiScreen ecran;
SteamiButtons boutons;
SteamiRadio radio;

int mesures[RSSI_SAMPLES];
int nbMesures = 0;
int compteurAffichage = 0;
bool estBalise = false;

// Attend ms millisecondes sans delay() : la radio n'alterne et n'écoute que dans
// radio.update(), appelé ici en boucle.
void attendre(uint32_t ms) {
  uint32_t debut = millis();
  while (millis() - debut < ms) {
    radio.update();
  }
}

// Proximité de 0 à 100 %.
int rssiVersProximite(int rssi) {
  int borne = max(RSSI_MIN, min(RSSI_MAX, rssi));
  return (int)((double)(borne - RSSI_MIN) / (RSSI_MAX - RSSI_MIN) * 100);
}

SteamiRgb couleurProximite(int proximite) {
  if (proximite > 70) return STEAMI_RED;
  if (proximite > 40) return STEAMI_LIGHT;
  return STEAMI_GRAY;
}

// Moyenne des RSSI_SAMPLES dernières mesures, arrondie vers le bas.
int moyenneRssi(int rssi) {
  if (nbMesures == RSSI_SAMPLES) {
    for (int i = 1; i < RSSI_SAMPLES; i++) mesures[i - 1] = mesures[i];
    nbMesures--;
  }
  mesures[nbMesures++] = rssi;
  long somme = 0;
  for (int i = 0; i < nbMesures; i++) somme += mesures[i];
  return (int)floor((double)somme / nbMesures);
}

void setup() {
  Serial.begin(115200);
  ecran.begin();  // en premier : l'image de l'écran demande beaucoup de RAM
  boutons.begin();

  // Compte à rebours de 10 s : UP tenu à la fin d'une seconde choisit la balise.
  Serial.println("Tenir le bouton HAUT pour le mode BALISE, le relâcher pour le mode SCANNER.");
  for (int reste = CHOIX_MODE_S; reste > 0; reste--) {
    char ligne[8];
    snprintf(ligne, sizeof ligne, "%ds...", reste);
    ecran.clear();
    ecran.title("CHOIX MODE");
    ecran.subtitle("HAUT : BALISE", "sinon : SCANNER", ligne);
    ecran.show();
    delay(1000);  // la radio ne sert pas encore
    if (boutons.isPressed(SteamiButton::UP)) {
      Serial.println("Bouton HAUT tenu -> mode BALISE");
      estBalise = true;
      break;
    }
  }
  if (!estBalise) {
    Serial.println("Bouton HAUT relâché -> mode SCANNER");
  }
  ecran.clear();
  ecran.title(estBalise ? "MODE BALISE" : "MODE SCANNER");
  ecran.subtitle("Démarrage...");
  ecran.show();
  delay(1000);

  if (estBalise) {
    radio.setInterval(50);
    radio.advertise(NOM_BALISE);  // le nom seul
    Serial.print("Mode balise : annonce sous le nom ");
    Serial.println(NOM_BALISE);
  } else {
    radio.listen();
  }
}

void loop() {
  if (estBalise) {
    ecran.clear();
    ecran.title("BALISE");
    ecran.subtitle(NOM_BALISE, "En émission");
    ecran.show();
    attendre(1000);
    return;
  }

  if (radio.received(NOM_BALISE)) {
    int rssi = radio.rssi(NOM_BALISE);
    int rssiCourant = moyenneRssi(rssi);
    Serial.print("RSSI : ");
    Serial.print(rssi);
    Serial.print(" dBm, moyenne : ");
    Serial.print(rssiCourant);
    Serial.println(" dBm");
    // L'écran est redessiné toutes les 3 réceptions de la balise.
    if (++compteurAffichage >= 3) {
      compteurAffichage = 0;
      int proximite = rssiVersProximite(rssiCourant);
      char valeur[8], pourcent[8];
      snprintf(valeur, sizeof valeur, "%d", rssiCourant);
      snprintf(pourcent, sizeof pourcent, "%d%%", proximite);
      ecran.clear();
      ecran.title("PROXIMITÉ");
      ecran.gauge(proximite, 0, 100, couleurProximite(proximite));
      ecran.value(valeur, "dBm");
      ecran.subtitle(pourcent);
      ecran.show();
    }
  }
  attendre(50);
}
