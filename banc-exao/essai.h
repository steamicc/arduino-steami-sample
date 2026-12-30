// Essai ExAO à distance : inclus en tête de releve.h, dans des copies des croquis.
// Il journalise les pages de l'écran (« @ ms PAGE ... ») et simule les boutons au niveau des
// broches : A et B sur le STM32, la croix sur l'expandeur MCP23009E (sortie basse 120 ms). Le
// pilote de la bibliothèque lit donc la croix comme d'habitude, par le bus I2C.
//
// Port série : a b u d l r = un appui ; x = réponse automatique 300 ms après chaque signal.
#pragma once
#include <IWatchdog.h>
#include <SteamiBoard.h>
#include <SteamiButtons.h>
#include <SteamiLed.h>
#include <SteamiScreen.h>

// Écrit par morceaux de 32 octets vidés : le cœur 3.1.0 peut répéter des blocs de 64 octets.
inline void noterEssai(const char* mot, const String& reste = String()) {
  char tete[40];
  snprintf(tete, sizeof(tete), "@ %lu %s ", static_cast<unsigned long>(millis()), mot);
  Serial.flush();
  Serial.print(tete);
  Serial.flush();
  for (unsigned int i = 0; i < reste.length(); i += 32) {
    Serial.print(reste.substring(i, i + 32));
    Serial.flush();
  }
  Serial.println();
  Serial.flush();
}

struct EtatEssai {
  bool automatique = false;
  bool prevu = false;  // un appui sur A suit le signal
  uint32_t signal = 0;
  char tenu = 0;  // bouton tenu
  uint32_t depuis = 0;
};
inline EtatEssai etatEssai;

inline bool registreEssai(uint8_t registre, uint8_t masque, bool haut) {
  auto& bus = Steami.wire();
  bus.beginTransmission(0x20);
  bus.write(registre);
  if (bus.endTransmission(false) != 0 || bus.requestFrom(0x20, 1) != 1) {
    return false;
  }
  const uint8_t lu = bus.read();
  bus.beginTransmission(0x20);
  bus.write(registre);
  bus.write(static_cast<uint8_t>(haut ? lu | masque : lu & ~masque));
  return bus.endTransmission() == 0;
}

inline void basculerEssai(char bouton, bool appuye) {
  if (bouton == 'a' || bouton == 'b') {
    const int broche = bouton == 'a' ? A_BUTTON : B_BUTTON;
    if (appuye) {
      digitalWrite(broche, LOW);
      pinMode(broche, OUTPUT);
      digitalWrite(broche, LOW);
    } else {
      pinMode(broche, INPUT_PULLUP);
    }
    return;
  }
  const uint8_t bit = bouton == 'u' ? 7 : bouton == 'd' ? 5 : bouton == 'l' ? 6 : 4;
  bool bon = true;
  if (appuye) {
    bon = registreEssai(0x0A, 1U << bit, false);  // OLAT : niveau bas
  }
  bon = registreEssai(0x00, 1U << bit, !appuye) && bon;  // IODIR : 0 = sortie
  if (!bon) {
    noterEssai("ERREUR", "expandeur");
  }
}

// À chaque lecture d'un bouton par le croquis.
inline void suivreEssai() {
  EtatEssai& e = etatEssai;
  if (e.tenu != 0) {
    if (millis() - e.depuis >= 120) {
      basculerEssai(e.tenu, false);
      e.tenu = 0;
    }
    return;
  }
  char bouton = 0;
  if (e.prevu && millis() - e.signal >= 300) {
    e.prevu = false;
    bouton = 'a';
  } else if (Serial.available() > 0) {
    const char lu = Serial.read();
    if (lu == 'x') {
      e.automatique = true;
      noterEssai("AUTO");
    } else if (lu != 0 && strchr("abudlr", lu) != nullptr) {
      bouton = lu;
    }
  }
  if (bouton != 0) {
    noterEssai("APPUI", String(bouton));
    basculerEssai(bouton, true);
    e.tenu = bouton;
    e.depuis = millis();
  }
}

inline void signalerEssai(const char* quoi) {
  if (etatEssai.automatique) {
    etatEssai.prevu = true;
    etatEssai.signal = millis();
  }
  noterEssai("SIGNAL", quoi);
}

class BoutonsEssai : public SteamiButtons {
 public:
  bool wasPressed(SteamiButton b) {
    suivreEssai();
    return SteamiButtons::wasPressed(b);
  }
  bool isPressed(SteamiButton b) {
    suivreEssai();
    return SteamiButtons::isPressed(b);
  }
};

class EcranEssai : public SteamiScreen {
 public:
  bool begin() {
    const bool ok = SteamiScreen::begin();
    noterEssai("DEMARRAGE", String(RCC->CSR, HEX));
    return ok;
  }
  void clear() {
    SteamiScreen::clear();
    _page = "";
  }
  template <typename... A>
  void title(const char* s, A... a) {
    SteamiScreen::title(s, a...);
    _page = s;
  }
  template <typename... A>
  void value(const char* s, A... a) {
    SteamiScreen::value(s, a...);
    _page += "|";
    _page += s;
  }
  void subtitle(const char* l1, const char* l2 = nullptr, const char* l3 = nullptr) {
    SteamiScreen::subtitle(l1, l2, l3);
    for (const char* l : {l1, l2, l3}) {
      if (l != nullptr) {
        _page += "|";
        _page += l;
      }
    }
  }
  void show() {
    SteamiScreen::show();
    noterEssai("PAGE", _page);
  }

 private:
  String _page;
};

class LedEssai : public SteamiLed {
 public:
  void on(Color c) {
    SteamiLed::on(c);
    signalerEssai("lumiere");
  }
};

inline void tonEssai(uint8_t broche, unsigned int frequence, unsigned long duree) {
  tone(broche, frequence, duree);
  signalerEssai("son");
}

// Le vrai chien de garde, et le plus long intervalle entre deux recharges.
class ChienEssai {
 public:
  void begin(uint32_t us) {
    IWatchdog.begin(us);
    _dose = false;
    _dernier = _rapport = millis();
    noterEssai("CHIEN_MARCHE");
  }
  void set(uint32_t us) {
    noter();
    IWatchdog.set(us);
    _dose = us < 10000000;
    _dernier = millis();
  }
  void reload() {
    noter();
    IWatchdog.reload();
    _dernier = millis();
    if (_rapport != 0 && !_dose && millis() - _rapport >= 60000) {
      _rapport = millis();
      noterEssai("CHIEN", String("repos_ms=") + _max[0] + " dose_ms=" + _max[1]);
    }
  }
  bool isReset(bool effacer = false) {
    const bool oui = IWatchdog.isReset(effacer);
    noterEssai("RESET_CHIEN", oui ? "1" : "0");
    return oui;
  }

 private:
  void noter() {
    const uint32_t ecart = millis() - _dernier;
    if (_dernier != 0 && ecart > _max[_dose]) {
      _max[_dose] = ecart;
    }
  }
  bool _dose = false;
  uint32_t _dernier = 0;
  uint32_t _rapport = 0;
  uint32_t _max[2] = {0, 0};
};
inline ChienEssai chienEssai;

#define SteamiButtons BoutonsEssai
#define SteamiScreen EcranEssai
#define SteamiLed LedEssai
#define IWatchdog chienEssai
#define tone(broche, frequence, duree) tonEssai(broche, frequence, duree)
