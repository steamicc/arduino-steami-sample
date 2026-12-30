"""ExAO : mesurer son temps de réaction (son ou lumière, avec ou sans distraction).

D'après la fiche Temps de réaction d'une demi-seconde et la fiche Distraction et temps de réaction du projet The Dexter Lab (Wiki@LAB), CC BY-SA 4.0.

Au repos, la croix directionnelle règle l'expérience : DROITE ou GAUCHE change le signal (son ou
lumière : la LED verte de la carte), HAUT ou BAS dit si l'essai se fait avec une distraction (un
téléphone, une conversation...), « oui » ou « non ». Le bouton A lance une série de 5 essais, avec
les réglages figés pour toute la série. Un essai : attente au hasard de 2 à 5 secondes, puis le
signal (un bip, ou la LED allumée 0,2 seconde), puis appui sur A le plus vite possible. L'écran
donne le temps de réaction en millisecondes, et la moyenne de la série à la fin. L'appui qui lance la
série ne compte pas comme réponse.

Un appui avant le signal, ou moins de 100 ms après (c'est une anticipation, pas une réaction),
affiche « Trop tôt » : l'essai n'est pas enregistré et recommence. Sans appui dans les 3 secondes :
« Pas de réponse », l'essai recommence. Comparer le son et la lumière, ou avec et sans distraction,
demande des séries séparées : aucune moyenne n'est faite entre des réglages différents.

Chaque essai valable est écrit dans le fichier du disque USB de la carte, REACTION.CSV, et sur la
console série : `essai;signal;distraction;temps_ms` (essai de 1 à 5 dans la série). La puce de la
carte ne garde qu'un seul fichier, partagé avec les autres programmes : si un autre fichier est là,
l'écran le dit (B l'efface, A continue sans fichier). Les nouveaux essais s'ajoutent à la suite, même
après un redémarrage (une ligne vide sépare les séries de deux démarrages) ; pour repartir d'un fichier vide, tenir le bouton B pendant le démarrage
jusqu'au message « Effacement ». Pour voir le fichier sur le lecteur STEAMI, débrancher le câble USB,
et aussi la batterie si elle est branchée, puis rebrancher (le bouton Reset ne suffit pas). Sans
fichier (pas de disque, écriture refusée, ou choix « sans fichier »), l'écran indique « 3/5 sans
fich. » et les essais continuent, visibles sur la console.

Ne pas toucher la croix pendant un essai : le temps serait allongé de quelques dizaines de
millisecondes (la lecture du bouton A attend alors la croix).

Exactitude : le temps est celui que le programme voit en lisant le bouton, avec le délai du bip ou
de la LED ; son exactitude reste à mesurer. Le temps de réaction varie d'un essai à l'autre : se fier
à la moyenne d'au moins une série, pas à un essai seul.

Matériel : la carte seule (bouton A, croix directionnelle, LED, buzzer, écran, disque USB), sur
toutes les révisions.

Firmware STeaMi MicroPython v0.86.1 ou plus récent.

Lancer depuis le dossier du programme : `mpremote mount . repl`, puis `import main` à l'invite.
Ctrl-C arrête le programme (la LED est éteinte), Ctrl-] quitte mpremote.
"""

from random import randint
from time import sleep_ms, ticks_diff, ticks_ms

from steami import Buttons, Led, Screen, tone

ecran = Screen()
ecran.begin()
boutons = Buttons()
boutons.begin()
led = Led()

from releve import Recorder  # noqa: E402

ESSAIS_PAR_SERIE = 5
ATTENTE_MIN_MS = 2000
ATTENTE_MAX_MS = 5000
SIGNAL_MS = 200
DELAI_MS = 3000
REACTION_MIN_MS = 100
MESSAGE_MS = 2000
FIN_MS = 4000
PAUSE_MS = 2

releve = Recorder('REACTION', 'essai;signal;distraction;temps_ms', ecran)

son = True
distraction = False


def afficher(signal, avec, valeur, detail, unite=None):
    """Le signal est dans le titre, la distraction sur la dernière ligne (14 caractères au plus)."""
    ecran.clear()
    ecran.title('Son' if signal else 'Lumière')
    ecran.value(valeur, unit=unite)
    ecran.subtitle(detail, f'distrait : {"oui" if avec else "non"}')
    ecran.show()


def repos():
    """Règle le signal et la distraction avec la croix, jusqu'à l'appui sur A."""
    global son, distraction
    for nom in ('A', 'UP', 'DOWN', 'LEFT', 'RIGHT'):
        boutons.was_pressed(nom)
    afficher(son, distraction, '--', 'A : démarrer')
    while not boutons.was_pressed('A'):
        if boutons.was_pressed('RIGHT') or boutons.was_pressed('LEFT'):
            son = not son
            afficher(son, distraction, '--', 'A : démarrer')
        if boutons.was_pressed('UP') or boutons.was_pressed('DOWN'):
            distraction = not distraction
            afficher(son, distraction, '--', 'A : démarrer')
        sleep_ms(PAUSE_MS * 10)


def essai(signal, avec):
    """Un essai : rend le temps en ms, ou None (« Trop tôt » ou « Pas de réponse » déjà dit)."""
    boutons.was_pressed('A')
    afficher(signal, avec, '...', 'Attendre...')
    debut = ticks_ms()
    attente = randint(ATTENTE_MIN_MS, ATTENTE_MAX_MS)
    while ticks_diff(ticks_ms(), debut) < attente:
        if boutons.was_pressed('A'):
            return refus(signal, avec, 'Trop tôt')
        sleep_ms(PAUSE_MS)
    try:
        if signal:
            tone(880, SIGNAL_MS)
        else:
            led.on(Led.GREEN)
        depart = ticks_ms()
        allumee = not signal
        while ticks_diff(ticks_ms(), depart) < DELAI_MS:
            if boutons.was_pressed('A'):
                temps = ticks_diff(ticks_ms(), depart)
                if temps < REACTION_MIN_MS:
                    return refus(signal, avec, 'Trop tôt')
                return temps
            if allumee and ticks_diff(ticks_ms(), depart) >= SIGNAL_MS:
                led.off()
                allumee = False
            sleep_ms(PAUSE_MS)
    finally:
        led.off()
    return refus(signal, avec, 'Pas de réponse')


def refus(signal, avec, message):
    led.off()
    afficher(signal, avec, '--', message)
    print(message)
    sleep_ms(MESSAGE_MS)


def serie():
    signal = son
    avec = distraction
    temps = []
    while len(temps) < ESSAIS_PAR_SERIE:
        duree = essai(signal, avec)
        if duree is None:
            continue
        temps.append(duree)
        ecrit = releve.record(
            len(temps), 'son' if signal else 'lumiere', 'oui' if avec else 'non', duree
        )
        numero = f'{len(temps)}/{ESSAIS_PAR_SERIE}'
        afficher(signal, avec, duree, numero if ecrit else numero + ' sans fich.', 'ms')
        sleep_ms(MESSAGE_MS)
    afficher(signal, avec, sum(temps) // len(temps), 'moyenne', 'ms')
    sleep_ms(FIN_MS)


try:
    while True:
        repos()
        serie()
finally:
    led.off()
