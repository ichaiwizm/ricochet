"""Ricochet.exe doit contenir exactement une fois le fichier public des commandes posé à côté de lui."""
import hashlib
import sys
from pathlib import Path

exe = Path(sys.argv[1])
voisin = (exe.parent / 'ressources' / 'commandes-page.js').read_bytes()
empreinte, fois = hashlib.sha256(voisin).hexdigest(), exe.read_bytes().count(voisin + b'\0')
print(f'commandes-page.js : {len(voisin)} octets, {empreinte}, {fois} fois dans Ricochet.exe')
if empreinte != sys.argv[2] or fois != 1:
    sys.exit('Ricochet.exe ne contient pas les commandes publiques attendues.')
