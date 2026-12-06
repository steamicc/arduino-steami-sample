// Une station météo sur quatre pages de l'écran :
// - Température : la température au centre ;
// - Humidité : l'humidité sur une jauge bleue ;
// - Pression : un graphe des 40 dernières pressions, de 950 à 1050 hPa ;
// - Boussole : la rose des vents, avec son aiguille vers le nord.
// RIGHT ou A affiche la page suivante, LEFT ou B la page précédente. Sur une V1a ou une V1b, une
// main qui balaie vers la droite au-dessus du capteur de gestes affiche aussi la page suivante.
//
// Le même croquis tourne sur la V1a, la V1b et la V1c : écran de 128 px à 16 niveaux de gris sur
// les V1a et V1b, écran couleur de 240 px sur la V1c, et l'écran se met en page pour le panneau
// trouvé. La jauge bleue est dessinée en gris 10 sur l'écran gris, pour se détacher de son fond.
// La V1c n'a pas de capteur de gestes : gesture.begin() y écrit un message E20 et rend false, et
// le croquis continue avec les boutons seuls.
//
// SteamiHistory<40> garde les 40 dernières pressions dans la mémoire du croquis, sans tas : une
// lecture toutes les 200 ms environ, donc la courbe montre les 8 dernières secondes et se décale
// vers la gauche.
//
// screen.begin() vient en premier dans setup() : l'image de la V1c fait 115 200 octets d'un seul
// bloc, plus facile à obtenir tant que le tas est vide.
//
// Si un capteur ne répond pas, sa mesure vaut NAN : la page affiche « -- » à la place de la
// valeur, la courbe a un trou, et la boussole dessine sa rose sans aiguille.
// Reprend l'exemple WeatherStation de la bibliothèque STeaMi (arduino-steami-lib).

#include <Arduino.h>
#include <STeaMi.h>
#include <SteamiBoard.h>
#include <SteamiButtons.h>
#include <SteamiCompass.h>
#include <SteamiGesture.h>
#include <SteamiHumidity.h>
#include <SteamiPressure.h>
#include <SteamiScreen.h>
#include <SteamiTemperature.h>

SteamiScreen screen;
SteamiTemperature temperature;
SteamiHumidity humidity;
SteamiPressure pressure;
SteamiCompass compass;
SteamiButtons buttons;
SteamiGesture gesture;  // V1a et V1b seulement

SteamiHistory<40> history;  // les 40 dernières pressions, sans tas
const char* const PAGES[] = {"Température", "Humidité", "Pression", "Boussole"};
int page = 0;
bool hasGesture = false;

void setup() {
  Serial.begin(115200);  // l'écran et les capteurs écrivent leurs erreurs ici
  screen.begin();
  temperature.begin();
  humidity.begin();
  pressure.begin();
  compass.begin();
  buttons.begin();
  hasGesture = gesture.begin();  // sur une V1c : écrit E20 et rend false ; le croquis continue
  Steami.printInfo();
}

void loop() {
  if (buttons.wasPressed(SteamiButton::RIGHT) || buttons.wasPressed(SteamiButton::A)) {
    page = (page + 1) % 4;
  }
  if (buttons.wasPressed(SteamiButton::LEFT) || buttons.wasPressed(SteamiButton::B)) {
    page = (page + 3) % 4;
  }
  if (hasGesture && gesture.read() == SteamiGesture::RIGHT) {
    page = (page + 1) % 4;
  }
  history.add(pressure.read());
  screen.clear();
  if (page == 0) {
    screen.title(PAGES[page]);
    screen.value(temperature.read(), "°C");
  } else if (page == 1) {
    float h = humidity.read();
    screen.gauge(h, 0, 100, STEAMI_BLUE);  // remonté au gris 10 sur l'OLED
    screen.title(PAGES[page]);
    screen.value(h, "%");
  } else if (page == 2) {
    screen.title(PAGES[page]);
    screen.graph(history, 950, 1050, STEAMI_RED);  // repères « 1050 » et « 950 », dans le cercle
    screen.subtitle("hPa");
  } else {
    screen.compass(compass.heading());  // la rose remplit l'écran : pas d'autre texte
  }
  screen.show();
  delay(200);
}
