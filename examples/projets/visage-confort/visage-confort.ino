// Petit projet : un visage pour le confort.
//
// La carte mesure la température et l'humidité de la pièce, et un visage dit
// comment on s'y sent. Les règles, dans cet ordre :
//   CHAUD     en colère  plus de 30 °C
//   FROID     triste     moins de 15 °C
//   HUMIDE    en colère  plus de 75 % d'humidité
//   SEC       triste     moins de 25 % d'humidité
//   IDEAL     content    de 18 à 26 °C et de 40 à 60 % d'humidité
//   CORRECT   neutre     tout le reste
// Sous le visage, la température et l'humidité. Le moniteur série (115200
// bauds) les écrit aussi, une ligne par seconde :
//   temp: 21.8 hum: 47 IDEAL
//
// La carte chauffe : son capteur indique plus que l'air. Le croquis retire
// ECART degrés. Il augmente aussi l'humidité de 7 % par degré retiré, car le
// même air paraît plus sec quand il est réchauffé. 4,7 °C est un ordre de grandeur
// mesuré sur V1c, carte allumée depuis une dizaine de minutes ; juste après
// l'allumage, la température affichée est donc trop basse. Pour régler ECART,
// comparer avec un thermomètre posé à côté. Mettre 0 si l'étalonnage de
// température de la carte a été enregistré : il corrige déjà la mesure.
//
// Pour aller plus loin : allumer la LED de la couleur du visage, ou jouer une
// note quand il change.
//
// Matériel : les capteurs de température et d'humidité et l'écran de la carte,
// sur toutes les révisions. Sur V1a et V1b, l'écart n'a pas été mesuré.

#include <SteamiHumidity.h>
#include <SteamiScreen.h>
#include <SteamiTemperature.h>

const float ECART = 4.7;  // °C que la carte indique en trop

SteamiScreen ecran;
SteamiTemperature thermometre;
SteamiHumidity hygrometre;
float temperature;
float humidite;

void afficher(const char* mot, SteamiFace visage, SteamiRgb couleur) {
  Serial.print("temp: ");
  Serial.print(temperature, 1);
  Serial.print(" hum: ");
  Serial.print(humidite, 0);
  Serial.print(" ");
  Serial.println(mot);

  String mesures = String(temperature, 1) + " C " + String(humidite, 0) + " %";
  ecran.clear();
  ecran.title(mot, couleur);
  ecran.face(visage, true, couleur);
  ecran.subtitle(mesures.c_str(), STEAMI_LIGHT);
  ecran.show();
}

void afficherPanne() {
  Serial.println("Le capteur ne répond pas");
  ecran.clear();
  ecran.text("Pas de mesure");
  ecran.show();
}

void setup() {
  Serial.begin(115200);
  ecran.begin();
  thermometre.begin();
  thermometre.setOffset(-ECART);
  hygrometre.begin();
}

void loop() {
  temperature = thermometre.read();
  // Réchauffé d'un degré, l'air paraît 7 % plus sec.
  humidite = hygrometre.read() * (1 + 0.07f * ECART);
  if (isnan(temperature) || isnan(humidite)) {
    afficherPanne();
  } else {
    humidite = min(humidite, 100.0f);
    if (temperature > 30) {
      afficher("CHAUD", SteamiFace::ANGRY, STEAMI_RED);
    } else if (temperature < 15) {
      afficher("FROID", SteamiFace::SAD, STEAMI_BLUE);
    } else if (humidite > 75) {
      afficher("HUMIDE", SteamiFace::ANGRY, STEAMI_RED);
    } else if (humidite < 25) {
      afficher("SEC", SteamiFace::SAD, STEAMI_BLUE);
    } else if (temperature >= 18 && temperature <= 26 && humidite >= 40 && humidite <= 60) {
      afficher("IDEAL", SteamiFace::HAPPY, STEAMI_GREEN);
    } else {
      afficher("CORRECT", SteamiFace::NEUTRAL, STEAMI_YELLOW);
    }
  }
  delay(1000);
}
