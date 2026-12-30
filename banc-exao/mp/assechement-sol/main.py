"""ExAO : en combien de temps un sol sèche-t-il, et qu'est-ce qui l'accélère ?

D'après la fiche Automatiser l'arrosage d'une plante du projet The Dexter Lab (Wiki@LAB), CC BY-SA 4.0.

Le module Moisture Sensor, planté dans un pot de terre, suit l'humidité du sol pendant plusieurs jours.
La carte mesure la température et l'humidité de l'air, dont dépend le séchage.

1. Peser le pot rempli de terre sèche, avec la sonde posée dessus (et le paillage, s'il y en a) : c'est
   la première masse. Arroser avec une quantité d'eau mesurée, puis attendre que l'eau ne s'écoule plus.
2. Planter la sonde, sa partie électronique hors de la terre et au sec. Ne plus la bouger ensuite :
   la mesure dépend de la profondeur et du contact avec la terre.
3. Attendre que la température de l'air affichée ne change plus (la carte chauffe), puis appuyer sur A :
   une ligne tout de suite, puis une toutes les 10 minutes (PERIODE_S). A met en pause, puis reprend ;
   le temps continue pendant la pause.

Durée du séchage : choisir avant le premier essai ce qui marque la fin, et le garder pour tous. Par
exemple, le temps que met l'humidité affichée pour passer d'une valeur à une autre, ou celui que met
le pot pour perdre la moitié de l'eau qu'il contient au départ (pesées ci-dessous). Le relevé, lui,
s'arrête quand le fichier est plein, que le sol soit sec ou non. Si la durée du séchage est inconnue,
mettre PERIODE_S à 1800 dès le premier essai.

Pour savoir ce qui accélère le séchage, recommencer en ne changeant qu'une chose : soleil ou ombre,
ventilateur, paillage. Garder le même pot, la même terre, la même quantité d'eau et la même
profondeur de sonde. Copier le fichier après chaque essai, puis l'effacer avant le suivant.

Humidité du sol : le « % » est l'échelle du capteur, de 0 (sec) à 100 (mouillé). Ce n'est **pas** une
quantité d'eau dans la terre : deux terres différentes se comparent par la masse d'eau perdue, jamais
par le « % ». Pour connaître cette masse, peser le pot :

1. peser le pot avec sa sonde, module débranché du câble, juste avant le départ, puis une ou deux fois
   par jour ; rebrancher, la mesure reprend seule ;
2. noter à chaque fois l'heure, la masse et la dernière humidité affichée avant de débrancher ;
3. calculer : eau restante = masse du jour - première masse (1 g pour 1 mL), et tracer cette eau en
   fonction de l'humidité affichée. La courbe ne vaut que pour ce pot, cette terre et cette place de
   la sonde.

Air : la carte chauffe, et son capteur indique plus que l'air. Le programme retire ECART_C : 4,7 °C est
un ordre de grandeur mesuré sur V1c, à régler carte par carte. Poser un thermomètre à côté, attendre
que l'affichage ne change plus, et ajouter à ECART_C la différence « affichée moins thermomètre ». C'est
la seule correction : l'étalonnage gardé par la carte est ignoré, sans être effacé. L'humidité de l'air
est recalculée à la température corrigée (formule de Magnus). Tant que la carte n'est pas chaude,
ces deux mesures sont fausses, aussi sur les premières lignes après une coupure de courant. Un courant
d'air refroidit la carte : ECART_C est alors trop grand, et l'air paraît plus froid et plus humide
qu'il n'est. Poser la carte hors du courant d'air du ventilateur, à la même place pour tous les essais ;
si cette place change, refaire le réglage.

Chaque ligne est écrite dans le fichier du disque USB de la carte, SOL.CSV, et sur la console série :
`temps_s;reprise;humidite_sol_pct;temperature_c;humidite_air_pct`. `temps_s` compte les secondes depuis
le premier appui sur A, pauses comprises ; `reprise` vaut 0, puis 1 de plus à chaque redémarrage. Noter
l'heure du départ. Après une coupure de courant, le relevé reprend seul au bout de 30 secondes (A
pendant ce temps arrête la reprise), et le temps repart de la dernière ligne écrite : la coupure, ces 30
secondes et le temps passé depuis cette ligne (jusqu'à une période) ne sont pas comptés. Noter aussi
l'heure de la reprise : c'est celle de la première ligne où `reprise` a augmenté.

La puce de la carte ne garde qu'un seul fichier, partagé avec les autres programmes : si un autre
fichier est là, l'écran le dit (B l'efface, A continue sans fichier). Pour repartir d'un fichier vide,
tenir le bouton B pendant le démarrage jusqu'au message « Effacement ». Le fichier est limité à
16 000 octets, soit trois jours et demi au moins, ou une dizaine de jours avec PERIODE_S à 1800
(30 minutes). Quand il est plein, l'écran affiche « Fichier plein » et le relevé s'arrête.

Pour copier le fichier : appuyer sur A (pause), attendre que l'écran n'indique plus de ligne en
attente, puis débrancher le câble USB, et aussi la batterie si elle est branchée, et rebrancher à
l'ordinateur (le bouton Reset ne suffit pas). Le fichier est sur le lecteur STEAMI. Appuyer sur A
pendant les 30 secondes pour que le relevé ne reprenne pas.

L'écran signale : « Capteur absent » (module débranché : « -- », case vide dans le fichier, et la mesure
reprend seule au rebranchement), « Air : -- » (capteur de la carte muet ; si c'est dès le démarrage,
redémarrer la carte), « 2 en attente » (lignes refusées par le disque, que le programme essaie de
nouveau d'écrire), « 1 perdue » (ligne qui ne sera jamais écrite), « Sans fichier » (mesures sur la
console seulement, jusqu'au redémarrage).

Matériel : le module Moisture Sensor du Climate Action Kit de Forward Education, branché directement à
la carte par un câble Jacdac (**ne pas brancher la Breakout Board de ce kit sur la carte**), un pot de
terre et une balance. Poser la carte à l'écart de l'eau, du soleil et du ventilateur, plus haut que
le pot, et l'alimenter par un chargeur USB. Toutes les révisions de la carte conviennent ; sur V1a et
V1b, le capteur de l'air demande aussi
`mpremote mip install github:steamicc/micropython-steami-lib/lib/wsen-hids`.

Bibliothèque : `jacdac`, qui n'est pas dans le firmware. L'installer une fois sur la carte, et
de nouveau après chaque flash du firmware (il efface `/flash`) :
`mpremote mip install github:steamicc/micropython-steami-lib/lib/jacdac`.

Firmware STeaMi MicroPython v0.89.2 ou plus récent, à jour : `mip` installe la bibliothèque de la
dernière release, compilée pour le firmware de cette release (sinon message J03, plus lent).

Lancer depuis le dossier du programme : `mpremote mount . repl`, puis `import main` à l'invite.
Ctrl-C arrête le programme, Ctrl-] quitte mpremote. Pour un relevé sans ordinateur, copier le programme
sur la carte (`mpremote cp main.py releve.py suivi.py :`) : il démarre alors avec elle, et reprend
seul après une coupure.
"""

from math import exp
from time import sleep_ms, ticks_diff, ticks_ms

from steami import Chip, Humidity, Screen, Steami, Temperature

ecran = Screen()
ecran.begin()

from jacdac import MoistureSensor  # noqa: E402
from suivi import LongRecorder  # noqa: E402

PERIODE_S = 60  # une ligne écrite toutes les 10 minutes
# Ce que la carte indique de plus que l'air, en °C : à régler carte par carte avec un thermomètre.
ECART_C = 4.7
AFFICHAGE_MS = 2000
GARDE_MS = 5000  # un module qui redémarre garde sa dernière mesure pendant ce temps
PAUSE_MS = 20

sonde = MoistureSensor()
thermometre = Temperature()
hygrometre = Humidity()

sol = float('nan')  # dernière humidité du sol, et son instant
sol_ms = 0
nul = False  # la dernière réponse du module était 0


def retirer_etalonnage():
    """Remet le capteur sans correction : celle de la zone de configuration s'ajouterait à ECART_C."""
    if not thermometre.begin():
        return
    puce = thermometre.chip()
    if puce == Chip.BME280:
        capteur = Steami.bme280()
    elif puce == Chip.WSEN_HIDS:
        capteur = Steami.wsen_hids()
    else:
        capteur = Steami.wsen_pads()
    capteur.set_temp_offset(0.0)  # la zone de configuration n'est pas modifiée


def humidite_corrigee(humidite, lue_c, air_c):
    """L'humidité relative à la température de l'air, pour une humidité lue à lue_c (Magnus)."""
    corrigee = humidite * exp(
        17.625 * lue_c / (243.04 + lue_c) - 17.625 * air_c / (243.04 + air_c)
    )
    return 100.0 if corrigee > 100 else corrigee  # nan reste nan


def lire():
    """Humidité du sol, température et humidité de l'air ; nan pour ce qui ne répond pas."""
    global sol, sol_ms, nul
    mesure = sonde.moisture()
    deja_nul = nul
    nul = mesure == 0
    if nul and not deja_nul:
        mesure = float('nan')  # un module qui se réveille peut répondre 0 : attendre la suivante
    if mesure == mesure:
        sol = mesure
        sol_ms = ticks_ms()
    elif ticks_diff(ticks_ms(), sol_ms) > GARDE_MS:
        sol = mesure
    lue_c = thermometre.read()
    air_c = lue_c - ECART_C
    return sol, air_c, humidite_corrigee(hygrometre.read(), lue_c, air_c)


def duree(secondes):
    minutes = secondes // 60
    if minutes < 60:
        return f'{minutes} min'
    return f'{minutes // 60} h {minutes % 60:02d} min'


def titre(humidite_sol):
    """Le titre signale ce qui empêche d'écrire, ou le module absent."""
    if not suivi.ready:
        return 'Sans fichier'
    if suivi.waiting:
        return f'{suivi.waiting} en attente'
    if suivi.lost:
        return f'{suivi.lost} perdue{"s" if suivi.lost > 1 else ""}'
    return 'Humidité sol' if humidite_sol == humidite_sol else 'Capteur absent'


def details(air_c):
    """Les deux lignes du bas (14 caractères au plus)."""
    if suivi.resume_in:
        return 'A : attendre', f'Reprise : {suivi.resume_in} s'
    air = f'Air : {air_c:.1f} °C' if air_c == air_c else 'Air : --'
    if suivi.running:
        return air, duree(suivi.time_s)
    return air, 'A : reprendre' if suivi.time_s else 'A : démarrer'


def afficher(humidite_sol, air_c):
    """Redessine l'écran, seulement si quelque chose a changé."""
    global page
    valeur = f'{humidite_sol:.1f}' if humidite_sol == humidite_sol else '--'
    nouvelle = (titre(humidite_sol), valeur, details(air_c))
    if nouvelle == page:
        return
    page = nouvelle
    ecran.clear()
    ecran.title(nouvelle[0])
    ecran.value(valeur, unit=None if valeur == '--' else '%')
    ecran.subtitle(*nouvelle[2])
    ecran.show()


suivi = LongRecorder('SOL', 'humidite_sol_pct;temperature_c;humidite_air_pct', ecran, PERIODE_S)
page = None
retirer_etalonnage()
mesures = lire()
lecture = ticks_ms()

while True:
    a_ecrire = suivi.update()
    if suivi.full:
        sleep_ms(PAUSE_MS)
        continue  # ne rien dessiner : l'écran garde « Fichier plein »
    if a_ecrire or ticks_diff(ticks_ms(), lecture) >= AFFICHAGE_MS:
        mesures = lire()
        lecture = ticks_ms()
    if a_ecrire:
        suivi.record(*(f'{mesure:.1f}' for mesure in mesures))
        page = None  # `record()` a pu afficher un message
        if suivi.full:
            continue
    afficher(mesures[0], mesures[1])
    sleep_ms(PAUSE_MS)
