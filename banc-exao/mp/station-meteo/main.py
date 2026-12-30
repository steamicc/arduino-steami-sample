"""ExAO : relever le temps qu'il fait pendant plusieurs jours. La pression annonce-t-elle la pluie ?

D'après la fiche Construire une station météo complète du projet The Dexter Lab (Wiki@LAB), CC BY-SA 4.0,
et la fiche Végétaliser la ville du projet SteamCity (Wiki@LAB), CC BY-SA 4.0.

La carte mesure la pression de l'air. Le module Env Sensor, placé dehors au bout de son câble, mesure
la température et l'humidité. Deux modules facultatifs complètent la station : un Magnet Sensor devant
l'aimant d'un anémomètre (vent, en tours par minute) et un Light Sensor (lumière, en pourcentage).

Au démarrage, l'écran montre la température ; gauche et droite sur la croix changent la grandeur
montrée. A démarre le relevé : une ligne tout de suite, puis une toutes les 10 minutes (PERIODE_S). Un
nouvel appui sur A met le relevé en pause, un autre le reprend ; le temps continue pendant la pause.
Noter chaque jour le temps qu'il fait, avec l'heure, pour le comparer ensuite à la courbe de pression.

Autre usage, choisir un lieu à végétaliser : relever plusieurs lieux les mêmes jours, avec une carte
par lieu, puis comparer leur température, leur humidité et leur lumière.

Pression : c'est celle du lieu, **non ramenée au niveau de la mer**. Elle est donc plus basse que celle
des bulletins météo (d'environ 1 hPa tous les 8 m d'altitude). Ce sont ses variations qu'il faut suivre.

Vent : le fichier reçoit la moyenne sur toute la période, et non la vitesse à l'instant de la mesure.
Après une pause, la moyenne part de la reprise. La case est vide sur la première ligne d'un relevé et
si le vent a été mesuré pendant moins de la moitié de la période (pause, module absent).
L'écran montre la vitesse des 10 dernières secondes (VENT_S), par pas de 6 tours par minute. Ce ne
sont pas des km/h : il faudrait étalonner l'anémomètre. Avec plusieurs aimants, changer
AIMANTS_PAR_TOUR. La plus grande vitesse que le module peut suivre reste à vérifier.

Lumière : une fraction de la plus grande valeur que le module sait donner, et non des lux. Sous
10 %, elle a quatre décimales : le module compte par pas de 0,0015 %.

Chaque ligne est écrite dans le fichier du disque USB de la carte, METEO.CSV, et sur la console série :
`temps_s;reprise;temperature_c;humidite_pct;pression_hpa;vent_tr_min;lumiere_pct`. `temps_s` compte les
secondes depuis le premier appui sur A, pauses comprises ; `reprise` vaut 0, puis 1 de plus à chaque
redémarrage. Noter l'heure du départ. Après une coupure de courant, le relevé reprend seul au bout de
30 secondes, et la durée de la coupure n'est pas comptée : noter aussi l'heure de la reprise. A pendant
ces 30 secondes arrête la reprise.

La puce de la carte ne garde qu'un seul fichier, partagé avec les autres programmes : si un autre
fichier est là, l'écran le dit (B l'efface, A continue sans fichier). Pour repartir d'un fichier vide,
tenir le bouton B pendant le démarrage jusqu'au message « Effacement ». Le fichier est limité à
16 000 octets, soit deux jours et demi au moins. Pour une semaine, mettre PERIODE_S à 1800 (30 minutes).
Quand il est plein, l'écran affiche « Fichier plein » et le relevé s'arrête.

Pour copier le fichier : appuyer sur A (pause), attendre que l'écran n'indique plus de ligne en
attente, puis débrancher le câble USB, et aussi la batterie si elle est branchée, et rebrancher à
l'ordinateur (le bouton Reset ne suffit pas). Le fichier est sur le lecteur STEAMI. Appuyer sur A
pendant les 30 secondes pour que le relevé ne reprenne pas.

Module débranché : l'écran montre « -- », la case reste vide dans le fichier, et la mesure reprend
seule au rebranchement. L'écran signale aussi : « Capteur absent » (l'Env Sensor), « Sans pression »
(si le message est là dès le démarrage, redémarrer la carte ; sur V1a et V1b, voir « Matériel »),
« 2 en attente » (lignes refusées par le disque, que le programme essaie de nouveau d'écrire),
« 1 perdue » (ligne qui ne sera jamais écrite), « Sans fichier » (mesures sur la console seulement,
jusqu'au redémarrage).

Matériel : le module Env Sensor du kit Jacdac B de KittenBot ; facultatifs, les modules Magnet Sensor
(avec un aimant et un anémomètre) et Light Sensor du kit A. Garder la carte et les modules à l'abri de
la pluie, et l'Env Sensor à l'ombre et loin de la carte, qui chauffe. Alimenter la carte par un
chargeur USB. Toutes les révisions de la carte conviennent ; sur V1a et V1b, le capteur de pression
demande aussi `mpremote mip install github:steamicc/micropython-steami-lib/lib/wsen-pads`.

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

from time import sleep_ms, ticks_diff, ticks_ms

from steami import Pressure, Screen

ecran = Screen()
ecran.begin()

from jacdac import EnvSensor, LightSensor, MagnetSensor  # noqa: E402
from suivi import LongRecorder  # noqa: E402

PERIODE_S = 60  # une ligne écrite toutes les 10 minutes
AIMANTS_PAR_TOUR = 1
VENT_S = 10  # durée de la mesure du vent montrée à l'écran
AFFICHAGE_MS = 2000
GARDE_MS = 5000  # un module qui redémarre garde sa dernière mesure pendant ce temps
PAUSE_MS = 20

NAN = float('nan')
COLONNES = 'temperature_c;humidite_pct;pression_hpa;vent_tr_min;lumiere_pct'
VENT = 3
LUMIERE = 4
GRANDEURS = (
    ('Température', '°C', '{:.1f}'),
    ('Humidité', '%', '{:.0f}'),
    ('Pression', 'hPa', '{:.1f}'),
    ('Vent', 'tours/min', '{:.0f}'),
    ('Lumière', '%', '{:.4f}'),  # sous 10 % ; une décimale au-dessus
)

exterieur = EnvSensor()
barometre = Pressure()
anemometre = MagnetSensor()
luxmetre = LightSensor()

mesures = [NAN] * 5  # dans l'ordre de GRANDEURS
recues = [0] * 5  # instant de la dernière mesure reçue, tant qu'elle est gardée


def tours_par_minute(passages, duree_ms):
    """La vitesse moyenne pour ces passages de l'aimant ; nan sans durée."""
    if not duree_ms:
        return NAN
    return 60000 * passages / (duree_ms * AIMANTS_PAR_TOUR)


def lire():
    """Relit les capteurs dans `mesures` ; nan pour ce qui ne répond plus."""
    temperature, humidite = exterieur.temperature(), exterieur.humidity()
    if humidite == 0:  # un Env Sensor encore endormi répond 0 partout
        temperature = humidite = NAN
    if -0.05 < temperature < 0:
        temperature = 0.0  # et non « -0.0 »
    lues = (temperature, humidite, barometre.read(), None, luxmetre.light_level())
    maintenant = ticks_ms()
    for i, valeur in enumerate(lues):
        if valeur is None:
            continue  # le vent est compté par guetter()
        if valeur == valeur:
            mesures[i] = valeur
            recues[i] = maintenant
        elif ticks_diff(maintenant, recues[i]) > GARDE_MS:
            mesures[i] = NAN


class Compteur:
    """Les passages de l'aimant et le temps pendant lequel ils ont été guettés."""

    def __init__(self):
        self.vider()

    def vider(self):
        self.passages = self.duree_ms = 0


periode = Compteur()  # depuis la dernière ligne écrite
instant = Compteur()  # pour l'écran
vu = 0


def guetter(long=False):
    """Ajoute aux compteurs le temps passé depuis le dernier appel et le passage de l'aimant.

    Le module signale un seul passage, même s'il y en a eu plusieurs. Après un travail `long`
    (mesures, écriture, écran), si l'aimant tourne trop vite pour qu'un passage au plus soit
    certain, ni ce temps ni ce passage ne comptent : la moyenne n'est pas abaissée.
    """
    global vu
    passage = anemometre.was_detected()
    maintenant = ticks_ms()
    ecart = ticks_diff(maintenant, vu)
    vu = maintenant
    if not anemometre.is_connected():
        instant.vider()
        mesures[VENT] = NAN
        return
    if long and not mesures[VENT] * AIMANTS_PAR_TOUR * ecart < 30000:
        return  # plus d'un demi-passage attendu, ou vitesse encore inconnue (nan)
    for compteur in (periode, instant):
        compteur.passages += passage
        compteur.duree_ms += ecart
    if instant.duree_ms >= VENT_S * 1000:
        mesures[VENT] = tours_par_minute(instant.passages, instant.duree_ms)
        instant.vider()


def texte(i, forme='{:.1f}'):
    """La mesure `i` mise en forme ; une faible lumière garde ses décimales."""
    if i == LUMIERE:
        forme = '{:.1f}' if mesures[i] >= 10 else GRANDEURS[i][2]
    return forme.format(mesures[i])


def ecrire():
    """Écrit une ligne, avec le vent moyen s'il a été guetté pendant la moitié de la période."""
    valeurs = [texte(i) for i in range(len(mesures))]
    vent = NAN
    if periode.duree_ms >= PERIODE_S * 500:
        vent = tours_par_minute(periode.passages, periode.duree_ms)
    valeurs[VENT] = f'{vent:.1f}'
    periode.vider()
    suivi.record(*valeurs)


def duree(secondes):
    minutes = secondes // 60
    if minutes < 60:
        return f'{minutes} min'
    return f'{minutes // 60} h {minutes % 60:02d} min'


def titre():
    """Le titre signale ce qui empêche d'écrire, ou un capteur principal absent."""
    if not suivi.ready:
        return 'Sans fichier'
    if suivi.waiting:
        return f'{suivi.waiting} en attente'
    if suivi.lost:
        return f'{suivi.lost} perdue{"s" if suivi.lost > 1 else ""}'
    if mesures[0] != mesures[0]:
        return 'Capteur absent'
    return 'Météo' if mesures[2] == mesures[2] else 'Sans pression'


def details(nom):
    """Les deux lignes du bas (14 caractères au plus)."""
    if suivi.resume_in:
        return 'A : attendre', f'Reprise : {suivi.resume_in} s'
    if suivi.running:
        return nom, duree(suivi.time_s)
    return nom, 'A : reprendre' if suivi.time_s else 'A : démarrer'


def afficher():
    """Redessine l'écran si quelque chose a changé ; rend True dans ce cas."""
    global page
    nom, unite, forme = GRANDEURS[choix]
    mesure = mesures[choix]
    if mesure == mesure:
        valeur = texte(choix, forme)
    elif choix == VENT and anemometre.is_connected():
        valeur, unite = '...', None  # première mesure en cours
    else:
        valeur, unite = '--', None
    nouvelle = (titre(), valeur, unite, details(f'<{nom}>'))
    if nouvelle == page:
        return False
    page = nouvelle
    ecran.clear()
    ecran.title(nouvelle[0])
    ecran.value(valeur, unit=unite)
    ecran.subtitle(*nouvelle[3])
    ecran.show()
    return True


suivi = LongRecorder('METEO', COLONNES, ecran, PERIODE_S)
page = None
choix = 0
lire()  # cherche aussi les modules (0,6 s)
lecture = ticks_ms()
guetter(True)

while True:
    a_ecrire = suivi.update()
    if suivi.full:
        sleep_ms(PAUSE_MS)
        continue  # ne rien dessiner : l'écran garde « Fichier plein »
    guetter()
    if not suivi.running:
        periode.vider()
    long = a_ecrire or ticks_diff(ticks_ms(), lecture) >= AFFICHAGE_MS
    if long:
        lire()
        lecture = ticks_ms()
    if a_ecrire:
        ecrire()
        page = None  # `record()` a pu afficher un message
        if suivi.full:
            continue
    if suivi.buttons.was_pressed('RIGHT'):
        choix = (choix + 1) % len(GRANDEURS)
    if suivi.buttons.was_pressed('LEFT'):
        choix = (choix - 1) % len(GRANDEURS)
    if afficher() or long:
        guetter(True)
    sleep_ms(PAUSE_MS)
