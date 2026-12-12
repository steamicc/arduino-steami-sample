// Fiche I-Novmicro : collecter des données avec la STeaMi.
//
// D'après la fiche Collecter des données avec la STeaMi du wiki du LAB (I-Novmicro #2), adaptée de Let's STEAM, CC BY-SA 4.0.
// Jumeau du programme MicroPython i15-collecte-donnees de micropython-steami-sample :
// https://github.com/steamicc/micropython-steami-sample/tree/main/examples/inovmicro/i15-collecte-donnees
//
// Enregistre la température, la pression et l'humidité toutes les 10 secondes dans le fichier
// MESURES.CSV du disque USB de la carte, une ligne par mesure, écrite aussi sur la console série
// (115200 bauds). Le bouton A démarre l'enregistrement, le met en pause et le reprend. Les nouvelles
// mesures s'ajoutent à la suite du fichier, même après un redémarrage ; pour commencer une nouvelle
// expérience, tenir le bouton B pendant le démarrage : le contenu du fichier est effacé. La ligne
// d'en-tête s'écrit quand le fichier est vide.
//
// temps_s compte les secondes depuis le premier appui sur A, pauses comprises. Sur la révision V1c,
// la carte chauffe : elle indique environ 4,7 °C de plus que l'air ambiant, et donc une humidité plus
// basse.
//
// Pour voir le fichier sur le lecteur STEAMI, débrancher le câble USB, et aussi la batterie si elle
// est branchée, puis rebrancher (le bouton Reset ne suffit pas).
//
// Matériel : le capteur d'environnement, l'écran, les boutons A et B et la mémoire du disque USB de la
// carte, sur toutes les révisions. Aucun montage.
// Bibliothèque STeaMi 0.76.0 ou plus récente.

#include <STeaMi.h>

constexpr unsigned long INTERVALLE_MS = 10000;
constexpr unsigned long PAUSE_MS = 20;

SteamiScreen ecran;
SteamiButtons boutons;
SteamiTemperature thermometre;
SteamiPressure barometre;
SteamiHumidity hygrometre;
SteamiUsbFile fichier;

bool disquePret = false;
bool enregistrement = false;
bool mesureImmediate = false;
int numero = 0;
unsigned long debut = 0;
unsigned long derniereMesure = 0;

void afficherMessage(const char* texte, const char* detail) {
  ecran.clear();
  ecran.title("Mesures");
  ecran.value(texte);
  ecran.subtitle(detail);
  ecran.show();
}

void mesurer() {
  derniereMesure = millis();
  numero++;
  unsigned long tempsS = (derniereMesure - debut) / 1000;
  char temperature[12];
  char pression[12];
  char humidite[12];
  dtostrf(thermometre.read(), 1, 1, temperature);
  dtostrf(barometre.read(), 1, 1, pression);
  dtostrf(hygrometre.read(), 1, 1, humidite);

  char ligne[64];
  snprintf(ligne, sizeof(ligne), "%lu;%s;%s;%s", tempsS, temperature, pression, humidite);
  fichier.writeLine(ligne);
  Serial.println(ligne);

  char titre[24];
  char lignePression[24];
  char ligneHumidite[24];
  snprintf(titre, sizeof(titre), "Mesure %d", numero);
  snprintf(lignePression, sizeof(lignePression), "%s hPa", pression);
  snprintf(ligneHumidite, sizeof(ligneHumidite), "%s %%", humidite);
  ecran.clear();
  ecran.title(titre);
  ecran.value(temperature, "°C");
  ecran.subtitle(lignePression, ligneHumidite);
  ecran.show();
}

void setup() {
  Serial.begin(115200);
  ecran.begin();
  boutons.begin();
  thermometre.begin();
  barometre.begin();
  hygrometre.begin();

  disquePret = fichier.setName("MESURES", "CSV");
  if (!disquePret) {
    Serial.println("Disque USB indisponible.");
    afficherMessage("--", "Pas de disque");
    return;
  }
  if (boutons.isPressed(SteamiButton::B)) {
    afficherMessage("...", "Effacement");
    fichier.clear();
  }
  if (fichier.isEmpty()) {
    fichier.writeLine("temps_s;temperature_C;pression_hPa;humidite_pct");
  }
  Serial.println("Prêt. Appuyer sur A pour démarrer.");
  afficherMessage("A", "pour démarrer");
}

void loop() {
  if (!disquePret) {
    return;
  }
  if (boutons.wasPressed(SteamiButton::A)) {
    enregistrement = !enregistrement;
    if (enregistrement) {
      mesureImmediate = true;
      if (numero == 0) {
        debut = millis();
      }
    } else {
      Serial.println("Pause.");
      afficherMessage("A", "pour reprendre");
    }
  }
  if (enregistrement && (mesureImmediate || millis() - derniereMesure >= INTERVALLE_MS)) {
    mesureImmediate = false;
    mesurer();
  }
  delay(PAUSE_MS);
}
