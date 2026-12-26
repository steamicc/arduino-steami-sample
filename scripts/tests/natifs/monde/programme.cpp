// SPDX-License-Identifier: GPL-3.0-or-later
// A whole sketch of examples/exao/ (SKETCH, a path between quotes) as a library loaded by
// ../../exao_monde.py.

#include SKETCH

#define EXPORTED extern "C" __attribute__((visibility("default")))

EXPORTED void run(const Hooks* hooks, const volatile int* over) {
  World::hooks = hooks;
  World::over = over;
  try {
    setup();
    while (true) loop();
  } catch (const End&) {
  }
}

#ifdef INVERSE_CARRE
bool DistanceRapide::regler() { return World::call(&Hooks::set_fast); }
int DistanceRapide::lire() { return World::call(&Hooks::distance); }

// The calculations alone.
EXPORTED void mean(const double* values, int n, double* results) {
  moyenneEtEcart(values, n, results[0], results[1]);
}

EXPORTED const char* refusal(const double* values, int n, double mean, double deviation) {
  return refusLumiere(values, n, mean, deviation);
}

EXPORTED void columns(double light, double background, double mm, char* text) {
  Point c;
  calculer(light, background, mm, c);
  sprintf(text, "%s;%s;%s;%s;%ld", c.distance, c.lumiere, c.fond, c.corrigee, c.produit);
}
#endif
