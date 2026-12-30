"""Le fichier utilisateur du DAPLink : lire, sauver, vider, remplir, rendre."""

from hashlib import sha256

from steami import Steami, UsbFile

LIMITE = 16000


def empreinte(donnees):
    return ''.join('{:02x}'.format(o) for o in sha256(donnees).digest())


def lire():
    """(nom, extension, contenu), jusqu'au premier octet effacé."""
    flash = Steami.daplink_flash()
    nom, ext = flash.get_filename()
    contenu = bytearray()
    for secteur in range(LIMITE // 256 + 2):
        bloc = bytes(flash.read_sector(secteur))
        fin = bloc.find(b'\xff')
        if fin >= 0:
            contenu += bloc[:fin]
            return nom, ext, bytes(contenu)
        contenu += bloc
    raise ValueError('fichier trop grand')


def sauver(chemin):
    """Copie le contenu dans `chemin` (dossier du PC monté par mpremote)."""
    nom, ext, contenu = lire()
    with open(chemin, 'wb') as f:
        f.write(contenu)
    print('SAUVE', nom + '.' + ext, len(contenu), empreinte(contenu))


def vider():
    print('VIDE', UsbFile().clear(), len(lire()[2]))


def rendre(chemin, nom, ext, somme):
    """Remet un contenu sauvé, puis le relit et compare."""
    with open(chemin, 'rb') as f:
        contenu = f.read()
    if empreinte(contenu) != somme:
        raise ValueError('sauvegarde modifiee')
    if not UsbFile().clear():
        raise OSError('effacement impossible')
    flash = Steami.daplink_flash()
    flash.set_filename(nom, ext)
    flash.write(contenu)
    n, e, relu = lire()
    print('RENDU', n + '.' + e, len(relu), empreinte(relu), (n, e, relu) == (nom, ext, contenu))


def remplir_arrosage(octets):
    """Commence ARROSE.CSV avec le vrai releve.py de MicroPython, jusqu'à `octets` environ."""
    from releve import Recorder
    from steami import Screen

    ecran = Screen()
    ecran.begin()
    entete = 'temps_s;humidite_sol_pct;pompe;doses'
    releve = Recorder('ARROSE', entete, ecran)
    n = (octets - len(entete)) // 15
    lignes = ((100000 + 60 * k, '42.0', 0, 0) for k in range(n))
    print('REMPLI', releve.record_all(lignes, n), n, releve.ready)
