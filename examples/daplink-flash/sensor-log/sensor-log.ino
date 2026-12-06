// Journal de mesures simulées : écrit 200 lignes de mesures simulées (température,
// humidité, pression) dans SENSORS.CSV, puis relit le fichier et écrit le minimum, la
// moyenne et le maximum de chaque colonne sur le moniteur série (115200 bauds).
//
// AVERTISSEMENT : le contenu du fichier du disque USB est perdu à chaque démarrage.
// Copier d'abord le fichier depuis le lecteur USB STEAMI s'il compte.
//
// Les valeurs viennent d'un générateur pseudo-aléatoire simple (congruentiel
// linéaire) : chaque lancement écrit les mêmes lignes, séparées par des points-virgules.
// Ajouter une ligne est lent (environ 0,2 s par ligne, davantage quand le fichier grossit) :
// les 200 lignes demandent une minute environ. Débrancher puis rebrancher la carte pour
// voir SENSORS.CSV sur le lecteur USB STEAMI.
//
// Le fichier est écrit dans la flash externe W25Q64 par le DAPLink, par le pont I2C
// (0x3B) du bus interne de la carte (Steami.wire()). Aucun branchement externe.
// Reprend l'exemple sensor_log de la bibliothèque STeaMi (arduino-steami-lib).

#include <STeaMi.h>
#include <SteamiBoard.h>
#include <SteamiDaplinkBridge.h>
#include <SteamiDaplinkFlash.h>

// --- Configuration ---
static constexpr int NB_LIGNES = 200;
static const char NOM_FICHIER[] = "SENSORS";
static const char EXTENSION[] = "CSV";

SteamiDaplinkBridge pont(Steami.wire());  // le bus I2C interne de la carte
SteamiDaplinkFlash fichier(pont);

// Tout le fichier : un en-tête de 33 octets et 200 lignes d'au plus 21 octets.
static uint8_t contenu[5120];

// Générateur pseudo-aléatoire simple (congruentiel linéaire), sur 31 bits.
static uint32_t graine = 12345;

uint32_t graineSuivante() {
  graine = (graine * 1103515245UL + 12345UL) & 0x7FFFFFFFUL;
  return graine;
}

// Découpe « id;temperature;humidite;pression » sur place. Faux sauf si la ligne a
// exactement 4 champs.
bool lireLigne(char* ligne, float& temperature, float& humidite, float& pression) {
  char* champs[4];
  size_t nombre = 0;
  char* champ = ligne;
  while (true) {
    if (nombre == 4) {
      return false;
    }
    champs[nombre++] = champ;
    char* separateur = strchr(champ, ';');
    if (separateur == nullptr) {
      break;
    }
    *separateur = '\0';
    champ = separateur + 1;
  }
  if (nombre != 4) {
    return false;
  }
  temperature = strtof(champs[1], nullptr);
  humidite = strtof(champs[2], nullptr);
  pression = strtof(champs[3], nullptr);
  return true;
}

// Avec la bibliothèque C par défaut (Newlib Nano), snprintf() n'écrit pas les
// flottants : dtostrf() les met en forme.
void ecrireStatistique(const char* titre, float minimum, float moyenne, float maximum) {
  char texteMin[12];
  char texteMoy[12];
  char texteMax[12];
  dtostrf(minimum, 7, 1, texteMin);
  dtostrf(moyenne, 7, 1, texteMoy);
  dtostrf(maximum, 7, 1, texteMax);
  Serial.print(titre);
  Serial.print(texteMin);
  Serial.print("  ");
  Serial.print(texteMoy);
  Serial.print("  ");
  Serial.println(texteMax);
}

void setup() {
  Serial.begin(115200);
  while (!Serial && millis() < 2000) {
    // Attendre jusqu'à 2 s que le port USB de l'ordinateur soit prêt, pour que les
    // messages ci-dessous ne soient pas perdus.
  }

  // --- Initialisation ---
  if (!fichier.begin()) {
    Serial.println("Pont DAPLink introuvable.");
    return;
  }
  Serial.print("WHO_AM_I du DAPLink Flash : 0x");
  Serial.println(pont.deviceId(), HEX);

  // --- Génération et écriture des mesures ---
  Serial.print("Écriture de ");
  Serial.print(NB_LIGNES);
  Serial.print(" lignes dans ");
  Serial.print(NOM_FICHIER);
  Serial.print('.');
  Serial.print(EXTENSION);
  Serial.println(" ...");
  if (!fichier.setFilename(NOM_FICHIER, EXTENSION)) {
    Serial.println("Nom de fichier refusé.");
    return;
  }
  if (!fichier.clearFlash()) {
    Serial.println("Échec de l'effacement : le fichier n'est pas vide.");
    return;
  }

  const char entete[] = "id;temperature;humidite;pression";
  if (fichier.writeLine(entete) != strlen(entete) + 1) {
    Serial.println("Échec de l'écriture (flash pleine ?).");
    return;
  }

  for (int numero = 0; numero < NB_LIGNES; ++numero) {
    const float temperature = 20.0f + static_cast<float>(graineSuivante() % 1000) / 100.0f;
    const float humidite = 30.0f + static_cast<float>(graineSuivante() % 4000) / 100.0f;
    const float pression = 990.0f + static_cast<float>(graineSuivante() % 5000) / 100.0f;

    char texteTemp[12];
    char texteHum[12];
    char textePres[12];
    dtostrf(temperature, 1, 1, texteTemp);
    dtostrf(humidite, 1, 1, texteHum);
    dtostrf(pression, 1, 1, textePres);

    // Un seul write() pour la ligne et son retour à la ligne : une seule commande du pont.
    char ligne[40];
    snprintf(ligne, sizeof(ligne), "%d;%s;%s;%s\n", numero, texteTemp, texteHum, textePres);
    if (fichier.write(ligne) != strlen(ligne)) {
      Serial.println("Échec de l'écriture (flash pleine ?).");
      return;
    }
  }
  Serial.println("Écriture terminée.");

  // --- Relecture et statistiques ---
  Serial.println("Relecture...");
  const size_t longueur = fichier.read(contenu, sizeof(contenu) - 1);
  contenu[longueur] = '\0';

  float sommeTemp = 0.0f;
  float sommeHum = 0.0f;
  float sommePres = 0.0f;
  float tempMin = 999.0f;
  float tempMax = -999.0f;
  float humMin = 999.0f;
  float humMax = -999.0f;
  float presMin = 9999.0f;
  float presMax = -9999.0f;
  int lignesDonnees = 0;
  int nombre = 0;

  // On saute l'en-tête et les lignes vides.
  char* ligne = reinterpret_cast<char*>(contenu);
  bool ligneEntete = true;
  while (ligne != nullptr) {
    char* retour = strchr(ligne, '\n');
    if (retour != nullptr) {
      *retour = '\0';
    }
    if (!ligneEntete && ligne[0] != '\0') {
      lignesDonnees++;
      float t = 0.0f;
      float h = 0.0f;
      float p = 0.0f;
      if (lireLigne(ligne, t, h, p)) {
        sommeTemp += t;
        sommeHum += h;
        sommePres += p;

        tempMin = min(tempMin, t);
        tempMax = max(tempMax, t);
        humMin = min(humMin, h);
        humMax = max(humMax, h);
        presMin = min(presMin, p);
        presMax = max(presMax, p);

        nombre++;
      }
    }
    ligneEntete = false;
    ligne = retour != nullptr ? retour + 1 : nullptr;
  }
  Serial.print(lignesDonnees);
  Serial.println(" lignes de données lues.");

  if (nombre == 0) {
    Serial.println("Aucune ligne de données pour calculer les statistiques.");
    return;
  }

  Serial.println();
  Serial.print("=== Statistiques (");
  Serial.print(nombre);
  Serial.println(" lignes) ===");
  Serial.println("               Min      Moy      Max");
  ecrireStatistique("Temp (°C) : ", tempMin, sommeTemp / nombre, tempMax);
  ecrireStatistique("Hum (%) :   ", humMin, sommeHum / nombre, humMax);
  ecrireStatistique("Pres (hPa) :", presMin, sommePres / nombre, presMax);
  Serial.println();
  Serial.print("Taille du fichier : ");
  Serial.print(longueur);
  Serial.println(" octets");
}

void loop() {}
