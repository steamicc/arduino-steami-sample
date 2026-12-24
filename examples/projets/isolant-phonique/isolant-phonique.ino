// Petit projet : quel matériau arrête le mieux le bruit ?
//
// Compare des matériaux avec le microphone. Mettre un son régulier (une enceinte,
// un réveil) à une distance fixe, puis :
//
// 1. A mesure le bruit sans rien : c'est la référence ;
// 2. entourer la source d'un matériau, puis B mesure de nouveau. Une barre
//    montre combien de décibels il a retirés ;
// 3. recommencer avec un autre matériau : l'écran garde les six dernières
//    barres.
//
// Chaque mesure dure trois secondes et donne une moyenne, car le niveau varie
// sans cesse. Seule la différence compte : le niveau lui-même n'est qu'une
// estimation, sans étalonnage. 10 dB de moins, c'est un son qui paraît à peu
// près deux fois moins fort.
//
// Pour aller plus loin : mesurer trois fois le même matériau, pour voir si le
// résultat se répète.
//
// Matériel : le microphone, l'écran et les boutons A et B de la carte, sur
// toutes les révisions. Une source de bruit et des matériaux : mousse, carton,
// tissu, papier bulle...

#include <SteamiScreen.h>
#include <SteamiButtons.h>
#include <SteamiMicrophone.h>

const unsigned long DUREE_MS = 3000;
const int BARRES = 6;

SteamiScreen ecran;
SteamiButtons boutons;
SteamiMicrophone micro;

float reference = NAN;  // le niveau sans rien, en dB ; NAN avant la mesure
float ecarts[BARRES];   // les décibels retirés par chaque matériau
int nombreEcarts = 0;
int numero = 0;  // celui du dernier matériau

// Le niveau moyen, en dB, pendant DUREE_MS ; NAN sans réponse du micro.
float mesurer(const char* titre) {
  ecran.clear();
  ecran.title(titre);
  ecran.text("Chut...", SteamiAt::CENTER, STEAMI_YELLOW, 2);
  ecran.show();
  delay(500);  // laisser passer le bruit du bouton
  float somme = 0;
  int nombre = 0;
  unsigned long debut = millis();
  while (millis() - debut < DUREE_MS) {
    somme += micro.read();
    nombre++;
    delay(50);
  }
  return somme / nombre;
}

void signalerPanne() {
  Serial.println("Le microphone ne répond pas");
  ecran.clear();
  ecran.text("Pas de mesure");
  ecran.show();
  delay(1500);
}

float plusGrandEcart() {
  float plusGrand = ecarts[0];
  for (int i = 1; i < nombreEcarts; i++) {
    plusGrand = max(plusGrand, ecarts[i]);
  }
  return plusGrand;
}

void dessinerBarres() {
  int cx = ecran.centerX();
  int largeur = ecran.width() / 10;
  int bas = ecran.centerY() + ecran.height() / 5;
  int echelle = ecran.height() * 4 / 10;  // hauteur d'une barre de 30 dB
  ecran.line(cx - 3 * largeur, bas, cx + 3 * largeur, bas);
  float plusGrand = plusGrandEcart();
  for (int i = 0; i < nombreEcarts; i++) {
    int hauteur = constrain(ecarts[i], 0.0f, 30.0f) * echelle / 30;
    // Le meilleur matériau est en vert
    SteamiRgb couleur = ecarts[i] == plusGrand ? STEAMI_GREEN : STEAMI_YELLOW;
    int x = cx + (i - 3) * largeur;
    ecran.rect(x + 2, bas - hauteur, largeur - 4, hauteur, couleur, true);
  }
}

void afficher() {
  char texte[32];
  ecran.clear();
  if (isnan(reference)) {
    ecran.title("Isolant");
    ecran.text("A : sans rien");
    ecran.show();
    return;
  }
  snprintf(texte, sizeof(texte), "Réf. %d dB", (int)lrintf(reference));
  ecran.title(texte);
  dessinerBarres();
  if (nombreEcarts > 0) {
    int retires = lrintf(ecarts[nombreEcarts - 1]);
    snprintf(texte, sizeof(texte), "No %d : %d dB", numero, -retires);
    ecran.subtitle(texte);
  } else {
    ecran.subtitle("B : avec isolant", STEAMI_RED);
  }
  ecran.show();
}

// Range l'écart à la suite ; quand tout est plein, le plus ancien s'en va.
void ajouterEcart(float ecart) {
  if (nombreEcarts == BARRES) {
    for (int i = 1; i < BARRES; i++) {
      ecarts[i - 1] = ecarts[i];
    }
    nombreEcarts--;
  }
  ecarts[nombreEcarts] = ecart;
  nombreEcarts++;
}

void mesurerReference() {
  float niveau = mesurer("Sans rien");
  if (isnan(niveau)) {  // garder la référence d'avant
    signalerPanne();
  } else {
    reference = niveau;
    nombreEcarts = 0;
    numero = 0;
    Serial.print("Référence : ");
    Serial.print(reference, 1);
    Serial.println(" dB");
  }
  afficher();
}

void mesurerMateriau() {
  float ecart = reference - mesurer("Avec isolant");
  if (isnan(ecart)) {
    signalerPanne();
  } else {
    ajouterEcart(ecart);
    numero++;
    Serial.print("Matériau ");
    Serial.print(numero);
    Serial.print(" : ");
    Serial.print(ecart, 1);
    Serial.println(" dB de moins");
  }
  afficher();
}

void setup() {
  Serial.begin(115200);
  ecran.begin();
  boutons.begin();
  micro.begin();
  afficher();
  Serial.println("A : mesurer sans rien, puis B : avec un matériau");
}

void loop() {
  if (boutons.wasPressed(SteamiButton::A)) {
    mesurerReference();
  }
  if (boutons.wasPressed(SteamiButton::B) && !isnan(reference)) {
    mesurerMateriau();
  }
  delay(50);
}
