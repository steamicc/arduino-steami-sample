"""ExAO : mesurer l'accélération que subit le corps (saut, marche, danse, ascenseur).

D'après la fiche Mesurer l'accélération du corps du projet The Dexter Lab (Wiki@LAB), CC BY-SA 4.0.

Tenir la carte contre soi (à la main, dans une poche, attachée à un bras ou à une jambe), puis appuyer
sur A : la mesure commence aussitôt et dure 2 secondes (DUREE_S), 50 fois par seconde. Bouger pendant
ce temps. Les mesures sont gardées en mémoire, puis écrites d'un coup dans le fichier ; l'écran montre
l'avancement, et l'écriture dure plus longtemps que la mesure. L'écran donne ensuite la plus grande
valeur de la norme, en g. A lance une autre série. Un appui sur A pendant la mesure (« A sans
effet » à l'écran) ou pendant l'écriture ne compte pas : la carte peut être serrée sans arrêter la
série.

Ce que dit la mesure : 1 g est l'effet de la pesanteur. Immobile, la carte affiche environ 1 g dans
toutes les positions ; en chute libre, environ 0 g ; à la réception d'un saut, plus de 1 g. La norme
est la racine carrée de ax² + ay² + az² : elle ne dépend pas de la façon de tenir la carte.

Limite du capteur : chaque axe est réglé pour mesurer de -8 g à +8 g. Au-delà, la valeur reste
bloquée. Si un axe atteint cette limite (LIMITE_G), l'écran affiche « limite 8 g ! » : le vrai maximum est
peut-être plus grand, et il faut un mouvement moins brusque. Un choc très bref peut aussi tomber entre
deux mesures.

Si le capteur n'a pas répondu à chaque fois, l'écran affiche par exemple « manque 25/100 » (25 mesures
perdues sur 100) à la place de « maximum » : ces lignes ne sont pas dans le fichier, et le vrai
maximum a pu tomber dans un trou ; refaire la série. Aucune réponse : « pas de mesure », rien n'est
écrit.

Le fichier du disque USB de la carte, ACCEL.CSV, et la console série reçoivent
`temps_ms;ax_g;ay_g;az_g;norme_g`. Le temps repart de 0 à chaque série : c'est ce qui sépare deux
séries dans le fichier. Une série par fichier donne une courbe plus simple à tracer : pour repartir
d'un fichier vide, tenir le bouton B pendant le démarrage jusqu'au message « Effacement ». La puce de
la carte ne garde qu'un seul fichier, partagé avec les autres programmes : si un autre fichier est là,
l'écran le dit (B l'efface, A continue sans fichier). Pour voir le fichier sur le lecteur STEAMI,
débrancher le câble USB, et aussi la batterie si elle est branchée, puis rebrancher (le bouton Reset ne
suffit pas).

Le fichier est limité à 16 000 octets, toutes séries cumulées. Une série de 2 secondes en prend 2 400 à
2 900 selon les signes : 6 séries tiennent le plus souvent, 5 dans tous les cas en partant d'un fichier
vide. Une série plus longue (DUREE_S) laisse moins de séries par fichier. Quand il est plein, l'écran
affiche « fichier plein », la dernière série est coupée ou absente du fichier, et rien n'est réessayé : copier
le fichier, puis l'effacer avec B au démarrage. Les mesures restent affichées sur la console.

Sans fichier (pas de disque, écriture refusée, ou choix « sans fichier »), l'écran affiche « sans
fichier » et le résultat reste visible, avec les mesures sur la console ; « incomplet » dit que
l'écriture s'est arrêtée en route. La série suivante essaie de nouveau d'écrire, sauf
si le fichier est plein.

Matériel : la carte seule (accéléromètre, bouton A, écran, disque USB), sur toutes les révisions.
Une batterie évite d'être gêné par le câble.

Firmware STeaMi MicroPython v0.86.1 ou plus récent.

Lancer depuis le dossier du programme : `mpremote mount . repl`, puis `import main` à l'invite.
Ctrl-C arrête le programme, Ctrl-] quitte mpremote. Pour bouger sans câble, copier le programme sur la
carte (`mpremote cp main.py releve.py :`) : il démarre alors avec elle.
"""

from array import array
from gc import collect
from math import sqrt
from time import sleep_ms, ticks_diff, ticks_ms

from steami import Accelerometer, Buttons, Screen

ecran = Screen()
ecran.begin()
boutons = Buttons()
boutons.begin()
accelerometre = Accelerometer()
accelerometre.begin()

from releve import Recorder  # noqa: E402

DUREE_S = 2
CADENCE_HZ = 50
LIMITE_G = 7.9  # un axe qui l'atteint est au bout de son étendue de mesure (8 g)
PAUSE_MS = 20

TOTAL = DUREE_S * CADENCE_HZ

# Réservés une fois pour toutes, avant la première mesure : 4 octets par valeur.
temps = array('i', bytes(4 * TOTAL))
ax = array('f', bytes(4 * TOTAL))
ay = array('f', bytes(4 * TOTAL))
az = array('f', bytes(4 * TOTAL))

releve = Recorder('ACCEL', 'temps_ms;ax_g;ay_g;az_g;norme_g', ecran)


def norme(x, y, z):
    """La longueur du vecteur (x, y, z)."""
    return sqrt(x * x + y * y + z * z)


def resumer(xs, ys, zs):
    """Rend (plus grande norme, limite atteinte) ; la norme est None sans aucune valeur."""
    maximum = None
    limite = False
    for x, y, z in zip(xs, ys, zs):
        n = norme(x, y, z)
        if n != n:  # nan : le capteur n'a pas répondu
            continue
        if maximum is None or n > maximum:
            maximum = n
        if max(abs(x), abs(y), abs(z)) >= LIMITE_G:
            limite = True
    return maximum, limite


def mesurer():
    """Remplit les tableaux, à la cadence demandée : un retard ne décale pas les mesures suivantes."""
    debut = ticks_ms()
    for k in range(TOTAL):
        attente = k * 1000 // CADENCE_HZ - ticks_diff(ticks_ms(), debut)
        if attente > 0:
            sleep_ms(attente)
        temps[k] = ticks_diff(ticks_ms(), debut)
        ax[k], ay[k], az[k] = accelerometre.read()


def deux(valeur):
    return '{:.2f}'.format(valeur)


def lignes():
    """Les lignes du fichier, une par une, pour ne pas les garder toutes en mémoire."""
    for k in range(TOTAL):
        x, y, z = ax[k], ay[k], az[k]
        yield temps[k], deux(x), deux(y), deux(z), deux(norme(x, y, z))


def afficher(valeur, *details, unite=None):
    ecran.clear()
    ecran.title('Accélération')
    ecran.value(valeur, unit=unite)
    ecran.subtitle(*details)
    ecran.show()


def serie():
    afficher('...', 'Mesure...', 'A sans effet')
    collect()  # le ménage de la mémoire avant, pour ne pas retarder une mesure
    mesurer()
    maximum, limite = resumer(ax, ay, az)
    if maximum is None:
        afficher('--', 'pas de mesure', 'A : démarrer')
        return
    valables = sum(1 for x in ax if x == x)
    releve.retry()  # après une écriture refusée : un nouvel essai par série
    ecrites = releve.record_all(lignes(), TOTAL)
    details = []
    if releve.full:
        details.append('fichier plein')
    elif ecrites < valables:
        details.append('incomplet' if ecrites else 'sans fichier')
    if valables < TOTAL:
        details.append(f'manque {TOTAL - valables}/{TOTAL}')
    if not details:
        details.append('maximum')
    if limite:
        details.append('limite 8 g !')
    if len(details) < 3:  # l'écran n'a que trois lignes
        details.append('A : démarrer')
    afficher(deux(maximum), *details, unite='g')


boutons.was_pressed('A')  # un appui pendant le démarrage ne compte pas
if releve.ready:
    afficher('--', 'A : démarrer')
else:
    afficher('--', 'fichier plein' if releve.full else 'sans fichier', 'A : démarrer')
while True:
    if boutons.was_pressed('A'):
        serie()
        boutons.was_pressed('A')  # un appui pendant la série ne compte pas
    sleep_ms(PAUSE_MS)
