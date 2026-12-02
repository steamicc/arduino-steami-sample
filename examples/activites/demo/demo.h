// Déclarations partagées par les fichiers du croquis demo (le pins.py et les
// « from X import * » du programme MicroPython).

#pragma once

#include <Arduino.h>
#include <SteamiButtons.h>
#include <SteamiDistance.h>
#include <SteamiHumidity.h>
#include <SteamiLight.h>
#include <SteamiScreen.h>
#include <SteamiTemperature.h>

// --- pins.cpp : écran, boutons, capteurs et aides communes ---------------

extern SteamiScreen screen;  // SSD1327 128 px sur V1a/V1b, GC9A01 rond 240 px sur V1c
extern SteamiButtons buttons;
extern SteamiDistance distance;        // distance.read() : distance en mm
extern SteamiTemperature temperature;  // temperature.read() : température en °C
extern SteamiHumidity humidity;        // humidity.read() : humidité relative en %
extern SteamiLight light;              // light.read() : lumière ambiante brute (V1a/V1b seulement)

// Facteur des glyphes et des traits : 1 sur 128 px, 2 sur 240 px (Screen.k).
int k();
// v, en unités de 128 px, en pixels de l'écran (Screen.u).
int u(int v128);

// Attend un nouvel appui sur A, B ou MENU et le renvoie (les autres boutons
// sont ignorés).
SteamiButton waitForButton();

// Efface l'écran, écrit le titre name et la liste items, l'élément index
// sélectionné.
void displayMenu(const char* name, const char* const* items, int n, int index);

// Écrit text centré sur la ligne y (en unités de 128 px), coupé pour tenir
// dans l'écran rond à cette hauteur.
void displayLine(const char* text, int y128, SteamiRgb color = STEAMI_WHITE);

// Ramène index dans [0, n - 1] en bouclant, comme les menus MicroPython.
int wrapIndex(int index, int n);

// --- Un sous-menu par fichier ---------------------------------------------

void ledMenu();        // led.cpp
void buttonMenu();     // button.cpp
void buzzerMenu();     // buzzer.cpp
void sensorMenu();     // sensors.cpp
void gestureMenu();    // gesture.cpp
void screenMenu();     // screen.cpp
void bleBegin();       // ble.cpp
void bleMenu();        // ble.cpp
void advBegin();       // advertizing.cpp
void runBleAdv();      // advertizing.cpp
extern bool bleReady;  // ble.cpp : vrai quand la radio BLE a démarré
