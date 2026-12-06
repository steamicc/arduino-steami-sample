// Jauge de batterie : le tableau de bord de charge sur l'écran.
//
// Le signe du courant dit si la batterie se charge. L'écran montre l'état en
// titre, la charge en pourcentage, une barre de progression, le courant et une
// estimation du temps restant jusqu'à la charge complète (en charge) ou
// jusqu'à la batterie vide (sur batterie).
//
// La jauge donne un courant moyen positif quand la batterie se charge et
// négatif quand elle se décharge. À moins de 5 mA dans un sens ou dans l'autre
// (la zone morte de la jauge), la batterie est au repos : pleine, ou chargée et
// déchargée au même rythme.
//
// Le même croquis tourne sur toutes les révisions : V1a et V1b ont un écran de
// 128 px à 16 niveaux de gris, V1c un écran couleur de 240 px. L'écran se met en
// page selon la dalle trouvée. L'état s'écrit aussi sur le moniteur série
// (115200 bauds) chaque seconde.
//
// Brancher et débrancher le câble USB pour voir l'état changer : le courant
// moyen met quelques secondes à se stabiliser.
//
// screen.begin() vient en premier dans setup() : l'image de la V1c fait
// 115 200 octets d'un seul bloc, plus facile à obtenir tant que la mémoire est
// libre. La jauge BQ27441 est sur le bus I2C interne de la carte ; le pilote
// utilise ce bus, Steami.wire(). Elle ne répond qu'avec une batterie branchée.
// Aucun branchement externe.
// Reprend l'exemple charging_monitor de la bibliothèque STeaMi (arduino-steami-lib).

#include <Arduino.h>
#include <STeaMi.h>
#include <SteamiBQ27441.h>
#include <SteamiBoard.h>
#include <SteamiScreen.h>

SteamiScreen screen;
SteamiBQ27441 fuelGauge(Steami.wire());  // le bus I2C interne de la carte

// Sous ce courant, dans un sens ou dans l'autre, la batterie est au repos.
constexpr int16_t IDLE_CURRENT_MA = 5;
constexpr uint32_t REFRESH_PERIOD_MS = 1000;

enum class ChargeState { CHARGING, DISCHARGING, IDLE };

ChargeState chargeState(int16_t currentMa) {
  if (currentMa > IDLE_CURRENT_MA) {
    return ChargeState::CHARGING;
  }
  if (currentMa < -IDLE_CURRENT_MA) {
    return ChargeState::DISCHARGING;
  }
  return ChargeState::IDLE;
}

// Les estimations plus longues s'écrivent ">99h" : à quelques mA, l'estimation
// se compte en jours.
constexpr uint32_t LONGEST_DURATION_MIN = 99 * 60 + 59;

// "1h25", "40min" ou ">99h" pour une durée en minutes. Le format reste court :
// la ligne la plus longue, "vide 99h59" (10 caractères), tient sur la dernière
// ligne de l'écran de 128 px de la V1a et de la V1b, qui coupe les lignes plus
// longues.
void formatDuration(char* out, size_t size, uint32_t minutes) {
  if (minutes > LONGEST_DURATION_MIN) {
    snprintf(out, size, ">99h");
  } else if (minutes >= 60) {
    snprintf(out, size, "%luh%02lu", (unsigned long)(minutes / 60),
             (unsigned long)(minutes % 60));
  } else {
    snprintf(out, size, "%lumin", (unsigned long)minutes);
  }
}

void setup() {
  Serial.begin(115200);
  while (!Serial && millis() < 2000) {
    // Attendre jusqu'à 2 s que le port série USB soit prêt, pour ne pas perdre
    // le message ci-dessous.
  }
  screen.begin();

  if (!fuelGauge.begin()) {
    Serial.println("BQ27441 absent : vérifier le câblage.");
    screen.clear();
    screen.title("Batterie");
    screen.text("Pas de jauge", SteamiAt::CENTER, STEAMI_RED);
    screen.show();
    while (true) {
      delay(1000);
    }
  }
}

void loop() {
  const int16_t currentMa = fuelGauge.currentAverage();
  const uint8_t percent = fuelGauge.stateOfCharge();
  const ChargeState state = chargeState(currentMa);

  const char* title = "Repos";
  SteamiRgb barColor = STEAMI_LIGHT;
  char eta[24] = "";
  char duration[12];

  if (state == ChargeState::CHARGING) {
    title = "En charge";
    barColor = STEAMI_GREEN;
    // Temps jusqu'à la charge complète : la capacité qui manque, au courant actuel.
    const uint16_t full = fuelGauge.capacityFull();
    const uint16_t remaining = fuelGauge.capacityRemaining();
    if (full > remaining) {
      formatDuration(duration, sizeof(duration),
                     (uint32_t)(full - remaining) * 60 / currentMa);
      snprintf(eta, sizeof(eta), "plein %s", duration);
    }
  } else if (state == ChargeState::DISCHARGING) {
    title = "Sur batterie";
    barColor = percent <= 20 ? STEAMI_RED : STEAMI_YELLOW;
    // Temps jusqu'à la batterie vide : la capacité restante, au courant actuel.
    formatDuration(duration, sizeof(duration),
                   (uint32_t)fuelGauge.capacityRemaining() * 60 / -currentMa);
    snprintf(eta, sizeof(eta), "vide %s", duration);
  } else if (percent >= 100) {
    title = "Plein";
    barColor = STEAMI_GREEN;
  }

  char current[12];
  snprintf(current, sizeof(current), "%+d mA", (int)currentMa);

  screen.clear();
  screen.title(title);
  // yOffset -12 (en unités de 128 px) pour les deux, comme l'exemple
  // ScreenBattery de la bibliothèque de la carte : la valeur, la barre et deux
  // lignes de sous-titre tiennent ensemble.
  screen.value(percent, "%", SteamiAt::CENTER, nullptr, STEAMI_WHITE, 2, -12);
  screen.bar(percent, 100, -12, barColor);
  screen.subtitle(current, eta);
  screen.show();

  Serial.print(title);
  Serial.print(", ");
  Serial.print(percent);
  Serial.print(" %, ");
  Serial.print(current);
  if (eta[0] != '\0') {
    Serial.print(", ");
    Serial.print(eta);
  }
  Serial.println();

  delay(REFRESH_PERIOD_MS);
}
