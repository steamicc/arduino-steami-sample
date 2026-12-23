"""Projets Arduino du wiki, essayés sur une carte avec les programmes publiés (l'archive de la release).

    python essai-banc/essai.py --archive steami-exemples-v1.28.2.zip --volume /media/$USER/STeaMi \
        --port /dev/ttyACM0 --sonde <identifiant> --photos essai-banc/photos

Dépendances : pyserial, pyocd. Pour chaque croquis : copie sur le volume STeaMi, attente du retour du
volume, contrôle de FAIL.TXT, lecture du port série, appuis et photos. A, B et MENU sont provoqués par la
sonde : elle met la broche à 0, comme le bouton (tirage externe vers 3,3 V), puis la rend. La croix
passe par l'expandeur I2C : elle demande une main. Résultat : essai-banc/resultats.md.
"""

import argparse
import pathlib
import subprocess
import time
import zipfile

import serial

GPIOA_MODER, GPIOA_BSRR = 0x48000000, 0x48000018
BROCHES = {'A': 7, 'B': 8, 'MENU': 0}

# Étapes : un bouton, un nombre (attendre, en secondes), ('photo', nom) ou ('dire', message au banc)
P = lambda nom: ('photo', nom)  # noqa: E731
D = lambda texte: ('dire', texte)  # noqa: E731
ESSAIS = {
    'activites/snake': [
        2,
        P('accueil'),
        'MENU',
        1.5,
        P('partie'),
        'A',
        1,
        'A',
        1,
        'B',
        1,
        P('tours'),
        12,
        P('fin'),
        'MENU',
        1,
        P('rejoue'),
    ],
    'activites/dino-steam': [
        2,
        P('accueil'),
        'MENU',
        1,
        'A',
        0.4,
        P('saut'),
        1,
        'B',
        0.4,
        P('grand-saut'),
        1,
        'MENU',
        0.5,
        P('pause'),
        'MENU',
        10,
        P('fin'),
    ],
    'activites/tic-tac-toe': [
        2,
        P('accueil'),
        'MENU',
        1,
        'MENU',
        1,
        'A',
        0.5,
        'MENU',
        1,
        'B',
        0.5,
        'MENU',
        1,
        'A',
        0.5,
        'MENU',
        1,
        'B',
        0.5,
        'MENU',
        1,
        'A',
        0.5,
        'MENU',
        1,
        'B',
        0.5,
        'MENU',
        2,
        P('fin'),
    ],
    'activites/sound-meter': [
        3,
        P('calme'),
        D('jouer 1 kHz fort'),
        4,
        P('fort'),
        D('couper le son'),
        3,
    ],
    'activites/tuner': [
        3,
        P('calme'),
        D('jouer 440 Hz'),
        4,
        P('la'),
        D('jouer 450 Hz'),
        4,
        P('trop-haut'),
        D('couper le son'),
        2,
    ],
    'activites/clap-led': [
        3,
        P('eteinte'),
        D('un claquement (bruit bref)'),
        3,
        P('allumee'),
        D('un second claquement'),
        3,
        P('eteinte-2'),
    ],
    'activites/ble-steami-adv': [15, P('ecran')],
    'activites/ble-steami-adv-radio': [15, P('ecran')],
    'activites/ble-hot-cold': [3, P('menu')],
    'activites/ble-room-mapper': [3, P('menu')],
    'activites/ble-trilateration': [3, P('menu')],
}

a = argparse.ArgumentParser()
a.add_argument('--archive', required=True)
a.add_argument('--volume', required=True)
a.add_argument('--port', default='/dev/ttyACM0')
a.add_argument('--sonde', help='identifiant unique de la sonde (pyocd list)')
a.add_argument('--photos')
a.add_argument('--webcam', default='/dev/video4')
a.add_argument(
)
a.add_argument('--seulement', nargs='*')
a = a.parse_args()
volume = pathlib.Path(a.volume)


def copier(contenu):
    with open(volume / 'essai.bin', 'wb') as f:
        f.write(contenu)
    subprocess.run(['sync'], check=False)
    fin = time.time() + 40
    time.sleep(3)
    while time.time() < fin and not (volume / 'DETAILS.TXT').exists():
        time.sleep(0.5)
    time.sleep(1.5)
    echec = volume / 'FAIL.TXT'
    return echec.read_text() if echec.exists() else ''


def photo(chemin):
    subprocess.run(
        ['ffmpeg', '-y', '-loglevel', 'error', '-f', 'v4l2', '-input_format', 'mjpeg']
        + ['-video_size', '1600x1200', '-i', a.webcam]
        + ['-vf', r'select=gte(n\,60),hflip,vflip,scale=800:-1', '-frames:v', '1', str(chemin)],
        timeout=30,
        check=False,
    )


def appuyer(cible, bouton, duree=0.15):
    n = BROCHES[bouton]
    cible.write32(GPIOA_BSRR, 1 << (n + 16))  # la sortie vaudra 0
    mode = cible.read32(GPIOA_MODER)
    cible.write32(GPIOA_MODER, (mode & ~(3 << (2 * n))) | (1 << (2 * n)))
    time.sleep(duree)
    mode = cible.read32(GPIOA_MODER)
    cible.write32(GPIOA_MODER, mode & ~(3 << (2 * n)))  # de nouveau une entrée


def lire(port, secondes):
    recu, fin = b'', time.time() + secondes
    while time.time() < fin:
        recu += port.read(port.in_waiting or 1)
    return recu


from pyocd.core.helpers import ConnectHelper  # noqa: E402

lignes = ['# Projets Arduino : essais sur carte\n']
archive = zipfile.ZipFile(a.archive)
if a.photos:
    pathlib.Path(a.photos).mkdir(parents=True, exist_ok=True)
for nom, etapes in ESSAIS.items():
    if a.seulement and nom not in a.seulement:
        continue
    print('==', nom, flush=True)
    echec = copier(archive.read(nom + '.bin'))
    recu = b''
    if not echec:
        with serial.Serial(a.port, 115200, timeout=0.05) as port:
            options = {
                'target_override': 'cortex_m',
                'connect_mode': 'attach',
                'resume_on_disconnect': True,
            }
            with ConnectHelper.session_with_chosen_probe(
                unique_id=a.sonde, options=options, return_first=True
            ) as session:
                for e in etapes:
                    if isinstance(e, (int, float)):
                        recu += lire(port, e)
                    elif isinstance(e, str):
                        appuyer(session.target, e)
                    elif e[0] == 'photo' and a.photos:
                        photo(pathlib.Path(a.photos) / f'{nom.split("/")[1]}-{e[1]}.jpg')
                    elif e[0] == 'dire':
                        print('   >>>', e[1], flush=True)
                        recu += lire(port, 3)
    texte = [x for x in recu.decode('utf-8', 'replace').splitlines() if x.strip()]
    lignes.append(
        f'## {nom}\n\n{"ÉCHEC DE COPIE : " + echec if echec else "Copié."}\n\n```text\n'
        + '\n'.join(texte[:12] + (['...'] if len(texte) > 24 else []) + texte[12:][-12:])
        + '\n```\n\nObservé (écran, son, LED) : \n'
    )
    pathlib.Path('essai-banc/resultats.md').write_text('\n'.join(lignes))
