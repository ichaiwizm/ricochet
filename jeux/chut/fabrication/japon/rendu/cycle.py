"""L'horloge de la ville. Données du lot ciel, une ligne par seconde, boucle interpolée."""
import json
import os
from pathlib import Path
import numpy as np

ICI=Path(__file__).resolve().parent
SOURCE=Path(os.environ.get('CIEL', '.'))
LOT=Path(os.environ['JAPON']) / 'reuni/ciel'
def fichier_atlas():
    for nom in (ICI/'atlas.png',LOT/'atlas.png',SOURCE.parents[2]/'actifs/comete/ciel/atlas.png'):
        if nom.is_file(): return nom
    return LOT/'atlas.png'

CHAMPS=('soleil','or','ombre','brume','papier')
UNIFORMES=('astre','bord','ombre','brume','papier')

def ligne(l):
    return [l[k]+[l.get(a,0.)] for k,a in zip(CHAMPS,('nuit','lampes','','',''))]

def table(dossier=LOT, duree=180):
    f=dossier/'lumieres.json'
    if not f.exists(): f=ICI/'lumieres.json'
    if not f.exists():
        # L'afficheur peut voir un objet avant la première livraison du ciel.
        import importlib.util
        spec=importlib.util.spec_from_file_location('ciel',SOURCE/'ciel.py')
        module=importlib.util.module_from_spec(spec)
        spec.loader.exec_module(module)
        donnees=[module.lumiere(i) for i in range(int(duree))]
    else: donnees=json.loads(f.read_text())
    valeurs=np.asarray([ligne(l) for l in donnees],dtype='f4')
    if valeurs.shape!=(duree,5,4) or not np.isfinite(valeurs).all():
        raise ValueError(f'{f} — il faut {int(duree)} lumières complètes et finies')
    return valeurs

def heure(lignes,t):
    t=float(t)%len(lignes)
    i=int(t)
    lum=lignes[i]+(lignes[(i+1)%len(lignes)]-lignes[i])*(t-i)
    lum[0,:3]/=np.linalg.norm(lum[0,:3])
    return {'heure.'+k:tuple(v) for k,v in zip(UNIFORMES,lum)}

def ciel():
    # Chaque installation garde la source effectivement compilée avant le basculement.
    if fichier_atlas().exists(): return (ICI / 'ciel.glsl').read_text()
    return '''vec3 cmCiel(vec3 d,float t,sampler2D carte){
        float soleil=pow(max(0.,dot(d,heure.astre.xyz)),12.);
        vec3 zenith=mix(vec3(.25,.55,.88),vec3(.075,.101,.321),heure.astre.w);
        vec3 horizon=mix(heure.brume.rgb,heure.bord.rgb,soleil);
        return mix(horizon,zenith,smoothstep(-.05,.74,d.z));
    }'''

def atlas(ctx):
    from PIL import Image
    if fichier_atlas().is_file():
        with Image.open(fichier_atlas()) as im:
            tex=ctx.texture(im.size,4,im.convert('RGBA').tobytes())
    else: tex=ctx.texture((1,1),4,bytes(4))
    tex.repeat_x,tex.repeat_y=True,False
    return tex
