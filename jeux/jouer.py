"""Jouer les activités de Ricochet installé, avec la souris et le clavier, et garder des images.

jouer.py RICOCHET.exe DOSSIER identifiant...
Python 3, bibliothèque standard, Windows seulement. Une ligne JSON par activité dans DOSSIER/bilan.jsonl.
"""
import ctypes
import json
import os
import re
import subprocess
import sys
import time
import zlib
import struct
from ctypes import wintypes as w
from pathlib import Path

from gestes import GESTES

LARGEUR, HAUTEUR = 1000, 640
DUREE = float(os.environ.get('DUREE', 0))
LANGUE = os.environ.get('LANGUE', 'fr')
u, g, k = ctypes.windll.user32, ctypes.windll.gdi32, ctypes.windll.kernel32
for f, r in ((g.CreateCompatibleDC, w.HDC), (g.CreateDIBSection, w.HBITMAP),
             (g.SelectObject, w.HGDIOBJ), (u.GetForegroundWindow, w.HWND)):
    f.restype = r
g.CreateDIBSection.argtypes = [w.HDC, ctypes.c_void_p, w.UINT, ctypes.POINTER(ctypes.c_void_p), w.HANDLE, w.DWORD]
g.SelectObject.argtypes = [w.HDC, w.HGDIOBJ]
u.PrintWindow.argtypes = [w.HWND, w.HDC, w.UINT]
g.DeleteObject.argtypes = [w.HGDIOBJ]
g.DeleteDC.argtypes = [w.HDC]
u.SetWindowPos.argtypes = [w.HWND, w.HWND, ctypes.c_int, ctypes.c_int, ctypes.c_int, ctypes.c_int, w.UINT]
u.PostMessageW.argtypes = [w.HWND, w.UINT, w.WPARAM, w.LPARAM]
RAPPEL = ctypes.WINFUNCTYPE(w.BOOL, w.HWND, w.LPARAM)
TOUCHES = dict(gauche=0x25, haut=0x26, droite=0x27, bas=0x28, entree=0x0D, echap=0x1B, espace=0x20,
               retour=0x08, tab=0x09, maj=0x10)
ETENDUES = {0x25, 0x26, 0x27, 0x28}


def fenetres(pid):
    """Fenêtres visibles du processus : (poignée, classe, titre)."""
    trouvees = []

    @RAPPEL
    def noter(h, _):
        p = w.DWORD()
        u.GetWindowThreadProcessId(w.HWND(h), ctypes.byref(p))
        if p.value == pid and u.IsWindowVisible(w.HWND(h)):
            c, t = ctypes.create_unicode_buffer(128), ctypes.create_unicode_buffer(256)
            u.GetClassNameW(w.HWND(h), c, 128)
            u.GetWindowTextW(w.HWND(h), t, 256)
            trouvees.append((h, c.value, t.value))
        return True
    u.EnumWindows(noter, 0)
    return trouvees


class Defaut(Exception):
    pass


MENU = {'fr': dict(reprendre='^Reprendre$', rejouer='^Rejouer$', quitter='^Quitter$'),
        'en': dict(reprendre='^Resume$', rejouer='^Play again$', quitter='^Quit$')}[LANGUE]


class Partie:
    def __init__(self, exe, dossier, identifiant):
        self.id, self.nom = identifiant, identifiant.replace('/', '-')
        self.dossier, self.images, self.h = dossier, 0, None
        self.depart = time.monotonic()
        self.app = subprocess.Popen([str(exe), '--voir', identifiant], cwd=dossier)

    def duree(self):
        return round(time.monotonic() - self.depart, 1)

    def attendre_fenetre(self, classes, delai):
        fin = time.monotonic() + delai
        while time.monotonic() < fin:
            if self.app.poll() is not None:
                raise Defaut(f'Ricochet s’est fermé, code {self.app.returncode}')
            vues = fenetres(self.app.pid)
            for h, classe, titre in vues:
                if classe == '#32770':
                    raise Defaut('Message affiché : ' + titre)
            for h, classe, titre in vues:
                if classe in classes:
                    return h, classe, titre
            time.sleep(.2)
        raise Defaut('Fenêtre absente : ' + ', '.join(classes) + f' / {[v[1:] for v in vues]}')

    def placer(self, h):
        self.h = h
        r, c = w.RECT(), w.RECT()
        for _ in range(10):
            u.SetForegroundWindow(w.HWND(h))
            time.sleep(.1)
            if u.GetForegroundWindow() == h:
                break
            u.keybd_event(0x12, 0, 0, 0)  # Windows n'accepte le premier plan qu'après une touche
            u.keybd_event(0x12, 0, 2, 0)
        for _ in range(2):
            u.GetWindowRect(w.HWND(h), ctypes.byref(r))
            u.GetClientRect(w.HWND(h), ctypes.byref(c))
            u.SetWindowPos(h, None, 0, 0, LARGEUR + r.right - r.left - c.right, HAUTEUR + r.bottom - r.top - c.bottom, 4)
            time.sleep(.3)

    def coin(self):
        p = w.POINT(0, 0)
        u.ClientToScreen(w.HWND(self.h), ctypes.byref(p))
        return p.x, p.y

    def image(self):
        """Octets BGRA du contenu de la seule fenêtre de Ricochet, dessinée par Windows. Jamais l'écran."""
        if not any(h == self.h and c.startswith('Ricochet.') for h, c, _ in fenetres(self.app.pid)):
            self.vivant()
            raise Defaut('La fenêtre du jeu a disparu')
        dc = g.CreateCompatibleDC(None)
        entete = struct.pack('<IiiHHIIiiII', 40, LARGEUR, -HAUTEUR, 1, 32, 0, 0, 0, 0, 0, 0)
        bits = ctypes.c_void_p()
        carte = g.CreateDIBSection(dc, entete, 0, ctypes.byref(bits), None, 0)
        avant = g.SelectObject(dc, carte)
        rendu = u.PrintWindow(self.h, dc, 3)  # le contenu seul, dessin accéléré compris
        g.GdiFlush()
        pixels = ctypes.string_at(bits, LARGEUR * HAUTEUR * 4)
        g.SelectObject(dc, avant)
        g.DeleteObject(carte)
        g.DeleteDC(dc)
        if not rendu:
            raise Defaut('Windows n’a pas rendu le contenu de la fenêtre')
        return pixels

    def photo(self, nom):
        pixels = self.image()
        vues = self.couleurs(pixels)
        patience = GESTES[self.id].get('patience')
        if patience and nom != 'defaut':
            # Dessin très lent : reprendre la photo chaque seconde jusqu'à une vraie image, et compter le vide.
            debut = time.monotonic()
            while vues < patience and time.monotonic() - debut < 240:
                self.attendre(1)
                pixels = self.image()
                vues = self.couleurs(pixels)
            self.vides[nom] = round(time.monotonic() - debut, 1) if vues >= patience else None
            if vues < patience:
                raise Defaut(f'Image « {nom} » toujours vide après quatre minutes, {vues} couleurs')
        rgb = bytearray(LARGEUR * HAUTEUR * 3)
        rgb[0::3], rgb[1::3], rgb[2::3] = pixels[2::4], pixels[1::4], pixels[0::4]
        ligne = LARGEUR * 3
        brut = b''.join(b'\0' + rgb[i:i + ligne] for i in range(0, len(rgb), ligne))

        def bloc(t, d):
            return struct.pack('>I', len(d)) + t + d + struct.pack('>I', zlib.crc32(t + d))
        self.images += 1
        fichier = self.dossier / f'{self.nom}-{self.images}-{nom}.png'
        fichier.write_bytes(b'\x89PNG\r\n\x1a\n' + bloc(b'IHDR', struct.pack('>IIBBBBB', LARGEUR, HAUTEUR, 8, 2, 0, 0, 0)) +
                            bloc(b'IDAT', zlib.compress(brut, 6)) + bloc(b'IEND', b''))
        if vues < GESTES[self.id].get('mini', 20) and nom != 'defaut':
            raise Defaut(f'Image « {nom} » noire ou vide, {vues} couleurs')
        return pixels

    @staticmethod
    def points(pixels):
        """Un point sur huit dans les deux sens, en RVB."""
        pas = LARGEUR * 4
        return [pixels[y * pas + x * 4:y * pas + x * 4 + 3] for y in range(4, HAUTEUR, 8) for x in range(4, LARGEUR, 8)]

    @classmethod
    def couleurs(cls, pixels):
        return len({bytes(v >> 3 for v in p) for p in cls.points(pixels)})

    @classmethod
    def ecart(cls, a, b):
        pa, pb = cls.points(a), cls.points(b)
        return sum(abs(x - y) for p, q in zip(pa, pb) for x, y in zip(p, q)) / (3 * len(pa))

    def attendre_image(self, delai, couleurs=250):
        """Une vue dessinée : beaucoup de couleurs, deux fois de suite."""
        fin, bonnes = time.monotonic() + delai, 0
        while time.monotonic() < fin:
            self.vivant()
            self.derniere = self.couleurs(self.image())
            bonnes = bonnes + 1 if self.derniere >= couleurs else 0
            if bonnes >= 2:
                return
            time.sleep(.7)
        raise Defaut(f'Vue vide ou inachevée, {self.derniere} couleurs')

    def vivant(self):
        if self.app.poll() is not None:
            raise Defaut(f'Ricochet s’est fermé, code {self.app.returncode}')
        for _, classe, titre in fenetres(self.app.pid):
            if classe == '#32770':
                raise Defaut('Message affiché : ' + titre)

    # Gestes du joueur. Les positions vont de 0 à 1 dans la fenêtre.
    def phrase(self, x, y, delai=150):
        """Cliquer, puis attendre que la phrase du bas change : sans carte graphique, l'effet tarde."""
        def lire():
            pixels, pas = self.image(), LARGEUR * 4
            return [min(pixels[l * pas + c * 4:l * pas + c * 4 + 3]) > 150
                    for l in range(HAUTEUR * 90 // 100, HAUTEUR * 97 // 100, 2) for c in range(LARGEUR * 33 // 100, LARGEUR * 67 // 100, 2)]
        avant, fin, n = lire(), time.monotonic() + delai, 0
        self.clic(x, y)
        while time.monotonic() < fin:
            self.attendre(1)
            vue = lire()
            n = n + 1 if sum(a != b for a, b in zip(avant, vue)) > 60 else 0
            if n >= 2:
                return
        raise Defaut('La phrase n’a pas changé après le clic')

    def viser(self, x, y):
        cx, cy = self.coin()
        u.SetCursorPos(int(cx + x * LARGEUR), int(cy + y * HAUTEUR))
        u.mouse_event(1, 0, 0, 0, 0)
        time.sleep(.15)

    def clic(self, x, y, duree=.12, droit=False):
        self.viser(x, y)
        u.mouse_event(8 if droit else 2, 0, 0, 0, 0)
        time.sleep(duree)
        u.mouse_event(16 if droit else 4, 0, 0, 0, 0)

    def glisser(self, x, y, x2, y2, duree=1.2):
        self.viser(x, y)
        u.mouse_event(2, 0, 0, 0, 0)
        for i in range(1, 25):
            time.sleep(duree / 24)
            self.viser_vite(x + (x2 - x) * i / 24, y + (y2 - y) * i / 24)
        time.sleep(.2)
        u.mouse_event(4, 0, 0, 0, 0)

    def viser_vite(self, x, y):
        cx, cy = self.coin()
        u.SetCursorPos(int(cx + x * LARGEUR), int(cy + y * HAUTEUR))
        u.mouse_event(1, 0, 0, 0, 0)

    def touche(self, nom, duree=.12):
        noms = nom.split('+')
        codes = [TOUCHES.get(n) or ord(n.upper()) for n in noms]
        for c in codes:
            u.keybd_event(c, u.MapVirtualKeyW(c, 0), 1 if c in ETENDUES else 0, 0)
        time.sleep(duree)
        for c in reversed(codes):
            u.keybd_event(c, u.MapVirtualKeyW(c, 0), 3 if c in ETENDUES else 2, 0)
        time.sleep(.1)

    def attendre(self, secondes):
        fin = time.monotonic() + secondes
        while time.monotonic() < fin:
            self.vivant()
            time.sleep(min(.5, max(0, fin - time.monotonic())))

    def vivre(self):
        """Continuer à jouer jusqu'à la durée voulue, en vérifiant que le jeu vit."""
        tour = 0
        while self.duree() - self.pret < DUREE:
            self.rejouer()
            self.touche(('haut', 'droite', 'bas', 'gauche')[tour % 4], 2)
            self.attendre(4)
            tour += 1
        self.photo('apres')

    def element(self, motif, delai=60, genre='Button'):
        """Place à l'écran d'un bouton ou d'un texte de la page, lu comme le fait un lecteur d'écran."""
        r = subprocess.run(['powershell', '-NoProfile', '-NonInteractive', '-ExecutionPolicy', 'Bypass', '-File',
                            str(Path(__file__).with_name('element.ps1')), '-Fenetre', str(self.h), '-Motif', motif,
                            '-Delai', str(delai), '-Voulu', genre], capture_output=True, text=True, encoding='utf-8',
                           errors='replace', timeout=delai + 60)
        trouve = re.search(r'^TROUVE (-?\d+) (-?\d+)', r.stdout, re.M)
        if not trouve:
            self.vivant()
            raise Defaut(f'Bouton absent : {motif} / vu : ' + ' | '.join(re.findall(r'^VU (.*)$', r.stdout, re.M))[:600] + r.stderr[-200:])
        cx, cy = self.coin()
        return (int(trouve[1]) - cx) / LARGEUR, (int(trouve[2]) - cy) / HAUTEUR

    def bouton(self, motif, delai=60):
        self.clic(*self.element(motif, delai))

    def texte(self, motif, delai=60):
        self.element(motif, delai, 'Text')

    def present(self, motif, delai=0):
        try:
            return self.element(motif, delai)
        except Defaut:
            self.vivant()

    def rejouer(self):
        """Une partie finie ouvre d'elle-même son menu de fin : le garder en image, puis rejouer."""
        place = self.page and self.present(MENU['rejouer'])
        if not place:
            return False
        self.photo('fin')
        self.fins += 1
        self.clic(*place)
        self.attendre(2)
        self.touche('espace')
        return True

    def panneau(self):
        """Part presque blanche du centre de la fenêtre : plus de 0,9 quand la pause d'une visite est ouverte."""
        pixels, pas = self.image(), LARGEUR * 4
        vus = [pixels[y * pas + x * 4:y * pas + x * 4 + 3] for y in range(HAUTEUR // 5, HAUTEUR * 3 // 4, 8)
               for x in range(LARGEUR * 27 // 100, LARGEUR * 73 // 100, 8)]
        return sum(min(v) > 235 for v in vus) / len(vus)


def jouer(exe, dossier, identifiant):
    page = GESTES[identifiant].get('page', False)
    p = Partie(exe, dossier, identifiant)
    p.page, p.fins, p.vides = page, 0, {}
    bilan = dict(activite=identifiant, ok=False, etape='ouverture')
    try:
        if 'avertissement' in GESTES[identifiant]:
            # La galerie demande d'abord une confirmation : la lire, puis cliquer sur son bouton Jouer.
            h, _, _ = p.attendre_fenetre(['Ricochet.Galerie'], 240)
            p.placer(h)
            p.attendre_image(60)
            p.attendre(2)
            p.photo('avertissement')
            p.clic(*GESTES[identifiant]['avertissement'])
        h, _, bilan['titre'] = p.attendre_fenetre(['Ricochet.PageLocale' if page else 'Ricochet.Visite'], 240)
        p.placer(h)
        if page:
            p.element(GESTES[identifiant]['pret'], 240, 'Tout')
        p.attendre_image(240, GESTES[identifiant].get('couleurs', 40 if page else 250))
        bilan['ouverture_s'] = p.pret = p.duree()
        p.attendre(2)
        avant = p.photo('ouverture')
        if 'patience' in GESTES[identifiant]:
            # Trente secondes sans toucher à rien : à quels moments la fenêtre est-elle vide ?
            debut, suite = time.monotonic(), []
            while time.monotonic() - debut < 30:
                p.vivant()
                vide = p.couleurs(p.image()) < GESTES[identifiant]['patience']
                if not suite or suite[-1][1] != vide:
                    suite.append((round(time.monotonic() - debut, 1), vide))
                time.sleep(.2)
            bilan['suite'] = [f"{t} {'vide' if v else 'image'}" for t, v in suite]
            avant = p.photo('calme')
        bilan['etape'] = 'premiere action'
        ecarts = []
        for geste in GESTES[identifiant]['gestes']:
            nom, *reste = geste
            if nom == 'photo':
                p.vivant()
                apres = p.photo(reste[0])
                ecarts.append(round(p.ecart(avant, apres), 2))
                avant = apres
            else:
                getattr(p, nom)(*reste)
        bilan['ecarts'] = ecarts
        fin = time.monotonic() + 120  # sans carte graphique, une seule image peut prendre longtemps
        while ecarts and max(ecarts) < 1 and time.monotonic() < fin:
            p.attendre(2)
            ecarts.append(round(p.ecart(avant, p.image()), 2))
        if not ecarts or max(ecarts) < 1:
            raise Defaut(f'L’image n’a pas changé après la première action, écarts {ecarts}')
        bilan['jeu_s'] = p.duree()
        bilan['parties_finies'] = p.fins
        bilan['etape'] = 'pause'
        if page:
            # Dans la langue choisie, et pas seulement lisible : un menu français dans une partie anglaise est un défaut.
            for _ in range(6):
                if p.rejouer():
                    continue
                if p.present(MENU['quitter']):
                    if p.rejouer():  # la partie a fini entre les deux lectures
                        continue
                    raise Defaut('Le menu s’est ouvert sans Échap')
                p.touche('echap')
                if p.present(MENU['reprendre'], 60) or not p.present(MENU['rejouer']):
                    break
            p.element(MENU['reprendre'], 5)
            quitter = p.element(MENU['quitter'], 20)
        else:
            if p.panneau() > .5:
                raise Defaut('Un panneau couvre déjà la vue avant Échap')
            p.touche('echap')
            fin = time.monotonic() + 240
            while p.panneau() < .8:
                p.vivant()
                if time.monotonic() > fin:
                    raise Defaut('Le menu de pause n’apparaît pas')
                time.sleep(.5)
        p.attendre(1)
        p.photo('pause')
        bilan['etape'] = 'retour à la galerie'
        if page:
            p.clic(*quitter)
        else:
            p.touche('droite')
            p.touche('entree')
        fin = time.monotonic() + 60
        while any(c in ('Ricochet.Visite', 'Ricochet.PageLocale') for _, c, _ in fenetres(p.app.pid)):
            if time.monotonic() > fin:
                raise Defaut('Le jeu reste ouvert après Quitter')
            time.sleep(.3)
        h, _, _ = p.attendre_fenetre(['Ricochet.Galerie'], 60)
        p.placer(h)
        p.attendre_image(60)
        p.photo('galerie')
        bilan['etape'] = 'fermeture'
        u.PostMessageW(h, 0x10, 0, 0)
        code = p.app.wait(40)
        if code:
            raise Defaut(f'Code de sortie {code}')
        bilan.update(ok=True, etape='finie')
    except Exception as e:
        bilan['defaut'] = f'{type(e).__name__} : {e}' if not isinstance(e, Defaut) else str(e)
        try:
            if p.app.poll() is None:
                vues = fenetres(p.app.pid)
                if not any(h == p.h for h, _, _ in vues):
                    # Le jeu s'est fermé seul : la galerie dit pourquoi, dans sa propre fenêtre.
                    p.h = next(h for h, c, _ in vues if c == 'Ricochet.Galerie')
                    p.placer(p.h)
                    p.attendre(2)
                p.photo('defaut')
        except Exception as autre:
            bilan['image'] = str(autre)
    finally:
        if p.app.poll() is None:
            p.app.kill()
            p.app.wait(20)
    bilan['duree_s'] = p.duree()
    if p.vides:
        bilan['vide_s'] = p.vides
    # Des mots fixes et des nombres, écrits par Ricochet. Une panne reprise en jeu ne doit pas passer inaperçue.
    journal = Path(os.environ['LOCALAPPDATA']) / 'RicochetPublic' / 'diagnostics' / 'pannes-pages.txt'
    if journal.is_file():
        bilan['pannes'] = [l if re.fullmatch(r'(perte|erreur|exception|processus genre=\d+ raison=\d+ code=-?\d+)', l) else 'ligne inconnue'
                           for l in journal.read_text('ascii', 'replace').splitlines() if l.strip()][:20]
        journal.unlink()
        if bilan['pannes']:
            # Une reprise réussie ne vaut pas un jeu sain : l'activité échoue, même jouée jusqu'au bout.
            bilan['ok'] = False
            bilan.setdefault('defaut', 'Panne notée par Ricochet pendant la partie')
    return bilan


if __name__ == '__main__':
    u.SetProcessDPIAware()
    if os.environ.get('CALME') == '1':
        # Le réglage Windows « Effets d'animation » coupé, comme un joueur peut le choisir.
        if not u.SystemParametersInfoW(0x1043, 0, None, 3):
            sys.exit('Réglage des animations refusé')
        etat = w.BOOL(1)
        u.SystemParametersInfoW(0x1042, 0, ctypes.byref(etat), 0)
        print('Animations de Windows :', 'gardées' if etat.value else 'coupées', flush=True)
    exe, dossier = Path(sys.argv[1]).resolve(), Path(sys.argv[2]).resolve()
    dossier.mkdir(parents=True, exist_ok=True)
    preferences = Path(os.environ['LOCALAPPDATA']) / 'RicochetPublic' / 'preferences.json'
    if not preferences.exists():
        preferences.parent.mkdir(parents=True, exist_ok=True)
        preferences.write_text(json.dumps({'langue': LANGUE}), 'utf-8')
    fautes = 0
    for identifiant in sys.argv[3:]:
        b = jouer(exe, dossier, identifiant)
        fautes += not b['ok']
        ligne = json.dumps(b, ensure_ascii=False)
        print(ligne.encode('ascii', 'backslashreplace').decode(), flush=True)
        with open(dossier / 'bilan.jsonl', 'a', encoding='utf-8') as f:
            f.write(ligne + '\n')
    sys.exit(1 if fautes else 0)
