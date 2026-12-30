"""Enregistre des mesures dans le fichier CSV du disque USB de la carte et sur la console.

Module commun : la version de référence est dans `modules/`, chaque exemple en
garde une copie (voir `modules/README.md`).

    from releve import Recorder

    recorder = Recorder('REACTION', 'essai;temps_ms', ecran)
    recorder.record(1, 312)

La puce DAPLink de la carte ne garde **qu'un seul fichier utilisateur**, partagé par tous les
programmes : `Recorder` le nomme `<name>.CSV`. Au démarrage, il lit le début du fichier :

- vide : il écrit l'en-tête (`header`) ;
- il commence par ce même en-tête : les lignes s'ajoutent à la suite, même après un redémarrage.
  La première écriture commence par un saut de ligne : une ligne vide sépare donc les séries de deux
  démarrages. Après une coupure de courant, la dernière ligne d'avant peut être incomplète, et le
  saut de ligne la termine ;
- c'est le fichier d'une autre activité : l'écran dit « Autre fichier » ; B l'efface et crée le
  nouveau, A continue sans fichier (console seulement) et laisse l'ancien intact ;
- B tenu pendant le démarrage : le fichier est effacé tout de suite. Tenir B **jusqu'au message
  « Effacement »** (l'effacement prend de 0,4 s à 20 s selon le fichier ; sur un fichier vide, le
  message s'affiche et rien n'est effacé).

`Recorder` crée son propre `steami.Buttons` pour lire A et B ; l'écran sert aux messages seulement
(« Effacement », « Pas de disque »... visibles 2 s quand ils signalent un échec). Chaque ligne va
dans le fichier et sur la console série ; une ligne qui contient `nan` n'est ni écrite ni affichée.
`ready` devient faux dès qu'une écriture échoue (disque absent ou plein) et l'enregistrement
**s'arrête jusqu'au redémarrage** : les lignes suivantes restent affichées sur la console, sans
nouvel essai d'écriture, sauf si le programme appelle `retry()`.

**Firmware v0.86.1 ou plus récent** : avant, effacer un fichier de plus de 4 Ko ou écrire vers 12 Ko
pouvait bloquer le bus I2C interne (plus aucun capteur, jusqu'à la coupure de l'USB et de la batterie).

**Taille limitée à 16 000 octets**, tous démarrages cumulés (de 800 à 1 600 lignes de 10 à 20 octets) :
l'écriture ralentit avec la taille du fichier, et rien n'a été essayé au-delà de 16 320 octets. La taille d'un fichier commencé est trouvée au
démarrage par dichotomie sur ses secteurs, et chaque écriture (même refusée) s'ajoute. Une écriture
qui dépasserait la limite n'est pas envoyée : `ready` et `full` valent False et True, et l'écran
garde « Fichier plein » (copier le fichier, puis B au démarrage pour effacer). Un fichier qui laisse
moins de 100 octets libres au démarrage donne le même choix que « Autre fichier » (B efface, A
continue sans fichier, `full` vrai). L'écriture dure environ 6 ms par octet, et 150 ms par tranche
de 30 octets : `record_all()` regroupe les lignes pour l'accélérer.
"""

import time

from steami import Buttons, Steami, UsbFile

_BLOCK_BYTES = 240
_MESSAGE_MS = 2000
_BRIEF_MS = 500
_ERASED = 0xFF
_SECTOR = 256
# Taille maximale du fichier, tous démarrages cumulés. Écrire et effacer 16 320 octets a été essayé
# sur V1c ; vers 24 Ko, par calcul, le DAPLink 2026-11-29.5 peut répondre trop tard et bloquer le bus.
_MAX_BYTES = 16000
_FULL_MARGIN = 100  # moins d'octets libres que cela au démarrage : fichier déjà plein


def _is_nan(value):
    if isinstance(value, str):
        return value.strip().lower() == 'nan'
    return value != value


def _has_nan(values):
    for value in values:
        if _is_nan(value):
            return True
    return False


def _first_line(header):
    """Compare le début du fichier à `header` : ('none' (pas de disque), 'empty', 'same' ou 'other', flash)."""
    try:
        flash = Steami.daplink_flash()
        if flash is None:
            return 'none', None
        sector = bytes(flash.read_sector(0))
    except OSError:
        return 'none', None
    if sector[0] == _ERASED:
        return 'empty', flash
    wanted = header.encode()
    start = sector[: len(wanted) + 2]
    if start.startswith(wanted) and start[len(wanted) :][:1] in (b'\n', b'\r'):
        return 'same', flash
    return 'other', flash


def _file_size(flash):
    """Taille du fichier en octets, par dichotomie sur les secteurs (un octet 0xFF marque la fin).

    Rend `_MAX_BYTES + 1` quand le fichier va au-delà de la limite. Peut lever OSError.
    """
    last = _MAX_BYTES // _SECTOR + 1
    if bytes(flash.read_sector(last)).find(b'\xff') < 0:
        return _MAX_BYTES + 1
    low, high = 0, last  # le secteur `high` contient une fin ; ceux d'avant `low` sont pleins
    while low < high:
        mid = (low + high) // 2
        if bytes(flash.read_sector(mid)).find(b'\xff') >= 0:
            high = mid
        else:
            low = mid + 1
    return low * _SECTOR + bytes(flash.read_sector(low)).find(b'\xff')


class Recorder:
    """Un fichier `<name>.CSV` sur le disque USB, plus la console série."""

    def __init__(self, name, header, screen):
        self._file = UsbFile()
        self._screen = screen
        self.ready = False
        self.full = False
        self._opened = False  # le démarrage a ouvert le fichier de cette activité
        self._lead = False
        self._size = 0  # octets du fichier, écritures refusées comprises
        print(header)
        state, flash = _first_line(header)
        if state == 'none':
            self._failure('--', 'Pas de disque')
            return
        buttons = Buttons()
        buttons.begin()
        erase = buttons.is_pressed('B')
        title = None
        if state == 'other':
            title = 'Autre fichier'
        elif state == 'same' and not erase:
            try:
                self._size = _file_size(flash)
            except OSError:
                self._failure('--', 'Pas de disque')
                return
            if self._size > _MAX_BYTES - _FULL_MARGIN:
                title = 'Fichier plein'
        if title and not erase:
            # 128 px : trop long, sur le « ? ».
            other = 'A : continuer' if screen.width < 200 else 'A : sans fichier'
            self._message('?', 'B : effacer', other, title=title)
            while True:
                if buttons.was_pressed('B'):
                    erase = True
                    break
                if buttons.was_pressed('A'):
                    self.full = title == 'Fichier plein'
                    return
                time.sleep_ms(20)
        if erase:
            self._message('...', 'Effacement')
            if state == 'empty':
                time.sleep_ms(_BRIEF_MS)
            elif not self._file.clear():
                self._failure('--', 'Effacement', 'impossible')
                return
            else:
                state = 'empty'
            self._size = 0
        if not self._file.set_name(name, 'CSV'):
            self._failure('--', 'Pas de disque')
            return
        if state == 'empty':
            self._size = len(header.encode()) + 1
            if not self._file.write_line(header):
                self._failure('--', 'Pas de disque')
                return
        self._lead = state == 'same'
        self.ready = True
        self._opened = True

    def _message(self, text, *details, title='Relevé'):
        screen = self._screen
        screen.clear()
        screen.title(title)
        screen.value(text)
        screen.subtitle(*details)
        screen.show()

    def _failure(self, text, *details):
        self._message(text, *details)
        time.sleep_ms(_MESSAGE_MS)

    def record(self, *values):
        """Écrit une ligne `;`-séparée. Rend False si une valeur est `nan` ou si l'écriture échoue."""
        if _has_nan(values):
            return False
        line = ';'.join(str(value) for value in values)
        print(line)
        if not self.ready:
            return False
        text = ('\n' if self._lead else '') + line
        if not self._fits(len(text.encode()) + 1):
            self._stop_full()
            return False
        self._size += len(text.encode()) + 1  # une écriture refusée compte aussi
        if not self._file.write_line(text):
            self.ready = False
            return False
        self._lead = False
        return True

    def _fits(self, nbytes):
        return self._size + nbytes <= _MAX_BYTES

    def _stop_full(self):
        self.ready = False
        self.full = True
        self._message('--', 'Copier le CSV', 'puis B efface', title='Fichier plein')

    def retry(self):
        """Autorise un nouvel essai d'écriture après un refus ; rend `ready`.

        Sans effet si `ready` est déjà vrai. Rend False et ne change rien si le démarrage n'a pas
        ouvert le fichier de cette activité (pas de disque, choix « A : sans fichier », effacement
        ou en-tête refusés) : on n'écrit jamais dans le fichier d'une autre activité. Après un
        `retry()` réussi, la prochaine écriture commence par un saut de ligne (la ligne refusée a pu
        être écrite en partie). `retry()` n'écrit rien lui-même.
        """
        if self.ready:
            return True
        if self.full or not self._opened:
            return False
        self.ready = True
        self._lead = True
        return True

    def _progress(self, done, total):
        if total:
            self._message('{} %'.format(min(100, done * 100 // total)), 'Enregistrement')
        else:
            self._message('...', 'Enregistrement')

    def _flush(self, block, count, done, total):
        """Écrit un bloc de lignes, après avoir montré l'avancement `done` ; rend les lignes écrites."""
        nbytes = len('\n'.join(block).encode()) + 1
        if not self._fits(nbytes):
            self._stop_full()
            return 0
        self._progress(done, total)
        self._size += nbytes  # une écriture refusée compte aussi
        if not self._file.write_line('\n'.join(block)):
            self.ready = False
            self._message('--', 'Écriture', 'impossible')
            return 0
        self._lead = False
        return count

    def record_all(self, rows, total=None):
        """Écrit des tuples d'un coup, en blocs d'au plus 240 octets : une écriture par bloc.

        `rows` peut être un générateur ; `total` (nombre de lignes) sert au pourcentage affiché,
        qui sinon vient de `len(rows)` (sans pourcentage si `rows` n'a pas de longueur). Rend le
        nombre de lignes écrites dans le fichier. Après un échec, l'écran dit « Écriture
        impossible », plus rien n'est écrit jusqu'au redémarrage, et les lignes restent affichées
        sur la console.
        """
        if total is None:
            try:
                total = len(rows)
            except TypeError:
                pass
        written = 0
        block = []
        size = 0  # octets du bloc tel qu'il sera écrit, sauts de ligne compris
        count = 0  # lignes du bloc
        cap = _BLOCK_BYTES
        start = 0  # lignes déjà traitées quand le bloc a commencé
        done = 0
        for row in rows:
            done += 1
            if _has_nan(row):
                continue
            line = ';'.join(str(value) for value in row)
            print(line)
            if not self.ready:
                continue
            need = len(line.encode()) + 1
            if count and size + need > cap:
                written += self._flush(block, count, start, total)
                block = []
                count = 0
                if not self.ready:
                    continue
            if not block:
                start = done - 1
                block = [''] if self._lead else []
                size = 1 if self._lead else 0
                cap = min(
                    _BLOCK_BYTES, _MAX_BYTES - self._size
                )  # un bloc ne dépasse pas la limite
            block.append(line)
            count += 1
            size += need
        if count and self.ready:
            written += self._flush(block, count, start, total)
            if self.ready:
                self._progress(total if total else done, total)
        return written
