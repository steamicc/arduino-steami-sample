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

## activites/sound-meter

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

## activites/tuner

Copié.

```text

```

Observé (écran, son, LED) : accueil « Jouer une note » seulement. 440 et 450 Hz PAS vérifiés : PC en sourdine. À refaire.

## activites/clap-led

Copié.

```text

```

Observé (écran, son, LED) : accueil « OFF, Nombre : 0 » seulement. Claquements PAS vérifiés : PC en sourdine. À refaire.

## activites/dino-steam

Copié.

```text

```

Observé (écran, son, LED) : accueil, petit saut (A), grand saut (B, nettement plus haut), pause et reprise avec MENU, « PERDU ! » : conformes. Aucun cactus franchi, score resté à 0. Vu une seule fois : un appui simulé sur A a donné deux petits sauts, et un appui sur B fait en l'air a pris effet à l'atterrissage ; pas reproduit ensuite (un appui, un saut). La sonde peut en être la cause : l'écran utilise une broche du même port. À revoir au doigt. TRÈS LENT : environ 0,25 s par image (93 images en 24 s, même durée sonde déconnectée). Cœur à 32 MHz et SPI à 16 MHz, donc 58 ms attendues au minimum par image ; plus de 80 % du temps passe dans la boucle d'envoi SPI octet par octet du cœur STM32duino, qui lit l'horloge à chaque octet.
