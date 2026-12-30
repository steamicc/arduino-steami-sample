#!/usr/bin/env python3
"""Joue les essais ExAO à distance sur une V1c, avec une seconde carte en émulateur Jacdac.

    python3 banc-exao/piloter.py ETAPE --carte PORT [--emulateur PORT] [--firmware BIN]

Étapes : sauver, fichiers (M → A → M et A → M, quatre programmes), arrosage (une heure),
televerser, rendre. Demande pyserial et mpremote. Chaque ligne reçue est datée dans
banc-exao/releves/. Une étape s'arrête à la première erreur et finit par « OK » ou « ÉCHEC ».
"""

import argparse
import contextlib
import datetime
import hashlib
import json
import os
import re
import subprocess
import sys
import time
import traceback
from pathlib import Path

ICI = Path(__file__).resolve().parent
RELEVES = ICI / 'releves'
MP = ICI / 'mp'
BIN = ICI / 'bin'
FIRMWARE_SHA = '680a014e3ed1755a8ee215b638e180e28fa3aa3fc8330b45d8a8aba8d058c94f'
SAUVE = RELEVES / 'sauvegarde.csv'
SAUVE_INFO = RELEVES / 'sauvegarde.json'
JOURNAL = None
T0 = time.monotonic()

# Jacdac : une carte d'essai seule suffit pour les fichiers ; l'émulateur sert ensuite.
MODULES = {'station-meteo': ['env', 'magnet', 'light'], 'assechement-sol': ['moisture']}
# Les étapes de chaque programme : (texte à l'écran, attente en ms, bouton).
DEBUT, REPRISE = 'A : démarrer', 'Reprise : '
ETAPES = {
    'temps-reaction': [(DEBUT, 1000, 'x'), (DEBUT, 1000, 'a'), ('moyenne', 1000, 'fin')],
    'acceleration-corps': [(DEBUT, 1000, 'a'), ('maximum', 500, 'fin')],
}
# La croix, puis une série en lumière et distrait : (bouton, page attendue).
CROIX = [('r', 'Lumière|--|A : démarrer|distrait : non'), ('l', 'Son|--|A : démarrer|distrait : non'),
         ('u', 'Son|--|A : démarrer|distrait : oui'), ('d', 'Son|--|A : démarrer|distrait : non'),
         ('l', 'Lumière|--|A : démarrer|distrait : non'), ('u', 'Lumière|--|A : démarrer|distrait : oui')]


class Echec(Exception):
    pass


def dire(*mots):
    texte = ' '.join(str(m) for m in mots)
    ligne = f'{time.monotonic() - T0:9.3f} {texte}'
    if not texte.startswith('  > '):
        print(ligne, flush=True)
    if JOURNAL:
        JOURNAL.write(ligne + '\n')
        JOURNAL.flush()


def exiger(vrai, message):
    if not vrai:
        raise Echec(message)


# --- La carte ------------------------------------------------------------------------------


def numero(port):
    from serial.tools import list_ports

    vrai = os.path.realpath(port)
    for info in list_ports.comports():
        if os.path.realpath(info.device) == vrai and info.serial_number:
            return info.serial_number
    raise Echec(f'pas de numéro de série USB pour {port}')


def volume(serie):
    """Le volume DAPLink de cette carte, d'après l'Unique ID de DETAILS.TXT ; None s'il est absent."""
    trouves = []
    for racine in (Path('/run/media') / os.environ['USER'], Path('/media') / os.environ['USER']):
        with contextlib.suppress(OSError):
            for v in racine.iterdir():
                with contextlib.suppress(OSError):
                    if f'Unique ID: {serie}' in (v / 'DETAILS.TXT').read_text(errors='replace').splitlines():
                        trouves.append(v)
    exiger(len(trouves) < 2, f'deux volumes pour {serie}')
    return trouves[0] if trouves else None


class Carte:
    def __init__(self, port):
        self.port, self.serie = port, numero(port)
        self.port_serie, self.reste, self.lignes = None, b'', []

    def ouvrir(self):
        import serial

        fin = time.monotonic() + 15
        while self.port_serie is None:
            try:
                self.port_serie = serial.Serial(self.port, 115200, timeout=0)
            except OSError:
                exiger(time.monotonic() < fin, f'port {self.port} absent')
                time.sleep(0.2)

    def fermer(self):
        if self.port_serie:
            self.port_serie.close()
        self.port_serie, self.reste = None, b''

    def flasher(self, binaire, apres_copie=None):
        """Copie sur le volume, attend son départ puis son retour, et refuse un FAIL.TXT."""
        binaire = Path(binaire)
        v = volume(self.serie)
        exiger(v is not None, 'volume STeaMi absent')
        self.fermer()
        dire('téléversement de', binaire.name)
        debut = time.monotonic()
        with open(binaire, 'rb') as source, open(v / binaire.name, 'wb') as copie:
            copie.write(source.read())
            copie.flush()
            os.fsync(copie.fileno())
        parti, fin = False, time.monotonic() + 90
        while True:
            v = volume(self.serie)
            if v is None:
                parti = True
            elif parti:
                break
            exiger(time.monotonic() < fin, 'le volume n’est pas revenu' if parti else 'le volume n’est pas parti')
            time.sleep(0.05)
        echec = v / 'FAIL.TXT'
        exiger(not echec.exists(), 'FAIL.TXT : ' + (echec.read_text(errors='replace') if echec.exists() else ''))
        dire(f'téléversement fini en {time.monotonic() - debut:.1f} s, sans FAIL.TXT')

    def relancer(self):
        self.ouvrir()
        self.port_serie.break_condition = True
        time.sleep(1)
        self.port_serie.reset_input_buffer()
        self.reste, self.lignes = b'', []
        self.port_serie.break_condition = False

    def lire(self):
        """Ajoute les lignes reçues à self.lignes, sans attendre."""
        n = self.port_serie.in_waiting
        if n:
            self.reste += self.port_serie.read(n)
            *finies, self.reste = self.reste.split(b'\n')
            for brut in finies:
                ligne = brut.decode('utf-8', 'replace').strip('\r')
                dire('  >', ligne)
                self.lignes.append((time.monotonic(), ligne))
        else:
            time.sleep(0.005)

    def attendre(self, motif, delai, depuis=0):
        """La première ligne, à partir de `depuis`, où le motif se trouve ; rend son rang."""
        fin = time.monotonic() + delai
        while True:
            for i in range(depuis, len(self.lignes)):
                if re.search(motif, self.lignes[i][1]):
                    return i
            depuis = len(self.lignes)
            exiger(time.monotonic() < fin, f'« {motif} » pas vu en {delai} s')
            self.lire()

    def appuyer(self, bouton):
        self.port_serie.write(bouton.encode())

    def donnees(self):
        return mesures_console(t for _, t in self.lignes)


def mesures_console(lignes):
    """Les lignes de mesure de la console, même s'il y manque un caractère (un « ; » compris)."""
    return [t for t in lignes if ';' in t and (t[0].isdigit() or t[0] == ';')]


def comparer(fichier, console, colonnes, nom):
    """Chaque ligne du fichier est entière, et c'est celle de la console, dans le même ordre.

    La console peut avoir perdu 2 caractères au plus par ligne : ils sont comptés et notés. Un
    caractère en trop, changé ou déplacé, ou une ligne en plus ou en moins, est un échec.
    """
    exiger(len(fichier) == len(console), f'{nom} : {len(fichier)} lignes, console {len(console)}')
    perdus = touchees = 0
    for f, c in zip(fichier, console):
        exiger(f.count(';') == colonnes - 1 and f[:1].isdigit(), f'{nom} : ligne abîmée dans le fichier : {f!r}')
        reste = iter(f)
        manque = len(f) - len(c)
        exiger(all(x in reste for x in c) and manque <= 2, f'{nom} : fichier {f!r}, console {c!r}')
        if manque:
            perdus += manque
            touchees += 1
            dire(f'PERTE console {c!r}, fichier {f!r}')
    dire(f'{nom} : {len(fichier)} lignes, console : {perdus} caractères perdus sur {touchees} lignes')


def mpremote(carte, code, dossier=None, delai=300):
    """Lance du code sur la carte, et rend ses lignes."""
    carte.fermer()
    commande = ['mpremote', 'connect', carte.port]
    if dossier:
        commande += ['mount', str(dossier)]
    commande += ['exec', code]
    p = subprocess.run(commande, capture_output=True, text=True, timeout=delai)
    for ligne in p.stdout.splitlines() + p.stderr.splitlines():
        dire('  >', ligne)
    exiger(p.returncode == 0, 'mpremote : ' + p.stderr.strip()[-300:])
    return p.stdout.splitlines()


def dossier_mp(programme=None):
    """Le dossier à monter : le programme et les outils de l'essai."""
    d = ICI / 'tmp' / (programme or 'outils')
    d.mkdir(parents=True, exist_ok=True)
    for source in [MP / 'essai_mp.py', MP / 'fichier.py', *(MP / programme).glob('*.*py')] if programme else [MP / 'fichier.py']:
        (d / source.name).write_bytes(source.read_bytes())
    return d


def python(carte, firmware):
    """MicroPython sur la carte ; le démarrage doit répondre."""
    carte.flasher(firmware)
    for essai in range(5):  # le premier démarrage formate /flash
        time.sleep(3)
        try:
            lignes = mpremote(carte, "import sys; print('MP', sys.version)", delai=30)
        except (Echec, subprocess.TimeoutExpired) as erreur:
            dire('MicroPython pas prêt :', erreur)
            continue
        if any(l.startswith('MP ') for l in lignes):
            return
    raise Echec('MicroPython ne répond pas')


def lire_fichier(carte):
    """(nom, contenu) du fichier utilisateur, lu par MicroPython."""
    d = dossier_mp()
    lignes = mpremote(carte, "import fichier; fichier.sauver('/remote/lu.csv')", d)
    m = next(l for l in lignes if l.startswith('SAUVE ')).split()
    contenu = (d / 'lu.csv').read_bytes()
    exiger(hashlib.sha256(contenu).hexdigest() == m[3], 'lecture du fichier faussée')
    return m[1], contenu.decode()


def vider(carte):
    lignes = mpremote(carte, 'import fichier; fichier.vider()', dossier_mp())
    exiger('VIDE True 0' in lignes, 'fichier non vidé')


# --- Sauvegarde ------------------------------------------------------------------------------


def etape_sauver(a):
    """Sauve le fichier présent, l'écrit deux fois et exige deux lectures identiques."""
    exiger(not SAUVE_INFO.exists(), 'une sauvegarde existe déjà : ne pas l’écraser')
    python(a.carte, a.firmware)
    nom, contenu = lire_fichier(a.carte)
    nom2, contenu2 = lire_fichier(a.carte)
    exiger((nom, contenu) == (nom2, contenu2), 'deux lectures différentes')
    SAUVE.write_bytes(contenu.encode())
    somme = hashlib.sha256(contenu.encode()).hexdigest()
    SAUVE_INFO.write_text(json.dumps({'nom': nom, 'octets': len(contenu.encode()), 'sha256': somme}))
    dire('sauvegarde de', nom, len(contenu.encode()), 'octets, sha256', somme)


def etape_rendre(a):
    info = json.loads(SAUVE_INFO.read_text())
    python(a.carte, a.firmware)
    d = dossier_mp()
    (d / 'rendre.csv').write_bytes(SAUVE.read_bytes())
    nom, ext = info['nom'].split('.')
    lignes = mpremote(a.carte, f"import fichier; fichier.rendre('/remote/rendre.csv', {nom!r}, {ext!r}, "
                               f"{info['sha256']!r})", d)
    exiger(any(l.startswith('RENDU ') and l.endswith(' True') for l in lignes), 'restauration non vérifiée')
    dire('fichier rendu à l’identique :', info['nom'])


# --- Fichier passé d'un langage à l'autre ----------------------------------------------------


def entete_de(programme):
    source = (ICI.parent / 'examples/exao' / programme / f'{programme}.ino').read_text()
    return re.search(r'begin\(\s*"\w+",\s*"([^"]+)"', source).group(1)


def en_python(carte, programme, suite):
    """Joue le programme MicroPython ; rend les lignes de mesure de la console."""
    if programme in ('station-meteo', 'assechement-sol'):
        # « N min » n'est à l'écran que pendant le relevé.
        etapes = [] if suite else [(DEBUT, 4000, 'a')]
        etapes += [(' min', 130000, 'fin')]
    else:
        etapes = ETAPES[programme]
    lignes = mpremote(carte, f'import essai_mp; essai_mp.jouer(*{etapes!r})', dossier_mp(programme), 400)
    exiger(any('TERMINE' in l for l in lignes), 'programme MicroPython non terminé')
    exiger(not any('Autre fichier' in l for l in lignes), 'MicroPython : « Autre fichier »')
    return mesures_console(lignes)


def en_arduino(carte, programme, suite):
    """Téléverse et joue le croquis ; rend les lignes de mesure de la console."""
    carte.flasher(BIN / f'{programme}.bin')
    carte.relancer()
    if programme in ('station-meteo', 'assechement-sol'):
        if not suite:
            carte.attendre(re.escape(DEBUT), 60)
            time.sleep(4)
            carte.appuyer('a')
        i = carte.attendre(r'PAGE .* min', 90)
        fin = carte.lignes[i][0] + 130
        while time.monotonic() < fin:
            carte.lire()
    else:
        carte.attendre(re.escape(DEBUT), 60)
        if programme == 'temps-reaction':
            essai_croix(carte)
            carte.appuyer('x')
            time.sleep(0.5)
        carte.appuyer('a')
        carte.attendre('moyenne' if programme == 'temps-reaction' else 'maximum', 120)
        time.sleep(1)
        carte.lire()
    exiger(not any('Autre fichier' in t for _, t in carte.lignes), 'Arduino : « Autre fichier »')
    exiger(not any('sans fich' in t.lower() for _, t in carte.lignes), 'Arduino : « sans fichier »')
    return carte.donnees()


def essai_croix(carte):
    """Six appuis sur la croix, chacun suivi de la page attendue."""
    for bouton, page in CROIX:
        depuis = len(carte.lignes)
        time.sleep(0.6)
        carte.appuyer(bouton)
        i = carte.attendre('PAGE ', 5, depuis)
        vue = carte.lignes[i][1].split('PAGE ', 1)[1]
        dire(f'croix {bouton} : {vue}')
        exiger(vue == page, f'croix {bouton} : « {page} » attendu')
    exiger(not any('ERREUR' in t for _, t in carte.lignes), 'expandeur')


def controler(contenu, entete, series, programme):
    """Le fichier : l'en-tête une fois, puis chaque série, séparée par une ligne vide."""
    try:
        exiger(contenu.startswith(entete + '\n') and contenu.endswith('\n'), 'en-tête ou fin du fichier')
        # Croquis redémarré avant sa première mesure : une ligne vide suit l'en-tête, c'est voulu.
        corps = contenu[len(entete) + 1:-1].removeprefix('\n')
        blocs = [b.split('\n') for b in corps.split('\n\n')]
        exiger(len(blocs) == len(series), f'{len(blocs)} séries dans le fichier, {len(series)} jouées')
        for i, (bloc, serie) in enumerate(zip(blocs, series)):
            exiger(serie, 'série vide')
            comparer(bloc, serie, entete.count(';') + 1, f'{programme}, série {i + 1}')
    except Echec:
        console = '\n\n'.join('\n'.join(s) for s in series)
        (RELEVES / f'ecart-{programme}.txt').write_text(f'--- console\n{console}\n--- fichier\n{contenu}')
        raise
    dire(f'{programme} : fichier entier et conforme à la console, {len(contenu)} octets')


def etape_fichiers(a):
    exiger(SAUVE_INFO.exists(), 'faire d’abord l’étape sauver')
    python(a.carte, a.firmware)
    choix = a.programme or ['temps-reaction', 'acceleration-corps', 'station-meteo', 'assechement-sol']
    for programme in choix:
        entete = entete_de(programme)
        brancher(a, MODULES.get(programme, []))
        dire('===', programme, ': MicroPython, Arduino, MicroPython')
        vider(a.carte)
        m = en_python(a.carte, programme, False)
        controler(lire_fichier(a.carte)[1], entete, [m], programme)
        c = en_arduino(a.carte, programme, True)
        python(a.carte, a.firmware)
        controler(lire_fichier(a.carte)[1], entete, [m, c], programme)
        dire('===', programme, ': Arduino, MicroPython')
        vider(a.carte)
        c = en_arduino(a.carte, programme, False)
        python(a.carte, a.firmware)
        m = en_python(a.carte, programme, True)
        controler(lire_fichier(a.carte)[1], entete, [c, m], programme)


# --- Émulateur -------------------------------------------------------------------------------


def brancher(a, modules):
    """Vide l'émulateur, puis branche ces modules. Rend leurs identifiants."""
    if not modules:
        if a.emu:
            a.emu.command('reset')
        return {}
    exiger(a.emu, '--emulateur est nécessaire')
    a.emu.command('reset')
    ids = {m: a.emu.command(f'plug {m}')['id'] for m in modules}
    for commande in ({'env': 'climate {} 21.5 48', 'light': 'level {} 40', 'moisture': 'level {} 42'}.get(m, '').format(i)
                     for m, i in ids.items()):
        if commande:
            a.emu.command(commande)
    dire('émulateur :', ids)
    return ids


def relais_ferme(a, ids):
    # Une réponse perdue sur le port série de l'émulateur n'arrête pas un essai d'une heure.
    for essai in range(3):
        try:
            return a.emu.command(f"state {ids['relay']}")['registers']['1:001'] != '00'
        except Exception as erreur:
            dire('émulateur :', erreur)
            if essai == 2:
                raise
            time.sleep(0.3)


# --- Arrosage --------------------------------------------------------------------------------


def demarrer_arrosage(a, ids):
    a.carte.flasher(BIN / 'arrosage.bin')
    a.carte.relancer()
    a.carte.attendre('CHIEN_MARCHE', 60)
    dire([t for _, t in a.carte.lignes if 'RESET_CHIEN' in t or 'Programme bloqué' in t])
    a.carte.attendre(re.escape(DEBUT), 10)
    exiger(not relais_ferme(a, ids), 'relais fermé après le démarrage')
    time.sleep(3)
    a.carte.appuyer('a')
    a.carte.attendre('APPUI a', 5)


def etape_arrosage(a):
    exiger(SAUVE_INFO.exists(), 'faire d’abord l’étape sauver')
    ids = brancher(a, ['relay', 'moisture'])
    python(a.carte, a.firmware)
    vider(a.carte)
    (dossier_mp() / 'releve.py').write_bytes((MP / 'arrosage/releve.py').read_bytes())
    lignes = mpremote(a.carte, 'import fichier; fichier.remplir_arrosage(12500)', dossier_mp(), 300)
    exiger(any(l.startswith('REMPLI') and l.endswith('True') for l in lignes), 'fichier non rempli')
    _, avant = lire_fichier(a.carte)
    dire('ARROSE.CSV commencé en MicroPython :', len(avant), 'octets')
    niveau = 10
    a.emu.command(f"level {ids['moisture']} {niveau}")
    demarrer_arrosage(a, ids)
    c, vues, ferme, fermetures, sonde = a.carte, len(a.carte.lignes), False, [], 0
    fin = time.monotonic() + a.duree
    while time.monotonic() < fin:
        c.lire()
        if time.monotonic() - sonde >= 0.25:
            sonde = time.monotonic()
            if relais_ferme(a, ids) != ferme:
                ferme = not ferme
                fermetures.append(sonde)
                dire('relais', 'fermé' if ferme else 'ouvert')
        for _, t in c.lignes[vues:]:
            exiger('RESET_CHIEN' not in t and 'DEMARRAGE' not in t, f'la carte a redémarré : {t}')
            exiger('sans fichier' not in t and 'fichier plein' not in t, f'écriture refusée : {t}')
            if re.match(r'\d+;[^;]*;1;\d+$', t):
                niveau += 3
                a.emu.command(f"level {ids['moisture']} {niveau}")
        vues = len(c.lignes)
    durees = [round(o - f, 1) for f, o in zip(fermetures[::2], fermetures[1::2])]
    c.appuyer('a')
    c.attendre('A : démarrer', 30, vues)
    fin = time.monotonic() + 5
    while time.monotonic() < fin:
        c.lire()
    exiger(not relais_ferme(a, ids), 'relais fermé en pause')
    mesures = c.donnees()
    dire(f'{a.duree} s sans redémarrage, {len(mesures)} lignes, {len(durees)} doses, relais fermé (s) : {durees}')
    chien = [t for _, t in c.lignes if ' CHIEN ' in t]
    dire('plus long intervalle entre deux recharges :', chien[-1] if chien else 'aucun rapport')
    python(a.carte, a.firmware)
    _, apres = lire_fichier(a.carte)
    exiger(apres.startswith(avant + '\n') and apres.endswith('\n'), 'ARROSE.CSV : début modifié ou fin coupée')
    comparer(apres[len(avant) + 1:-1].split('\n'), mesures, 4, 'ARROSE.CSV, suite d’Arduino')
    dire('ARROSE.CSV :', len(apres), 'octets')


# --- Téléversement pendant que le chien de garde tourne ------------------------------------------


def etape_televerser(a):
    exiger(SAUVE_INFO.exists(), 'faire d’abord l’étape sauver')
    ids = brancher(a, ['relay', 'moisture'])
    a.emu.command(f"level {ids['moisture']} 10")
    python(a.carte, a.firmware)
    vider(a.carte)
    fichier = ''
    for tour in range(a.tours):
        for dose in (False, True):
            for cible in ('croquis', 'MicroPython'):
                quand = 'pendant une dose' if dose else 'hors d’une dose'
                dire(f'=== {tour + 1}/{a.tours}, {cible}, {quand}')
                demarrer_arrosage(a, ids)
                a.carte.attendre('Pompe : marche', 40)
                if dose:
                    time.sleep(0.5)
                else:
                    a.carte.attendre(r'Doses : 1', 20)
                    time.sleep(2)
                    exiger(not relais_ferme(a, ids), 'relais fermé hors d’une dose')
                if cible == 'croquis':
                    a.carte.flasher(BIN / 'temps-reaction.bin')
                    a.carte.relancer()
                    i = a.carte.attendre('DEMARRAGE', 30)
                    a.carte.attendre('Autre fichier', 30, i)  # il démarre, et voit ARROSE.CSV
                else:
                    python(a.carte, a.firmware)
                dire('relais après le téléversement :', 'fermé' if relais_ferme(a, ids) else 'ouvert')
    a.carte.flasher(BIN / 'arrosage.bin')
    a.carte.relancer()
    a.carte.attendre('CHIEN_MARCHE', 60)
    exiger(not relais_ferme(a, ids), 'relais non rouvert par le démarrage du croquis')
    python(a.carte, a.firmware)
    nom, fichier = lire_fichier(a.carte)
    dire(f'{nom} après {8 * a.tours} téléversements au moins :', len(fichier), 'octets,',
         fichier.count(';1;'), 'doses')


# --- Caractères perdus par la console ---------------------------------------------------------


def bilan_pertes(recues, attendues):
    """{mode: (lignes, lignes touchées, caractères perdus)} ; une ligne en trop ou changée est un échec."""
    exiger(len(recues) == len(attendues), f'{len(recues)} lignes reçues, {len(attendues)} attendues')
    bilan = {}
    for c, f in zip(recues, attendues):
        reste = iter(f)
        exiger(all(x in reste for x in c), f'attendu {f!r}, reçu {c!r}')
        if c != f:
            dire(f'PERTE reçu {c!r}, attendu {f!r}')
        n, touchees, perdus = bilan.get(f[0], (0, 0, 0))
        bilan[f[0]] = (n + 1, touchees + (c != f), perdus + len(f) - len(c))
    return bilan


def etape_pertes(a):
    """S : écriture juste après println() ; A : Serial.flush() d'abord."""
    exiger(SAUVE_INFO.exists(), 'faire d’abord l’étape sauver')
    c = a.carte
    c.flasher(BIN / 'pertes.bin')
    c.relancer()
    c.attendre('PRET', 30)
    time.sleep(15)  # le PC finit de relire le volume revenu
    exiger(volume(c.serie) is not None, 'volume absent avant l’ordre d’écrire')
    c.appuyer('g')
    c.attendre('DEBUT|ERREUR', 30)
    c.attendre('FIN|ERREUR', 180)
    exiger(not any('ERREUR' in t for _, t in c.lignes), 'le croquis n’a pas pu écrire')
    textes = [t for _, t in c.lignes]
    debut = textes.index('DEBUT')
    fin = next(i for i in range(debut, len(textes)) if textes[i].startswith('FIN'))
    dire('écritures refusées :', textes[fin][4:])
    attendues = [f'{"SA"[s % 2]};{s};{i:03d};lumiere;oui;300' for s in range(4) for i in range(60)]
    for mode, (n, touchees, perdus) in bilan_pertes(textes[debut + 1:fin], attendues).items():
        dire({'S': 'sans attente', 'A': 'avec Serial.flush()'}[mode], ':', touchees, 'lignes touchées sur', n,
             ',', perdus, 'caractères perdus')
    python(c, a.firmware)
    nom, contenu = lire_fichier(c)
    exiger(contenu == '\n'.join(attendues) + '\n', f'{nom} n’est pas entier')
    dire(nom, ': entier,', len(contenu), 'octets')


def main():
    global JOURNAL
    p = argparse.ArgumentParser(description=__doc__.split('\n')[0])
    p.add_argument('etape', choices=['sauver', 'fichiers', 'arrosage', 'televerser', 'pertes', 'rendre'])
    p.add_argument('--carte', required=True)
    p.add_argument('--emulateur')
    p.add_argument('--firmware', required=True, type=Path, help='steami-micropython-firmware-v0.97.1.bin')
    p.add_argument('--programme', action='append')
    p.add_argument('--duree', type=int, default=3600)
    p.add_argument('--tours', type=int, default=2)
    a = p.parse_args()
    RELEVES.mkdir(exist_ok=True)
    JOURNAL = open(RELEVES / f'{datetime.datetime.now():%Y-%m-%d-%Hh%M%S}-{a.etape}.txt', 'w')
    a.emu = None
    code = 1
    try:
        somme = hashlib.sha256(a.firmware.read_bytes()).hexdigest()
        exiger(somme == FIRMWARE_SHA, f'firmware inattendu : {somme}')
        a.carte = Carte(a.carte)
        if a.emulateur:
            exiger(numero(a.emulateur) != a.carte.serie, 'la carte et l’émulateur sont la même carte')
            sys.path.insert(0, str(ICI))
            from emulator import JacdacEmulator

            a.emu = JacdacEmulator(a.emulateur)
            a.emu.start()
        globals()['etape_' + a.etape](a)
        dire('OK', a.etape)
        code = 0
    except Exception as erreur:
        dire('ÉCHEC', a.etape, ':', type(erreur).__name__, erreur)
        JOURNAL.write(traceback.format_exc())
    finally:
        if a.emu:
            a.emu.stop()
    return code


if __name__ == '__main__':
    sys.exit(main())
