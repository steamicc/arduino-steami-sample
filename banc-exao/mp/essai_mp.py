"""Joue un programme ExAO en MicroPython sans personne : pages sur la console, appuis simulés.

A et B : broche du STM32 mise à 0 ; croix : sortie de l'expandeur mise à 0. Les étapes sont
(texte à voir à l'écran, attente en ms, bouton) ; bouton : a, u, d, l, r, 'x' (réponse automatique
300 ms après chaque signal) ou 'fin'.
"""

from time import ticks_diff, ticks_ms

import steami
from machine import Pin

debut = ticks_ms()
etapes = []
vues = []  # pages depuis la dernière étape
atteinte = None
tenu = None
depuis = 0
automatique = False
signal = None
_BITS = {'u': 7, 'd': 5, 'l': 6, 'r': 4}


def noter(*mots):
    print('@', ticks_diff(ticks_ms(), debut), *mots)


def _registre(registre, masque, haut):
    i2c = steami.Steami.i2c()
    lu = i2c.readfrom_mem(0x20, registre, 1)[0]
    i2c.writeto_mem(0x20, registre, bytes([lu | masque if haut else lu & ~masque & 0xFF]))


def _basculer(bouton, appuye):
    if bouton in 'ab':
        nom = 'A_BUTTON' if bouton == 'a' else 'B_BUTTON'
        if appuye:
            Pin(nom, Pin.OUT, value=0)
        else:
            Pin(nom, Pin.IN, Pin.PULL_UP)
        return
    masque = 1 << _BITS[bouton]
    if appuye:
        _registre(0x0A, masque, False)
    _registre(0x00, masque, not appuye)


def _suivre():
    global tenu, depuis, atteinte, signal, automatique
    maintenant = ticks_ms()
    if tenu:
        if ticks_diff(maintenant, depuis) >= 120:
            _basculer(tenu, False)
            tenu = None
        return
    bouton = None
    if signal is not None and ticks_diff(maintenant, signal) >= 300:
        signal = None
        bouton = 'a'
    elif etapes:
        texte, attente, suivant = etapes[0]
        if atteinte is None and any(texte in page for page in vues):
            atteinte = maintenant
        if atteinte is not None and ticks_diff(maintenant, atteinte) >= attente:
            etapes.pop(0)
            atteinte = None
            vues.clear()
            if suivant == 'fin':
                raise KeyboardInterrupt
            if suivant == 'x':
                automatique = True
                vues.append(texte)
                return
            bouton = suivant
    if bouton:
        noter('APPUI', bouton)
        _basculer(bouton, True)
        tenu = bouton
        depuis = ticks_ms()


class Boutons(steami.Buttons):
    def was_pressed(self, nom):
        _suivre()
        return super().was_pressed(nom)

    def is_pressed(self, nom):
        _suivre()
        return super().is_pressed(nom)


class Ecran(steami.Screen):
    _textes = ()

    def title(self, texte, *a, **k):
        super().title(texte, *a, **k)
        self._textes = [texte]

    def value(self, texte, *a, **k):
        super().value(texte, *a, **k)
        self._textes.append(str(texte))

    def subtitle(self, *textes, **k):
        super().subtitle(*textes, **k)
        self._textes.extend(textes)

    def show(self):
        super().show()
        page = '|'.join(self._textes)
        noter('PAGE', page)
        vues.append(page)
        if len(vues) > 4:
            vues.pop(0)


class Led(steami.Led):
    def on(self, couleur):
        super().on(couleur)
        _signaler('lumiere')


_ton = steami.tone


def _signaler(quoi):
    global signal
    if automatique:
        signal = ticks_ms()
    noter('SIGNAL', quoi)


def _tone(*a):
    _ton(*a)
    _signaler('son')


def jouer(*suite):
    """Lance main.py ; finit à l'étape « fin »."""
    etapes.extend(suite)
    steami.Buttons = Boutons
    steami.Screen = Ecran
    steami.Led = Led
    steami.tone = _tone
    noter('DEMARRAGE')
    try:
        import main  # noqa: F401
    except KeyboardInterrupt:
        pass
    finally:
        if tenu:
            _basculer(tenu, False)
    print('@ 0 TERMINE')
