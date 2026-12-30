# Essais ExAO à distance : déroulé pour le banc

Branche d'échange, à ne pas fusionner ; elle sera supprimée après les essais. Suivi :
https://github.com/steamicc/arduino-steami-sample/issues/288 et
https://github.com/steamicc/arduino-steami-sample/issues/293.

**Personne au banc. Aucun vrai module Jacdac : le Relay est émulé, aucune pompe, aucun relais.**
Exclus : V1c …1221, DAPLink, zone de configuration, pile radio, option bytes.

## Versions

- Croquis : `main` d'arduino-steami-sample (`eeea803`), STeaMi 0.111.1, cœur 3.1.0. Seuls changements
  (`construire.sh`) : `essai.h` inclus, et `PERIODE_S` à 60 s dans `station-meteo` et
  `assechement-sol`. `arrosage` garde tous ses réglages.
- Programmes MicroPython : `main` de micropython-steami-sample (`5a72fdb`), même changement de période.
- Firmware : `steami-micropython-firmware-v0.97.1.bin` de la release v0.97.1 de micropython-steami-lib
  (sha256 `680a014e…c058c94f`, contrôlé par le script).
- Émulateur : `jacdac-emulator.bin`, compilé depuis arduino-steami-lib `9976cb7`. Modules demandés par le
  script : `env`, `magnet`, `light`, `moisture`, `relay`.
- `SHA256SUMS` : tous les fichiers. Vérifier avec `sha256sum -c SHA256SUMS`.

## Attention : le fichier du volume STeaMi est effacé

Le DAPLink ne garde qu'**un** fichier utilisateur. Ces essais écrivent `REACTION.CSV`, `ACCEL.CSV`,
`METEO.CSV`, `SOL.CSV` et `ARROSE.CSV` dans la carte d'essai : **son fichier actuel est effacé**. Sur la
carte de l'émulateur, rien n'est écrit dans ce fichier : seul le programme du WB55 est remplacé.

Donc, sur la V1c d'essai :

1. Copier à la main `MESURES.CSV` depuis le volume vers le PC, hors du dépôt.
2. L'étape `sauver` lit le fichier deux fois par la carte, exige deux lectures identiques, et note nom,
   taille et sha256. **Comparer ce sha256 à celui de la copie manuelle. S'ils diffèrent, ou si
   l'étape échoue (fichier de plus de 16 Ko par exemple), s'arrêter et me prévenir.** Le contenu lu
   sur le volume peut être plus ancien que la puce si elle a écrit depuis le dernier branchement :
   dans ce cas aussi, me prévenir.
3. L'étape `rendre` réécrit le contenu et le nom, relit tout et compare. Le volume ne montre le
   fichier rendu qu'après une vraie coupure de courant (USB et batterie).

Si effacer puis rendre ce fichier n'est pas acceptable, prendre une autre V1c (sauf …1221) ou ne pas
faire l'essai : aucune étape ne marche sans écrire dans ce fichier.

Ne pas publier la sauvegarde : `releves/sauvegarde.*` ne se commite pas (déjà ignoré).

## Étapes

Demande `pyserial` et `mpremote`. Dans un worktree de cette branche, `C` = port de la V1c, `E` = port de
la carte émulateur (`/dev/serial/by-id/…`), `F` = chemin du firmware v0.97.1 (`.bin`).

0. « Libre » de chaque session du Dell. Copier `banc-exao/jacdac-emulator.bin` sur le volume de la carte
   émulateur, sans `FAIL.TXT`. Les deux cartes reliées par le câble Jacdac sans 5 V, aucun autre module.
1. `python3 banc-exao/piloter.py sauver --carte C --firmware F` : 1 à 2 min.
2. `python3 banc-exao/piloter.py fichiers --carte C --emulateur E --firmware F` : 45 min environ. Pour
   chaque programme : fichier commencé en MicroPython, continué en Arduino, puis lu ; puis commencé en
   Arduino, continué en MicroPython, puis lu. `temps-reaction` essaie aussi la croix.
3. `python3 banc-exao/piloter.py arrosage --carte C --emulateur E --firmware F` : 65 min.
4. `python3 banc-exao/piloter.py televerser --carte C --emulateur E --firmware F` : 15 min environ.
5. `python3 banc-exao/piloter.py rendre --carte C --firmware F`, puis `battery_status` sur les deux
   cartes, comme d'habitude.
6. Commiter `banc-exao/releves/` (sans la sauvegarde) sur cette branche et pousser.

Chaque étape finit par une ligne `OK <étape>` ou `ÉCHEC <étape> : raison`. En cas d'échec, garder le
relevé, relancer l'étape **une** fois (`--programme NOM` pour un seul programme de l'étape 2), et passer
à la suivante si elle échoue encore. **`rendre` se fait dans tous les cas.** Si le temps manque :
1, 2 (`--programme temps-reaction`), 3, 4, 5.

La croix est simulée par l'expandeur : sa broche passe en sortie basse 120 ms, et la bibliothèque
lit cet appui par l'I2C. A est simulé par la broche du STM32. Cela me suffit, et je ne le
présenterai pas comme de vrais appuis. La LED verte s'allume 0,2 s par essai, le buzzer fait des bips brefs.

## Ce qui est attendu

| Étape | Attendu |
| --- | --- |
| fichiers | Jamais « Autre fichier » ; un seul en-tête ; une ligne vide entre les deux séries ; fichier identique à la console |
| croix | Droite et gauche changent son / lumière, haut et bas distrait oui / non ; la série suit ces réglages |
| arrosage | 3600 s sans `RESET_CHIEN` ni `DEMARRAGE` ; relais émulé fermé 3 s environ par dose, ouvert sinon ; `ARROSE.CSV` part de 12 500 octets, commencé en MicroPython |
| televerser | Téléversement complet, sans `FAIL.TXT`, et nouveau programme qui démarre, 8 fois : croquis ou MicroPython, hors d'une dose ou pendant |
| relais après | Hors d'une dose : ouvert. Pendant une dose : **fermé** est normal (l'en-tête du croquis prévient) ; le démarrage suivant d'`arrosage` doit le rouvrir |
