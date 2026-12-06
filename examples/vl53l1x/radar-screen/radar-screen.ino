// Télémètre : la jauge de distance sur l'écran.
//
// Une jauge ronde montre la proximité du plus proche objet, comme un radar de
// recul : vide à MAX_DISTANCE_MM (1 m), pleine quand l'objet touche le
// capteur. Plus l'objet est proche, plus l'arc est long et clair : GRAY, puis
// LIGHT quand la proximité (MAX_DISTANCE_MM moins la distance) dépasse 400 mm,
// puis RED au-delà de 700 mm. La distance s'écrit au centre, avec « Proximité »
// dessous.
//
// Au-delà de MAX_DISTANCE_MM, ou quand le capteur ne donne rien (0), la jauge
// reste vide et l'écran affiche « ---- mm » et « Hors de portée ».
//
// Le même croquis tourne sur toutes les révisions : V1a et V1b ont un écran de
// 128 px à 16 niveaux de gris, V1c un écran couleur de 240 px. L'écran se met en
// page selon la dalle trouvée. gauge() vient en premier : le titre et la valeur
// se dessinent par-dessus l'arc.
//
// screen.begin() vient en premier dans setup() : l'image de la V1c fait
// 115 200 octets d'un seul bloc, plus facile à obtenir tant que la mémoire est
// libre.
//
// Si le VL53L1X ne répond pas, l'écran le dit et le croquis s'arrête. Le
// télémètre est sur le bus I2C interne de la carte (Steami.wire()).
// Reprend l'exemple RadarScreen de la bibliothèque STeaMi (arduino-steami-lib).

#include <Arduino.h>
#include <STeaMi.h>
#include <SteamiBoard.h>
#include <SteamiScreen.h>
#include <SteamiVL53L1X.h>

constexpr uint16_t MAX_DISTANCE_MM = 1000;
constexpr uint16_t LIGHT_PROXIMITY_MM = 400;  // au-dessus de cette proximité, l'arc devient LIGHT
constexpr uint16_t RED_PROXIMITY_MM = 700;    // au-dessus de cette proximité, l'arc devient RED
constexpr uint32_t LOOP_MS = 50;              // pause entre deux images

SteamiScreen screen;
SteamiVL53L1X sensor(Steami.wire());  // le bus I2C interne de la carte

// La couleur de l'arc pour une proximité en millimètres.
SteamiRgb proximityColor(uint16_t proximity) {
  if (proximity > RED_PROXIMITY_MM) {
    return STEAMI_RED;
  }
  if (proximity > LIGHT_PROXIMITY_MM) {
    return STEAMI_LIGHT;
  }
  return STEAMI_GRAY;
}

void setup() {
  Serial.begin(115200);
  while (!Serial && millis() < 2000) {
    // Attendre jusqu'à 2 s le port série USB pour ne pas perdre les messages ci-dessous.
  }
  screen.begin();

  if (!sensor.begin()) {
    Serial.println("VL53L1X absent. Vérifier le bus I2C interne.");
    screen.clear();
    screen.title("RADAR");
    screen.subtitle("VL53L1X", "absent", STEAMI_RED);
    screen.show();
    while (true) {
      delay(1000);
    }
  }

  sensor.startRanging();
  Serial.println("VL53L1X : jauge sur l'écran");
}

void loop() {
  if (!sensor.dataReady()) {
    delay(5);
    return;
  }

  const uint16_t distance = sensor.distanceMm();
  const bool outOfRange = distance == 0 || distance > MAX_DISTANCE_MM;

  screen.clear();

  // La jauge d'abord : le titre et la valeur se dessinent par-dessus l'arc.
  if (outOfRange) {
    screen.gauge(0, 0, MAX_DISTANCE_MM, STEAMI_DARK);
  } else {
    const uint16_t proximity = MAX_DISTANCE_MM - distance;
    screen.gauge(proximity, 0, MAX_DISTANCE_MM, proximityColor(proximity));
  }

  screen.title("RADAR");

  if (outOfRange) {
    screen.value("----", "mm");
    screen.subtitle("Hors de portée");
  } else {
    screen.value(distance, "mm");
    screen.subtitle("Proximité");
  }

  screen.show();
  delay(LOOP_MS);
}
