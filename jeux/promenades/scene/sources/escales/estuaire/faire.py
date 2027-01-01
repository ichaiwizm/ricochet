"""Une île en coupe, à l'ombre de la grande lunette."""
import json
from pathlib import Path
import sys
from math import sin, cos, pi, tau
import numpy as np
sys.path.insert(0,str(Path(__file__).resolve().parents[1]))
from volume import Matiere, Lot, X, Y, Z, unite, bezier
from decoupe import plaque
from rivage import (SOL, CHAUX, PIERRE, GRES, OCRE, TUILE, TURQUOISE, BLEU, FONCE,
                    ACAJOU, CEDRE, OR, METAL, TOILE, HUBLOT, CORAIL, digue)
from observatoire import coupole, cafe, sphere
from canot import DEMI, dedans, felouque
from estran import banc


def palmiers(lot, rng):
    poses=[[-7.00,2.78,SOL,138,.80],[-6.63,6.34,SOL,22,1.12],
           [-1.937,6.734,SOL,146,1.23],[6.92,1.12,SOL,-31,.788],[1.99,6.98,SOL,78,.75]]
    for k in range(3):
        f=lot.creer(f'palme-{k}','Palmier à palmes fendues',poses[k::3])
        f.obstacle([0,0,.956],[.614,.614,1.92])
        t=bezier([[0,0,0],[.34,.372,1.585],[-.25,.354,1.89],[.56,.31,3.75+.54*(k-1)]],21)
        for i,(p,q) in enumerate(zip(t[:-1],t[1:])):
            r=.167-.0039*i
            f.cyl(p-.014*Z,q,r,ACAJOU if i%4==0 else CEDRE.varier(.86+.137*(i%3)),9,r2=r+.013,biseau=.021)
        sommet=t[-1]
        for j in range(15):
            phase=2.39996*j
            v=cos(phase)*X+sin(phase)*Y
            cote=np.cross(Z,v)
            d=rng.uniform(1.13,1.963)
            hauteur=.843+.29*sin(phase*3)
            tombant=.328-.407*(j%4)
            courbe=bezier([sommet,sommet+v*d*.18+Z*hauteur,sommet+v*d*.91+Z*hauteur,sommet+v*d+Z*tombant],16)
            m=Matiere(('27695F','8BA349','669440','95B747','3E8057')[j%5],5,75,0,22)
            f.fil(courbe,np.linspace(.031,.01,len(courbe)),m,5)
            for i,(p,q) in enumerate(zip(courbe[1:-1],courbe[2:])):
                b=.04+.238*sin((i+1)*pi/17)
                for side in (-1,1):
                    terme=b*(side*cote+.86*v-.683*Z)
                    feuille=np.array([p,p+terme,(p+q)*.5+1.163*terme,q+terme*.88,q])
                    f.ajouter(feuille,[[0,1,2],[0,2,4],[4,2,3]],m.varier(.97+.048*sin(i)))
                    f.ajouter(feuille-.007*Z,[[0,2,1],[0,4,2],[4,3,2]],m.varier(.8))
        for i in range(4):
            f.boule(sommet+.142*X*cos(i*1.77)+.115*Y*sin(i*1.77)-.063*Z,[.131,.134,.182],OCRE)
        for i in range(9):
            v=cos(i*.715)*X+sin(i*.715)*Y
            f.boule(v*.246+Z*.046,[.13,.164,.118],PIERRE,8,6)


def plage(lot,rng):
    for k in range(3):
        poses=[[-7.025,-3.11,SOL,61,1.1],[2.102,3.361,SOL,0,.89],[5.953,.787,SOL,-12,.82],
               [1.01,6.786,SOL,0,1.3],[-1.,6.786,SOL,18,1.11],[-2.59,1.205,SOL,41,.79],
               [-2.64,-2.015,SOL,85,.86],[-4.07,6.826,SOL,41,.78],[-6.562,4.452,SOL,68,1.05]]
        f=lot.creer(f'jardiniere-{k}','Poterie fleurie en terre cuite',poses[k::3])
        f.profil([0,0,0],[(0,0),(.17,0),(.258,.372),(.284,.376),(.28,.436),(.217,.444),(.201,.38),(0,.38)],
                 [TUILE,TURQUOISE,BLEU][k],n=16)
        f.obstacle([0,0,.298],[.47,.47,.599])
        f.anneau([0,0,.294],.242,.026,TOILE,Z,18,6)
        for j in range(11):
            a=2.39*j
            p=X*cos(a)*.194+Y*sin(a)*.194+Z*rng.uniform(.49,.794)
            f.fil([[0,0,.36],p],.018,Matiere('567430',5),6)
            f.boule(p,[.091,.108,.094],Matiere(['DE5660','85B145','F5C152'][j%3],5),7,5)
    b=lot.creer('banc','Banc tourné vers la mer',[[-4.68,5.716,SOL,6,1],[-.06,5.541,SOL,0,.93]])
    b.obstacle([0,0,.48],[1.921,.662,.96])
    for x in (-.731,.731):
        for y in (-.194,.194):
            b.bloc([x,y,.218],[.088,.1,.436],BLEU,.017)
        b.poutre([x,.189,.223],[x,.301,1.012],.084,.099,BLEU,.012)
    for i in range(4):
        b.bloc([0,-.211+i*.142,.49],[1.964,.135,.091],CEDRE.varier(1-.06*i),.014)
    for z in (.726,.925):
        b.bloc([0,.222,z],[1.964,.089,.171],TURQUOISE,.021)
    for i in range(2):
        poses=[[-1.8,1.1,6.266,0,1],[1.96,2.9,7.44,0,.83],[2.17,-2.57,5.02,0,.64]]
        f=lot.creer(f'sterne-{i}','Sterne en vol',poses[i::2],mouvements=[
            dict(type='balance',centre=[0,0,0],axe=[0,1,0],degres=14,periode=4.2,phase=i*.41),
            dict(type='tourne',centre=[-1.42,.09,.04],axe=[0,0,1],tours_minute=3.82-i*.6)])
        f.boule([0,0,0],[.063,.193,.055],CHAUX,12,8)
        f.boule([0,.146,.039],.068,CHAUX)
        f.cyl([0,.17,.036],[0,.32,.034],.034,OCRE,6,r2=.002)
        for s in (-1,1):
            plaque(f,[(.033*s,.024),(.27*s,.21),(.68*s,.13),(.278*s,.137),(.074*s,-.039)],np.zeros(3),.119,CHAUX)
            f.fil([[s*.546,0,.16],[s*.696,0,.127]],.018,BLEU)


if __name__=='__main__':
    source=json.loads(Path(__file__).with_name('source.json').read_text())
    lot=Lot()
    rng=np.random.default_rng(31241)
    digue(lot,source['dalles'],rng,source['bassin'])
    coupole(lot)
    cafe(lot)
    sphere(lot)
    coque=felouque(lot)
    sable=banc(lot)
    palmiers(lot,rng)
    plage(lot,rng)
    destination=Path(sys.argv[1])
    lot.enregistrer(destination)
    # Les appuis reprennent les gabarits de construction, le niveau de la mer et
    # la pose de la forme sont lus directement dans le monde assemblé.
    quais=[d[:4] for d in source['dalles']]
    quais.append([3.56,4.34,-5.80,-5.54])  # les montants de l’échelle de bain
    cale=[dict(x=float(x),paroi=[[float(y),float(z)] for y,z in dedans(x)])
          for x in np.linspace(-DEMI,DEMI,49)]
    navigation=dict(forme='felouque', limites=source['bassin'], quais=quais,
                    fond=sable, cale=cale, **coque)
    (destination/'flottaison.json').write_text(json.dumps(navigation, allow_nan=False, separators=(',',':'))+'\n')
