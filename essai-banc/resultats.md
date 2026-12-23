# Projets Arduino : essais sur carte

## activites/snake

Copié.

```text
:            4178 mV
State of charge:    100 %
Remaining capacity: 577 mAh
State of health:    91 %
Voltage:            4178 mV
State of charge:    100 %
Remaining capacity: 577 mAh
State of health:    91 %
Voltage:            4178 mV
State of charge:    100 %
Remaining capacity: 577 mAh
State of health:    91 %
Voltage:            4178 mV
State of charge:    100 %
Remaining capacity: 577 mAh
State of health:    91 %
Voltage:            4178 mV
State of charge:    100 %
Remaining capacity: 577 mAh
State of health:    91 %
<DAPLink:Overflow>
```

Observé (écran, son, LED) : accueil, départ avec MENU, virages avec A et B, « PERDU ! », nouvelle partie avec MENU : conforme. Aucun fruit mangé, score resté à 0. Le texte série ci-dessus vient du programme précédent (battery_status), resté dans la mémoire du DAPLink.

## activites/tic-tac-toe

Copié.

```text

```

Observé (écran, son, LED) : accueil, puis « Croix gagne ! » en colonne au 7e jeton : conforme.

## activites/sound-meter (premier passage, PC en sourdine)

Copié.

```text
53.0 dB SPL (max 60.2)
53.3 dB SPL (max 60.2)
52.4 dB SPL (max 60.2)
52.9 dB SPL (max 60.2)
51.2 dB SPL (max 60.2)
51.3 dB SPL (max 60.2)
52.8 dB SPL (max 60.2)
55.3 dB SPL (max 60.2)
57.9 dB SPL (max 60.2)
51.4 dB SPL (max 60.2)
51.6 dB SPL (max 60.2)
54.7 dB SPL (max 60.2)
...
50.1 dB SPL (max 77.7)
51.4 dB SPL (max 77.7)
51.1 dB SPL (max 77.7)
57.6 dB SPL (max 77.7)
54.1 dB SPL (max 77.7)
53.2 dB SPL (max 77.7)
53.9 dB SPL (max 77.7)
55.2 dB SPL (max 77.7)
56.1 dB SPL (max 77.7)
54.4 dB SPL (max 77.7)
52.1 dB SPL (max 77.7)
52.3 dB SPL (max 77.7)
```

Observé (écran, son, LED) : mesure et jauge affichées (51 à 58 dB SPL). La montée avec le 1 kHz n'est PAS vérifiée : la sourdine du PC est revenue pendant le son. À refaire.

## activites/tuner (premier passage, PC en sourdine)

Copié.

```text

```

Observé (écran, son, LED) : accueil « Jouer une note » seulement. 440 et 450 Hz PAS vérifiés : PC en sourdine. À refaire.

## activites/clap-led (premier passage, PC en sourdine)

Copié.

```text

```

Observé (écran, son, LED) : accueil « OFF, Nombre : 0 » seulement. Claquements PAS vérifiés : PC en sourdine. À refaire.

## activites/dino-steam

Copié.

```text

```

Observé (écran, son, LED) : accueil, petit saut (A), grand saut (B, nettement plus haut), pause et reprise avec MENU, « PERDU ! » : conformes. Aucun cactus franchi, score resté à 0. Vu une seule fois : un appui simulé sur A a donné deux petits sauts, et un appui sur B fait en l'air a pris effet à l'atterrissage ; pas reproduit ensuite (un appui, un saut). La sonde peut en être la cause : l'écran utilise une broche du même port. À revoir au doigt. TRÈS LENT : environ 0,25 s par image (93 images en 24 s, même durée sonde déconnectée). Cœur à 32 MHz et SPI à 16 MHz, donc 58 ms attendues au minimum par image ; plus de 80 % du temps passe dans la boucle d'envoi SPI octet par octet du cœur STM32duino, qui lit l'horloge à chaque octet.

# Deux V1c (…5819 et …1221), 25 s d'écoute par combinaison

## activites/ble-steami-adv sur les deux cartes

La …5819 reçoit 35 fois la distance de l'autre (1629 à 1647 mm), la …1221 la reçoit 31 fois (107 à 111 mm).
L'écran de la …5819 montre les deux distances. Écran de la …1221 pas vu (hors webcam).

## activites/ble-steami-adv (…5819) avec activites/ble-steami-adv-radio (…1221)

Reçu dans les deux sens : 25 fois sur la …5819 (1638 à 1647 mm), 15 fois sur la …1221 (107 à 110 mm).
Le nom de la version SteamiRadio est bien celui de la puce (STeaMi-4B32).

## activites/ble-hot-cold

Sans appui, passe seul à CHERCHEUR après 10 s, comme prévu : « RECHERCHE... », « Écoute de Beacon_M1 ».
Menu, trésor, zones et bips : PAS essayés (croix et présence nécessaires).

## activites/ble-room-mapper et activites/ble-trilateration

Menus affichés (SCANNER / BALISE, MOBILE / BALISE). Rien d'autre n'est essayé.

# Pilote GC9A01 corrigé (arduino-steami-lib#591), …5819

drawing-apres.bin : show() entre 57 793 et 57 800 us, image juste. dino-apres.bin : premier cactus en 10 s environ
au lieu de 24 (environ 0,107 s par image), partie normale. Accélération après un cactus franchi : pas essayée.

## activites/sound-meter

Copié.

```text
56.1 dB SPL (max 61.1)
56.8 dB SPL (max 61.1)
58.3 dB SPL (max 61.1)
58.6 dB SPL (max 61.1)
58.3 dB SPL (max 61.1)
57.2 dB SPL (max 61.1)
57.7 dB SPL (max 61.1)
58.8 dB SPL (max 61.1)
56.7 dB SPL (max 61.1)
57.2 dB SPL (max 61.1)
56.9 dB SPL (max 61.1)
55.9 dB SPL (max 61.1)
...
81.5 dB SPL (max 82.2)
81.6 dB SPL (max 82.2)
81.5 dB SPL (max 82.2)
81.6 dB SPL (max 82.2)
81.4 dB SPL (max 82.2)
64.4 dB SPL (max 82.2)
59.7 dB SPL (max 82.2)
58.7 dB SPL (max 82.2)
57.2 dB SPL (max 82.2)
58.9 dB SPL (max 82.2)
59.2 dB SPL (max 82.2)
59.2 dB SPL (max 82.2)
```

Observé (écran, son, LED) : conforme. La jauge passe d'environ 57 à 82 dB SPL avec un son de 1 kHz et devient rouge, puis redescend. Son joué par le haut-parleur du PC : valeurs non comparées à un sonomètre.

## activites/tuner

Copié.

```text
441.2 Hz  A4 +5 cents
441.2 Hz  A4 +5 cents
440.7 Hz  A4 +3 cents
440.3 Hz  A4 +1 cents
441.0 Hz  A4 +4 cents
440.7 Hz  A4 +3 cents
440.7 Hz  A4 +3 cents
441.4 Hz  A4 +5 cents
440.3 Hz  A4 +1 cents
441.1 Hz  A4 +4 cents
439.9 Hz  A4 -1 cents
441.2 Hz  A4 +5 cents
...
448.8 Hz  A4 +34 cents
450.9 Hz  A4 +42 cents
450.5 Hz  A4 +41 cents
452.8 Hz  A4 +50 cents
450.5 Hz  A4 +41 cents
451.0 Hz  A4 +43 cents
451.0 Hz  A4 +43 cents
449.4 Hz  A4 +37 cents
451.9 Hz  A4 +46 cents
452.2 Hz  A4 +47 cents
450.4 Hz  A4 +41 cents
450.4 Hz  A4 +40 cents
```

Observé (écran, son, LED) : conforme. 440 Hz : A4, -1 à +5 cents sur les lignes ci-dessus. 450 Hz : A4, +34 à +50 cents (valeur exacte : +39).


## activites/clap-led

Copié.

```text
Claquement 1 : LED allumée
Claquement 2 : LED éteinte
```

Observé (écran, son, LED) : conforme avec deux bips de 0,1 s à 1 kHz (environ 82 dB SPL, seuil du croquis : 80) : LED bleue et « ON », puis éteinte et « OFF », Nombre : 2. Un premier essai avec un bruit plus bref n'a rien déclenché, sans doute sous le seuil. Vrais claquements de mains : pas essayés.

# Pas fait (2026-12-23)

- activites/ble-hot-cold : le jeu à deux cartes (menu à la croix, TRÉSOR, zones de proximité, bips), faute de temps au banc.
- activites/dino-steam : le double saut vu une fois, à vérifier au doigt.
- activites/clap-led : vrais claquements de mains.
