# Trilatération BLE : fiche d'activité

> **Durée** : 2 h  
> **Matériel** : 4 cartes STeaMi (3 balises et 1 mobile), un mètre ruban, un ordinateur

Cette fiche accompagne le croquis [`ble-trilateration.ino`](ble-trilateration.ino). Les quatre cartes font tourner le même croquis ; le rôle (balise ou mobile) se choisit au menu de la carte. Le programme jumeau en MicroPython est `activites/ble-trilateration` de `micropython-steami-sample` : même plan à l'écran, même trame d'annonce, donc des balises MicroPython servent une carte mobile Arduino, et l'inverse.

Parcours de localisation BLE : dernière étape, après `ble-room-mapper`, dont les mesures de RSSI aident à étalonner ce programme.

---

## Objectifs

- Repérer un espace réel avec un repère cartésien en centimètres, à partir de mesures au mètre ruban.
- Comprendre la trilatération BLE : RSSI, puis distance, puis position (x, y).
- Lire en temps réel une position sur un plan dessiné à l'écran de la carte.
- Étalonner un modèle de propagation à partir de mesures (RSSI à 1 m et à 2 m).
- Appliquer un lissage exponentiel et une bande morte à une mesure bruitée.
- Suivre une chaîne complète de traitement embarqué : capteur radio, calcul, affichage.

---

## Matériel

| Quantité | Élément |
| --- | --- |
| 3 | Cartes STeaMi (rôle : balise) |
| 1 | Carte STeaMi (rôle : mobile) |
| 1 | Mètre ruban (5 m ou plus) |
| 1 | Ordinateur avec un moniteur série (115200 bauds) et de quoi téléverser le croquis (voir « Téléverser le croquis ») |
| 1 | Salle de classe ou couloir dégagé |

Les quatre cartes (V1a, V1b ou V1c) ont la pile radio BLE installée sur le second cœur. Quand `BLE.begin()` échoue, le croquis écrit `BLE indisponible : vérifier la pile radio de la carte` sur le moniteur série : vérifier alors la pile radio (voir la page « Pile radio Bluetooth » du wiki).

---

## Mise en place de la salle

### 1. Choisir les positions des balises

Les trois balises forment un **triangle non dégénéré** qui couvre la zone de déplacement. Un triangle rectangle ou isocèle convient bien ; éviter trois balises alignées (le calcul échoue alors, le dénominateur de la résolution est nul).

Les balises portent les noms `Beacon_M1`, `Beacon_M2` et `Beacon_M3`. Disposition du programme, mesurée dans la salle où il a été écrit :

```text
            M3 (330, 278)
             *


  * M1 (0, 0)                   * M2 (420, 0)
```

### 2. Mesurer

1. Poser **M1** dans un coin de la salle : c'est l'**origine (0, 0)**.
2. Poser **M2** le long d'un mur à partir de M1 et relever la distance, en **cm**.
3. Poser **M3** en un troisième point, mesurer ses distances à M1 et à M2, puis en déduire ses coordonnées (x, y) par trigonométrie ou avec une équerre.

> Astuce : un angle droit entre M1-M2 et M1-M3 simplifie le calcul des coordonnées.

```text
Y (cm)
↑
|        M3
|
|
+----------→ X (cm)
M1       M2
```

- **Origine (0, 0)** : la balise M1, coin de référence.
- **Axe X** : la longueur de la salle (de M1 vers M2).
- **Axe Y** : la largeur de la salle ; sur l'écran, Y monte vers le haut.
- **Unité** : le centimètre.

### 3. Renseigner les mesures dans le programme

Dans `ble-trilateration.ino`, adapter les positions des balises (en cm) :

```cpp
const int POSITION_X[NB_BALISES] = {0, 420, 330};
const int POSITION_Y[NB_BALISES] = {0, 0, 278};
```

Les deux constantes `CENTRE_X` et `CENTRE_Y` (centre du triangle) sont écrites avec les mêmes valeurs, `(0 + 420 + 330) / 3` et `(0 + 0 + 278) / 3` : les recalculer aussi, sans quoi le rejet des positions trop éloignées du centre se fait autour d'un mauvais point.

Le plan à l'écran représente un espace de `SPACE_W` × `SPACE_H` cm (450 × 310 par défaut). Adapter ces deux valeurs pour que le triangle des balises y tienne :

```cpp
const double SPACE_W = 450;
const double SPACE_H = 310;
```

Deux bornes dépendent aussi de la salle : `MAX_DIST_CM` (430 : un peu plus que la plus grande distance réelle, ici 420 cm de M1 à M2) et `MAX_VALID_DIST_CM` (550 : une position plus loin que cela du centre du triangle est rejetée).

---

## Étalonnage

### Le modèle

Chaque balise a deux paramètres de propagation :

```cpp
const int RSSI_REF[NB_BALISES] = {-75, -75, -80};
const double PATH_LOSS_N[NB_BALISES] = {3.99, 4.32, 2.66};
```

| Paramètre | Sens |
| --- | --- |
| `RSSI_REF` | RSSI mesuré à 1 m de la balise (dBm) |
| `PATH_LOSS_N` | exposant d'affaiblissement `n` de la balise, tiré des RSSI à 1 m et à 2 m : `n = (RSSI_ref - RSSI_2m) / (10 × log10(2))`, soit environ `(RSSI_1m - RSSI_2m) / 3` |

Les valeurs du programme viennent de la salle où il a été écrit et sont à mesurer de nouveau :

| Balise | RSSI à 1 m | RSSI à 2 m | n |
| --- | --- | --- | --- |
| M1 | -75 | -87 | 3,99 |
| M2 | -75 | -88 | 4,32 |
| M3 | -80 | -88 | 2,66 |

### Procédure

1. Lancer le rôle **mobile** sur la carte mobile, les trois balises étant en marche.
2. Ouvrir le moniteur série à 115200 bauds : la carte mobile y écrit chaque seconde le RSSI moyen de chaque balise entendue récemment, au format `RSSI: {'Beacon_M1': -72, 'Beacon_M2': -78, 'Beacon_M3': -80}` (valeurs données à titre d'exemple).
3. Poser la carte mobile à **1 m**, puis à **2 m**, de chaque balise, et relever le RSSI affiché une fois la valeur stabilisée.
4. Reporter le RSSI à 1 m dans `RSSI_REF` et calculer `n` avec la formule ci-dessus pour `PATH_LOSS_N`.
5. Vérifier : poser la carte mobile en un point connu (par exemple le centre du triangle) et comparer la position affichée sur le plan à la position réelle.

> À l'intérieur, avec murs et meubles, un exposant `n` entre 3 et 4,5 est courant ; 2 correspond à l'espace libre.

Mesurer avec la carte mobile elle-même : un autre récepteur, comme un téléphone, ne donne pas le même RSSI.

---

## Mettre le programme sur les cartes

Le même croquis se téléverse sur les quatre cartes. Au choix :

- depuis le wiki, avec le bouton « Essayer sur la carte » de l'activité « Positionnement par trilatération » (page Bluetooth des activités Arduino) ;
- ou en compilant avec `arduino-cli`, depuis la racine du dépôt `arduino-steami-sample` : `scripts/compile-examples.sh build/bins` produit `build/bins/activites/ble-trilateration.bin`, à copier sur le volume `STeaMi` de la carte.

Brancher et téléverser **une carte à la fois**.

---

## Utiliser le programme

Au démarrage, la carte affiche le menu **CHOIX MODE** : les boutons HAUT et BAS du D-PAD parcourent les choix, DROITE valide, GAUCHE revient toujours au menu.

### Les balises

Sur chacune des trois cartes balises : choisir **BALISE**, puis **CHOIX BALISE** et le nom `Beacon_M1`, `Beacon_M2` ou `Beacon_M3` (un nom différent par carte). L'écran affiche `BALISE`, le nom choisi et `En émission` : la carte annonce son nom seul, en annonce non connectable. La poser à la position de la balise correspondante.

Après un redémarrage, le menu revient : les balises sont à reconfigurer (mode et nom) à chaque mise sous tension.

### La carte mobile

Sur la quatrième carte : choisir **MOBILE**. L'écran affiche `TRILATÉRATION` et `Recherche...`, puis le plan.

---

## Lire le plan à l'écran

Le plan est un cadre qui représente la salle (450 × 310 cm par défaut), l'origine en bas à gauche :

| Élément | Signification |
| --- | --- |
| Petit carré clair, avec `M1`, `M2` ou `M3` | Position fixe de la balise correspondante |
| Point blanc | Position estimée de la carte mobile |
| Texte en bas, par exemple `M1:185cm` | Distance estimée à chaque balise entendue récemment, en cm |
| `Recherche...` et `GAUCHE : menu` en bas | Aucune balise entendue pour l'instant |

Points à connaître, tirés du programme :

- Le point n'apparaît qu'une fois les **trois** balises entendues. Une balise muette depuis plus de 3 s est ignorée : sa distance disparaît du bas de l'écran et le point reste là où il était.
- Les distances ne dépassent jamais la borne de distance maximale (430 cm par défaut) : au-delà, le signal est trop faible pour être fiable.
- Une position calculée trop loin du centre du triangle (plus de 550 cm par défaut) est rejetée : le point ne bouge pas.
- Le point ne bouge que si la position lissée s'éloigne de plus de 15 cm de la position affichée (bande morte) : un déplacement lent mais régulier finit par le faire suivre.
- Le plan est aux mêmes proportions sur tous les écrans : la V1a et la V1b ont un écran de 128 pixels, la V1c un écran rond de 240 pixels.

---

## Déroulé suggéré (2 h)

**Phase 1 : mise en place (25 min).** Les élèves choisissent les positions, mesurent, calculent les coordonnées de M1, M2 et M3 et les reportent dans le programme.

**Phase 2 : téléversement et rôles (15 min).** Mettre le programme sur les quatre cartes, régler les trois balises, les poser à leur position.

**Phase 3 : étalonnage (30 min).** Relever les RSSI à 1 m et à 2 m de chaque balise, calculer `n`, renseigner les constantes, recharger le programme sur la carte mobile.

**Phase 4 : observation statique (10 min).** Un élève tient la carte mobile immobile en un point connu ; la classe compare le point à l'écran et la position réelle.

**Phase 5 : déplacement (25 min).** Marcher lentement de M1 vers M2, puis librement dans la salle, et observer le point.

**Phase 6 : bilan (15 min).** Questions ci-dessous.

À observer : près d'une balise la position est précise ; au milieu du triangle elle erre de quelques dizaines de centimètres ; une personne entre la carte mobile et une balise écarte le point de cette balise.

---

## Questions et prolongements

- Pourquoi faut-il au moins trois balises ? Que se passe-t-il avec trois balises alignées ?
- Que montre l'écran quand une balise s'éteint ? Que fait le point ?
- Pourquoi la position est-elle moins précise au milieu du triangle que près d'une balise ?
- Quelles sont les limites de la trilatération BLE à l'intérieur (murs, personnes, orientation de la carte) ?
- Changer `ALPHA` (0,15 par défaut) : proche de 1 le point saute, proche de 0 il traîne. Quel compromis entre réactivité et stabilité ?
- Changer `MIN_MOVE_CM` (15 par défaut) et `RSSI_SAMPLES` (8 par défaut) : que devient le point ?
- Remplacer une balise Arduino par une carte MicroPython (programme `activites/ble-trilateration` de `micropython-steami-sample`) : la carte mobile fonctionne-t-elle encore ?
- Refaire l'étalonnage dans une autre salle : quelles valeurs changent ?

---

## Notions mathématiques

### RSSI vers distance

$$d = 10^{\frac{RSSI_{ref} - RSSI}{10 \times n}} \times 100 \text{ cm}$$

La distance est bornée par la valeur maximale du programme (430 cm par défaut).

### Trilatération

Avec trois distances $r_1, r_2, r_3$ aux balises $(x_1,y_1)$, $(x_2,y_2)$, $(x_3,y_3)$, la soustraction des équations des cercles donne deux équations linéaires :

$$A \cdot x + B \cdot y = C$$
$$D \cdot x + E \cdot y = F$$

résolues par la règle de Cramer.

### Lissage exponentiel

$$x_{filtre} = \alpha \cdot x_{nouveau} + (1 - \alpha) \cdot x_{filtre}$$

Avec $\alpha = 0{,}15$ : forte inertie, position stable. La bande morte de 15 cm évite que le point tremble sur place ; elle n'agit que sur la position affichée.

