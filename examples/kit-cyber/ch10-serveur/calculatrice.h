// Mini-interpréteur du serveur de la calculatrice à distance (kit cybersécurité, chapitres 10 et 12).
//
// D'après le livret du kit cybersécurité Vittascience, CC BY-NC-SA.
// Il joue le rôle du `exec('resultat = ' + texte)` du programme MicroPython : le texte reçu est un
// calcul sur la première ligne, puis une instruction par ligne. Ce fichier est identique dans les
// dossiers ch10-serveur et ch12-serveur ; il ne dépend pas de la carte (il se compile aussi sur un
// ordinateur, pour être testé).
//
// Calcul (première ligne), comme Python :
//   somme   : produit (('+' | '-') produit)*
//   produit : unaire (('*' | '/') unaire)*
//   unaire  : ('+' | '-') unaire | atome
//   atome   : entier | '(' somme ')'
// Les espaces sont permis entre les éléments. Un entier n'a pas de zéro au début (`07` est refusé,
// comme en Python). Une division rend un décimal (`6/2` donne 3.0), les autres opérations sur des
// entiers rendent un entier. Tout le reste (`**`, `//`, `%`, point décimal, lettres, virgule)
// est refusé.
//
// Limites : entiers sur 64 bits (un dépassement est refusé, alors que Python continue avec de très
// grands entiers), 16 niveaux de parenthèses ou de signes unaires imbriqués, une division par zéro
// ou un résultat décimal infini est refusé. Aucune allocation, aucune exception : une expression
// fausse, vide ou trop imbriquée donne `false`, jamais un blocage.
//
// Instructions (lignes suivantes), seulement ces trois formes :
//   steami_screen.face('visage')    (guillemets simples ou doubles)
//   steami_screen.show()
//   steami_screen.clear()
// Une ligne vide ne fait rien. Toute autre ligne est inconnue : le serveur répond `erreur`.

#pragma once

#include <stddef.h>
#include <string.h>
#include <cmath>

namespace calculatrice {

const int PROFONDEUR_MAX = 16;

// Un nombre de Python : entier, ou décimal quand une division a eu lieu.
struct Nombre {
  bool decimal = false;
  long long entier = 0;
  double reel = 0;
};

class Analyseur {
 public:
  Analyseur(const char* debut, size_t longueur) : p_(debut), fin_(debut + longueur) {}

  // Vrai si tout le texte est un calcul valide ; le résultat est alors dans `r`.
  bool evaluer(Nombre& r) {
    r = somme();
    espaces();
    if (r.decimal && !std::isfinite(r.reel)) {
      ok_ = false;
    }
    return ok_ && p_ == fin_;
  }

 private:
  const char* p_;
  const char* fin_;
  int profondeur_ = 0;
  bool ok_ = true;

  static double reel(const Nombre& n) { return n.decimal ? n.reel : (double)n.entier; }
  static bool nul(const Nombre& n) { return n.decimal ? n.reel == 0 : n.entier == 0; }

  void espaces() {
    while (p_ < fin_ && *p_ == ' ') {
      p_++;
    }
  }

  // Entre dans un niveau d'imbrication ; faux (et calcul refusé) au-delà de la limite.
  bool entrer() {
    if (++profondeur_ > PROFONDEUR_MAX) {
      ok_ = false;
    }
    return ok_;
  }

  Nombre calculer(char op, const Nombre& a, const Nombre& b) {
    Nombre r;
    if (!ok_) {
      return r;
    }
    if (op == '/') {
      if (nul(b)) {
        ok_ = false;
        return r;
      }
      r.decimal = true;
      r.reel = reel(a) / reel(b);
    } else if (!a.decimal && !b.decimal) {
      bool depasse = op == '+'   ? __builtin_add_overflow(a.entier, b.entier, &r.entier)
                     : op == '-' ? __builtin_sub_overflow(a.entier, b.entier, &r.entier)
                                 : __builtin_mul_overflow(a.entier, b.entier, &r.entier);
      ok_ = !depasse;
    } else {
      r.decimal = true;
      r.reel = op == '+' ? reel(a) + reel(b) : op == '-' ? reel(a) - reel(b) : reel(a) * reel(b);
    }
    return r;
  }

  Nombre somme() {
    Nombre a = produit();
    for (;;) {
      espaces();
      if (!ok_ || p_ >= fin_ || (*p_ != '+' && *p_ != '-')) {
        return a;
      }
      char op = *p_++;
      a = calculer(op, a, produit());
    }
  }

  Nombre produit() {
    Nombre a = unaire();
    for (;;) {
      espaces();
      if (!ok_ || p_ >= fin_ || (*p_ != '*' && *p_ != '/')) {
        return a;
      }
      char op = *p_++;
      a = calculer(op, a, unaire());
    }
  }

  Nombre unaire() {
    espaces();
    if (p_ < fin_ && (*p_ == '+' || *p_ == '-')) {
      char signe = *p_++;
      Nombre a;
      if (entrer()) {
        a = unaire();
        profondeur_--;
      }
      if (signe == '-' && ok_) {
        if (a.decimal) {
          a.reel = -a.reel;
        } else if (a.entier == -__LONG_LONG_MAX__ - 1) {
          ok_ = false;
        } else {
          a.entier = -a.entier;
        }
      }
      return a;
    }
    return atome();
  }

  Nombre atome() {
    Nombre a;
    espaces();
    if (!ok_ || p_ >= fin_) {
      ok_ = false;
    } else if (*p_ == '(') {
      p_++;
      if (entrer()) {
        a = somme();
        profondeur_--;
        espaces();
        if (p_ < fin_ && *p_ == ')') {
          p_++;
        } else {
          ok_ = false;
        }
      }
    } else if (*p_ >= '0' && *p_ <= '9') {
      const char* debut = p_;
      while (p_ < fin_ && *p_ >= '0' && *p_ <= '9') {
        int chiffre = *p_++ - '0';
        if (__builtin_mul_overflow(a.entier, 10LL, &a.entier) ||
            __builtin_add_overflow(a.entier, (long long)chiffre, &a.entier)) {
          ok_ = false;
          break;
        }
      }
      if (*debut == '0' && p_ - debut > 1 && a.entier != 0) {
        ok_ = false;  // `07` : zéro au début, refusé par Python
      }
    } else {
      ok_ = false;
    }
    return a;
  }
};

// Calcule le texte `texte[0..longueur-1]`. Vrai si c'est un calcul valide.
inline bool evaluer(const char* texte, size_t longueur, Nombre& resultat) {
  Analyseur analyseur(texte, longueur);
  return analyseur.evaluer(resultat);
}

// Ce qu'une ligne d'instruction demande.
enum class Genre { RIEN, VISAGE, AFFICHER, EFFACER, INCONNUE };

struct Commande {
  Genre genre = Genre::INCONNUE;
  char visage[16] = "";  // nom du visage de `steami_screen.face('nom')`
};

inline bool egale(const char* ligne, size_t n, const char* modele) {
  return n == strlen(modele) && memcmp(ligne, modele, n) == 0;
}

// Reconnaît une ligne d'instruction (voir la liste en tête de fichier).
inline Commande reconnaitre(const char* ligne, size_t n) {
  Commande c;
  static const char DEBUT_VISAGE[] = "steami_screen.face(";
  const size_t d = sizeof(DEBUT_VISAGE) - 1;
  if (n == 0) {
    c.genre = Genre::RIEN;
  } else if (egale(ligne, n, "steami_screen.show()")) {
    c.genre = Genre::AFFICHER;
  } else if (egale(ligne, n, "steami_screen.clear()")) {
    c.genre = Genre::EFFACER;
  } else if (n > d + 3 && memcmp(ligne, DEBUT_VISAGE, d) == 0 && ligne[n - 1] == ')' &&
             (ligne[d] == '\'' || ligne[d] == '"') && ligne[n - 2] == ligne[d]) {
    size_t longueur = n - 2 - (d + 1);  // le nom entre les guillemets
    bool lettres = longueur < sizeof(c.visage);
    for (size_t i = 0; lettres && i < longueur; i++) {
      lettres = ligne[d + 1 + i] >= 'a' && ligne[d + 1 + i] <= 'z';
    }
    if (lettres) {
      memcpy(c.visage, ligne + d + 1, longueur);
      c.visage[longueur] = '\0';
      c.genre = Genre::VISAGE;
    }
  }
  return c;
}

}  // namespace calculatrice
