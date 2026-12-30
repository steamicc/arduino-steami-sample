"""Relevés de plusieurs heures ou plusieurs jours : rythme, pause, reprise après une coupure.

Module commun : la version de référence est dans `modules/`, chaque exemple en
garde une copie, avec celle de `releve.py` qu'il utilise (voir `modules/README.md`).

    from suivi import LongRecorder

    suivi = LongRecorder('BRUIT', 'lieu;niveau_db', ecran, 60)
    while True:
        if suivi.update():
            suivi.record(lieu, niveau)
        if suivi.full:
            continue  # ne rien dessiner : l'écran garde « Fichier plein »

Le fichier commence par deux colonnes communes : `temps_s` (secondes depuis le départ, pauses
comprises, durée des coupures non comprise) et `reprise` (0, puis 1 de plus à chaque redémarrage).
"""

from time import sleep_ms, ticks_diff, ticks_ms

from releve import Recorder
from steami import Buttons, Steami

_SECTORS = 32752  # secteurs de 256 octets du fichier
_DISK_MS = 10000
_TRIES = 6  # essais d'ouverture, puis de recherche de la dernière ligne (10 s si disque muet)
_RESUME_MS = 30000
_MAX_WAITING = 10
_MESSAGE_MS = 2000
_SKIPS = (0, 1, 4)  # périodes sans essai après 1, 2, puis 3 refus et plus


def _sector(number):
    """Lit un secteur ; essaie pendant 10 s, puis lève OSError."""
    start = ticks_ms()
    flash = None
    while ticks_diff(ticks_ms(), start) < _DISK_MS:
        try:
            if flash is None:
                # `Steami` retient une puce absente : attendre qu'elle réponde (WHO_AM_I) avant.
                Steami.i2c().readfrom_mem(0x3B, 0x01, 1)
                flash = Steami.daplink_flash()
            if flash is not None:
                return flash.read_sector(number)
        except OSError:
            pass
        sleep_ms(500)
    raise OSError('Pas de disque')


def _is_same(first, header):
    """Le secteur 0 commence-t-il par cet en-tête ?"""
    start = header.encode()
    end = len(start)
    return first.startswith(start) and first[end : end + 1] in (b'\n', b'\r')


def _find_last(header):
    first = _sector(0)
    if not _is_same(first, header):
        return None
    # Dichotomie : le premier secteur vide (inutile si le fichier finit dans le secteur 0).
    low = 1
    high = 1 if b'\xff' in first else _SECTORS
    while low < high:
        middle = (low + high) // 2
        if _sector(middle)[0] == 0xFF:
            high = middle
        else:
            low = middle + 1
    # Du dernier secteur vers le premier, la dernière ligne finie qui a toutes ses colonnes.
    columns = header.count(';') + 1
    tail = b''  # fin d'une ligne commencée dans le secteur précédent
    while low:
        low -= 1
        lines = (_sector(low).split(b'\xff')[0] + tail).split(b'\n')
        lines.pop()  # sans saut de ligne : ligne coupée, ou rien
        for i in range(len(lines) - 1, 0, -1):
            values = lines[i].strip().split(b';')
            if len(values) == columns and lines[i].strip():
                return [value.decode() for value in values]
        tail = lines[0] + b'\n' if lines else b''
    return None


def last_line(header):
    """Les valeurs (textes) de la dernière ligne complète du fichier, ou None s'il n'y en a pas."""
    try:
        return _find_last(header)
    except OSError:
        return None


class LongRecorder:
    """Dit quand écrire une ligne, et l'écrit dans `<name>.CSV`.

    `ready` : le fichier est ouvert ; faux, rien ne s'enregistre et l'écran doit le dire.
    `full` : fichier plein (taille limitée par `releve.py`) ; le relevé est fini, `ready` et `running`
    sont faux, et `update()` redessine « Fichier plein » toutes les 2 s.
    `lost` : lignes perdues, que l'écran doit dire aussi.
    `running` : relevé en marche. `last` : valeurs de la dernière ligne du fichier au démarrage, sans
    les colonnes communes, ou None. `buttons` : le seul objet `Buttons` à utiliser.
    """

    def __init__(self, name, header, screen, period_s=60):
        self._screen = screen
        self._message('Relevé', '...', None, 'Démarrage')
        header = 'temps_s;reprise;' + header
        self._recorder = self._open(name, header)
        self.ready = self._recorder.ready
        # Créé après `Recorder`, qui a son propre `Buttons` : seul le dernier appelé reçoit les appuis.
        self.buttons = Buttons()
        self.buttons.begin()
        # La première lecture ne compte aucun appui : la faire ici, pour ne pas perdre les suivants.
        self.buttons.was_pressed('A')
        if self.ready:
            self._message('Relevé', '...', None, 'Lecture', 'du fichier')
        last = self._search(header) if self.ready else None
        self.last = last[2:] if last else None
        self.running = False
        self._started = False
        self._ms = (int(last[0]) + 1) * 1000 if last else 0
        self._restart = int(last[1]) + 1 if last else 0
        self._resume_ms = _RESUME_MS if last else 0
        self._period = period_s * 1000
        self._due = self._ms
        self._lines = []  # lignes en attente
        self.lost = 0
        self._refusals = 0
        self._skip = 0
        self._retry_ms = 0  # prochain essai pendant une pause
        self._ticks = ticks_ms()
        self._told = None  # heure du dernier message « Fichier plein »

    def _message(self, title, value, unit, *details):
        screen = self._screen
        screen.clear()
        screen.title(title)
        screen.value(value, unit)
        screen.subtitle(*details)
        screen.show()

    def _message_lost(self, title, *details):
        unit = 'lignes perdues' if self.lost > 1 else 'ligne perdue'
        if self.lost:
            self._message(title, self.lost, unit, *details)
        else:
            self._message(title, '--', None, *details)

    def _open(self, name, header):
        """`Recorder` abandonne à la première lecture en erreur : le recréer si le fichier est le bon."""
        same = False
        for _ in range(_TRIES):
            try:
                same = _is_same(_sector(0), header)  # attend le disque
            except OSError:
                if same:
                    continue
            # B demande l'effacement : s'il échoue, ne pas reprendre l'ancien fichier.
            erase = Buttons().is_pressed('B')
            recorder = Recorder(name, header, self._screen)
            if recorder.ready or recorder.full or erase or not same:
                return recorder
        self._message('Relevé', '--', None, 'Pas de disque')
        return recorder

    def _search(self, header):
        """La dernière ligne du fichier. Disque muet : sans elle, `temps_s` serait faux, ne rien écrire."""
        for _ in range(_TRIES):
            try:
                return _find_last(header)
            except OSError:
                pass
        self.ready = self._recorder.ready = False
        self._message('Relevé', '--', None, 'Pas de disque')
        sleep_ms(_MESSAGE_MS)
        return None

    @property
    def full(self):
        """Fichier plein : plus rien ne s'écrit jusqu'au redémarrage avec B."""
        return self._recorder.full

    @property
    def waiting(self):
        """Nombre de lignes en attente d'écriture."""
        return len(self._lines)

    @property
    def time_s(self):
        """Durée du relevé, en secondes."""
        return self._ms // 1000

    @property
    def resume_in(self):
        """Secondes avant la reprise automatique ; 0 sans décompte."""
        return (self._resume_ms + 999) // 1000

    def update(self, pressed=None):
        """À appeler à chaque tour : traite A et le temps. Rend True quand une ligne est à écrire.

        `pressed` : appui sur A (True ou False), pour un programme qui lit A lui-même. Lire A deux fois
        par tour laisserait passer ici des appuis destinés au programme.
        """
        now = ticks_ms()
        if self.full:
            # Redessiné sans fin : le programme a pu dessiner par-dessus.
            if self._told is None or ticks_diff(now, self._told) >= _MESSAGE_MS:
                self._told = now
                self._message_lost('Fichier plein', 'Copier le CSV', 'puis B efface')
            return False
        step = ticks_diff(now, self._ticks)
        self._ticks = now
        if self._started:
            self._ms += step
        if pressed is None:
            pressed = self.buttons.was_pressed('A')
        if self._resume_ms:
            self._resume_ms = 0 if pressed else max(0, self._resume_ms - step)
            self.running = not pressed and not self._resume_ms
        elif pressed:
            self.running = not self.running
            self._skip = 0  # essai immédiat : la carte est peut-être bientôt débranchée
            self._retry_ms = self._ms
        if not self.running:
            if self._lines and self._ms >= self._retry_ms:
                self._retry_ms = self._ms + self._period
                self._write()
            return False
        self._started = True
        late = self._ms - self._due
        if late < 0:
            return False
        self._due += (late // self._period + 1) * self._period  # échéances manquées sautées
        return True

    def restart_period(self):
        """Repart pour une période entière, sans écrire. Sans effet avant le premier départ."""
        if self._started:
            self._due = self._ms + self._period

    def record(self, *values):
        """Écrit `temps_s;reprise;valeurs` (`nan` : case vide). Rend True si tout est écrit.

        Une ligne refusée attend, avec les suivantes (10 au plus : la plus ancienne est alors perdue, et
        l'écran le dit pendant 2 s) ; nouvel essai après 1, 2, puis 5 périodes, et dès le passage en
        pause (`update()` s'en charge). Fichier plein : les lignes en attente sont perdues, le relevé
        s'arrête.
        """
        line = '{};{}'.format(self.time_s, self._restart)
        for value in values:
            value = str(value)
            line += ';' + ('' if value == 'nan' else value)
        if not self.ready:
            return self._recorder.record(line)  # console seulement
        lines = self._lines
        lines.append(line)
        if len(lines) > _MAX_WAITING:
            lines.pop(0)
            self.lost += 1
            # Deux lignes sur 128 px (V1a, V1b) : une seule y passerait sur le nombre.
            if self._screen.width < 200:
                self._message_lost('Relevé', 'Écriture', 'refusée')
            else:
                self._message_lost('Relevé', 'Écriture refusée')
            sleep_ms(_MESSAGE_MS)
        return self._write()

    def _write(self):
        """Écrit les lignes en attente, sauf pendant les périodes sans essai. Rend True si tout est écrit."""
        lines = self._lines
        if self._skip:
            self._skip -= 1
            return False
        self._recorder.retry()
        while lines:
            if not self._recorder.record(lines[0]):
                if self.full:
                    self.lost += len(lines)
                    lines.clear()
                    self.ready = self.running = False
                    self._message_lost('Fichier plein', 'Copier le CSV', 'puis B efface')
                    return False
                self._skip = _SKIPS[min(self._refusals, 2)]
                self._refusals += 1
                return False
            lines.pop(0)
        self._refusals = 0
        return True
