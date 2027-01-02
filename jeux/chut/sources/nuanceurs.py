#!/usr/bin/env python3
"""Écrit chut/nuanceurs.js depuis les formules de moteur-web/ombres/Gravure.h et les programmes de dessin.glsl."""
import json, re
from pathlib import Path
base = Path(__file__).resolve().parent.parent
def nu(s):
    s = re.sub(r'/\*.*?\*/', '', s, flags=re.S)
    return '\n'.join(l.rstrip() for l in (re.sub(r'//.*', '', l) for l in s.splitlines()) if l.strip())
h = (base / 'moteur-web/ombres/Gravure.h').read_text()
formules = nu(h)
assert formules.startswith('#pragma once')
formules = formules.replace('#pragma once\n', '').replace('#ifndef GV_GLSL\n#include "Encre.h"\n#endif\n', '')
debut = formules.index('#if !defined(__METAL_VERSION__) && !defined(GV_GLSL)')
fin = formules.index('#if defined(__METAL_VERSION__) || defined(GV_GLSL)')
formules = formules[:debut] + formules[fin:]
formules = re.sub(r'#ifndef GV_GLSL\nstruct GVSommetPeau.*?#endif\n', '', formules, flags=re.S)
parts = {}; nom = None
for l in (base / 'moteur-web/ombres/dessin.glsl').read_text().splitlines():
    if l.startswith('//@'): nom = l[3:].strip(); parts[nom] = []
    elif nom: parts[nom].append(l)
parts = {k: nu('\n'.join(v)) for k, v in parts.items()}
tete = '\n'.join((parts.pop('tete'), formules, parts.pop('formules')))
(base / 'chut/nuanceurs.js').write_text('// Écrit par sources/nuanceurs.py. Ne pas modifier à la main.\nexport const tete = ' + json.dumps(tete, ensure_ascii=False) + ';\nexport const programmes = ' + json.dumps(parts, ensure_ascii=False, indent=1) + ';\n')
