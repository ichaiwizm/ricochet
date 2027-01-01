"""Coupe de l'estuaire, escaliers, arche et récif habité."""
from math import sin, cos, pi, tau
import numpy as np
from volume import Matiere, X, Y, Z, grille, arc, unite, rotation, bezier
from decoupe import segment, plaque

CHAUX = Matiere("FFF1CD",3,104)
PIERRE = Matiere("E5B68C",0,91)
GRES = Matiere("C68775",0,74)
OCRE = Matiere("CF6B35",2,77)
TUILE = Matiere("DA5143",2,87)
TURQUOISE = Matiere("33978C",6,91)
BLEU = Matiere("285776",1,100)
FONCE = Matiere("432E4C",1,82)
ACAJOU = Matiere("7B4843",1,99)
CEDRE = Matiere("C98251",1,72)
OR = Matiere("F3B345",6,72)
METAL = Matiere("64485A",6,75)
TOILE = Matiere("FFE4AD",4,65)
CORAIL = Matiere("E95239",4,96)
EAU = Matiere("34BBC1",8,58)
HUBLOT = Matiere("FFD67D",10,70)
SOL=1.42


def calcaire(f, x0, x1, y0, y1, rng):
    n = 8
    outline = [(x0+(x1-x0)*t,y0) for t in np.arange(n)/n]
    outline += [(x1,y0+(y1-y0)*t) for t in np.arange(n)/n]
    outline += [(x1-(x1-x0)*t,y1) for t in np.arange(n)/n]
    outline += [(x0,y1-(y1-y0)*t) for t in np.arange(n)/n]
    xy = np.array(outline)
    d = unite(xy-xy.mean(0))
    couches = [(-2.39, .00, GRES),(-1.85,.092,Matiere('90708A')),(-1.7,-.02,GRES),
               (-.89,.058,PIERRE),(-.57,.013,GRES),(-.38,-.064,Matiere('A97179')),
               (.24,.04,PIERRE),(.57,.011,Matiere('D79D82')),(.70,-.064,GRES),
               (1.24,.032,PIERRE),(1.32,.081,CHAUX)]
    ancien = None
    for i, (z, saillie, m) in enumerate(couches):
        k = 0 if i in (0,len(couches)-1) else 1
        hauteur = z+k*(rng.uniform(-.041,.041,len(xy))+.035*np.sin(xy[:,0]*1.3+xy[:,1]))
        paroi = xy+d*(saillie+rng.uniform(-.07,.08,(len(xy),1))*k)
        # Le talus rejoint la face avant du massif, même au creux des strates.
        paroi[:n,1] = np.minimum(paroi[:n,1],y0-.012)
        contour = np.column_stack((paroi,hauteur))
        if ancien is not None:
            f.ajouter([ancien,contour],grille(len(xy),2,True),m)
        ancien = contour
    # Le dernier lit remonte sous le dallage, sans laisser voir la mer entre deux pierres.
    milieu = np.array([(x0+x1)/2,(y0+y1)/2,1.30])
    i = np.arange(len(ancien))
    f.ajouter(np.vstack([ancien,milieu]),np.column_stack([i,np.roll(i,-1),i*0+len(i)]),CHAUX)
    f.bloc([(x0+x1)/2,(y0+y1)/2,1.337],[x1-x0+.03,y1-y0+.03,.166],Matiere("F2CD9F",7,54),.048)


def arche(lot):
    f = lot.creer('arche','Pont aux deux garde-fous en fer forgé',[[0,1.48,0,0,1]])
    x=np.linspace(-1.73,1.73,19)
    z=.20+.785*np.sqrt(np.maximum(0,1-(x/1.76)**2))
    plaque(f,[*zip(x,z),(1.73,1.33),(-1.73,1.33)],np.zeros(3),1.83,PIERRE)
    for i in range(len(x)-1):
        a,b=x[i],x[i+1]
        f.bloc([(a+b)/2,0,1.371],[b-a-.007,1.84,.098],CHAUX.varier(.94+.05*sin(i*8)),.009)
        for side in (-1,1):
            p = np.array([a,.93*side,z[i]])
            q = np.array([b,.93*side,z[i+1]])
            f.poutre(p+.095*Z,q+.095*Z,.107,.18,CHAUX if i%2 else GRES,.015)
    for s in (-1,1):
        y = .843*s
        f.obstacle([0,y,1.83],[3.55,.105,.83])
        f.cyl([-1.77,y,2.284],[1.77,y,2.284],.043,ACAJOU,10)
        for j in range(13):
            p = np.array([(j-6)*.286,y,1.42])
            f.cyl(p,p+.86*Z,.024,METAL,8)
            if j%3==0:
                f.cyl(p,p+.25*Z,.055,BLEU,8)
                f.boule(p+.876*Z,.068,OR,12,8)
            if j!=12:
                f.anneau(p+.143*X+.61*Z,.136,.013,METAL,-Y,16,5)


def nappe(f, limites):
    # Le bord supérieur des quatre coupes partage les points de la nappe. Même
    # quand elle monte sous la coque on ne voit pas de vide à travers la tranche.
    x0,x1,y0,y1=limites
    x=np.linspace(x0,x1,1+round((x1-x0)/.075))
    y=np.linspace(y0,y1,1+round((y1-y0)/.075))
    u,v=np.meshgrid(x,y)
    p=np.stack((u,v,0*u),axis=-1)
    f.ajouter(p,grille(len(x),len(y)),EAU,np.broadcast_to(Z,p.shape))
    # Pour l'eau, le canal de mouillage porte la proximité du bord de la coupe.
    distance=np.minimum.reduce([u-x0,x1-u,v-y0,y1-v])
    f.c[-1][:,3]=np.rint(255*np.clip(1.-distance.ravel()/1.48,0,1)).astype('u1')
    for bord in (p[0],p[:,-1],p[-1,::-1],p[::-1,0]):
        n=unite(np.cross(bord[-1]-bord[0],Z))
        f.ajouter([bord-2.35*Z,bord],grille(len(bord),2),EAU,np.broadcast_to(n,(2,len(bord),3)))
    f.ajouter([p[0,0]-2.35*Z,p[0,-1]-2.35*Z,p[-1,-1]-2.35*Z,p[-1,0]-2.35*Z],
              [[0,2,1],[0,3,2]],EAU)


def digue(lot, dalles, rng, limites):
    f = lot.creer('calanque','Strates calcaires et socle de l’estuaire')
    f.bloc([0,0,-2.61],[15.09,15.09,.38],ACAJOU,.055)
    f.bloc([0,0,-2.50],[15.14,15.14,.073],OR,.02)
    f.bloc([0,0,-2.395],[15.,15.,.11],Matiere('94C1AA',7,24),.025)
    for x0,x1,y0,y1,_ in dalles[:3]:
        calcaire(f,x0,x1,y0,y1,rng)
    for x0,x1,y0,y1,z in dalles[5:]:
        f.bloc([(x0+x1)/2,(y0+y1)/2,(z-.46)/2],[x1-x0,y1-y0,z+.46],CHAUX.varier(rng.uniform(.91,1)),.029)
    arche(lot)
    jetee(lot)
    eau = lot.creer('bassin','Eau en coupe et rides du bassin')
    nappe(eau,limites)
    # Les récifs suivent les retours des quais. Au sud un banc de sable reste libre.
    ilots=np.array([[-1.06,-4.14],[-.78,-2.56],[-1.16,-6.88],[1.09,-1.93],
                    [-1.22,-1.36],[.12,-6.61],[.64,-5.934],[1.22,-4.275],
                    [2.28,-2.938],[3.57,-5.16],[4.56,-6.29],[6.38,-5.697],
                    [6.792,-5.16],[5.82,-2.11],[6.78,-1.559],[6.595,-.556]])
    def bouquet(i,k,dispersion):
        x,y=ilots[(i*5+k*3)%len(ilots)]+rng.normal(size=2)*dispersion
        e=rng.uniform(.66,1.18)*(.68 if y< -6.31 else 1.)
        return [float(np.clip(x,-1.23 if y < -3.1 else -6.84,6.775)),float(np.clip(y,-6.89,-.53)),
                -2.332,rng.uniform(0,360),e]
    for k in range(3):
        m = Matiere(('DD966D','DCBC8D','768C85')[k],0,46)
        poses=[bouquet(i,k,.387) for i in range(22)]
        for p in poses:
            p[4]*=rng.uniform(.42,.91)
        f=lot.creer(f'galets-{k}','Amas de galets dans le sable',poses)
        for j in range(3):
            f.boule([.24*j,rng.uniform(-.24,.21),.024],rng.uniform(.13,.42,3)*[1.2,.78,.63],m.varier(rng.uniform(.84,1.11)),8,5)
    for k in range(3):
        poses=[bouquet(i,k,.215) for i in range(11)]
        f=lot.creer(f'recif-{k}','Bouquet de corail et laminaires',poses)
        m=Matiere(('F67859','4EB399','DA9351')[k],5,63,0,10)
        for i in range(8):
            a=i*tau/8
            v=cos(a)*X+sin(a)*Y
            p=v*.21+Z*rng.uniform(.18,.48)
            q=p+v*.061+Z*rng.uniform(.18,.44)
            f.fil(bezier([[0,0,0],.09*Z,p,q],6),np.linspace(.048,.019,7),m,6)
            f.fil([p*.73,p+v*.102,p+v*.18+.13*Z],[.029,.025,.014],m,5)
    # Les longues lames suivent la pente des blocs sous le ponton.
    poses=[[x,y,-2.32,rng.uniform(0,360),rng.uniform(.68,1.132)] for x,y in ilots[::2]]
    f=lot.creer('laminaire','Forêt sous-marine de rubans turquoise',poses)
    for i in range(16):
        a=i*2.39996
        u=cos(a)*X+sin(a)*Y
        longueur=rng.uniform(.639,1.622)
        t=np.linspace(0,1,16)[:,None]
        centre=u*(.163+.238*t)+longueur*Z*t+.113*np.sin(7.*t+a)*t*X
        largeur=np.cross(Z,u)*(.022+.052*np.sin(t*pi))*(1.-t**6)
        teinte=Matiere(('17BA94','218B84','84BF69')[i%3],5,36,0,9)
        f.ajouter([centre-largeur,centre+largeur],grille(len(t),2),teinte)
    poissons(lot)


def jetee(lot):
    f=lot.creer('estacade','Estacade de cèdre et échelle de bain',[[3.95,.25,0,0,1]])
    for x in (-.74,.74):
        f.bloc([x,-3.69,.434],[.19,4.32,.224],ACAJOU,.028)
        f.poutre([x,-1.60,.412],[x,-.026,1.238],.223,.294,ACAJOU,.026)
        for y in (-.33,-1.68,-3.66,-5.62):
            hauteur=1.78 if y>-.4 else 1.
            f.cyl([x,y,-2.38],[x,y,hauteur],.121,ACAJOU,12,r2=.116,biseau=.021)
            f.cyl([x,y,hauteur-.07],[x,y,hauteur+.01],.122,CEDRE,12,biseau=.016)
            f.obstacle([x,y,hauteur-.12],[.25,.25,.26])
            for i in range(3):
                f.anneau([x,y,hauteur-.1-.035*i],.122,.017,TOILE,Z,16,6)
        # Un fanal au bout de chaque traverse colore aussi l'eau de la coupe.
        q=np.array([x,-5.62,1.013])
        f.cyl(q,q+.154*Z,.066,METAL,10)
        f.cyl(q+.11*Z,q+.368*Z,.104,HUBLOT,10,r2=.124)
        f.cyl(q+.363*Z,q+.489*Z,.153,BLEU,10,r2=.019)
        for a in range(4):
            u=.093*(cos(a*pi*.5)*X+sin(a*pi*.5)*Y)
            f.cyl(q+u+.097*Z,q+u*1.28+.382*Z,.011,METAL,5)
        f.noter('lumieres',*list(q+.24*Z),1.81)
        for y in (-1.68,-3.66):
            a=np.array([x,y,.853]); b=a-Y*1.98
            f.fil(bezier([a,(a+b)*.5-.225*Z,b],17),.018,TOILE,7)
        f.obstacle([x,-3.58,.81],[.108,3.98,.5])
    for i in range(19):
        y=-1.60-(i+.5)*4.19/19
        f.bloc([0,y,.576],[1.915+.03*cos(7*i),4.19/19-.009,.088],CEDRE.varier(.94+.096*cos(i*4.3)),.016)
        for x in (-.673,.673):
            f.cyl([x,y,.618],[x,y,.625],.017,METAL,8)
    for i in range(5):
        h=.78+i*.16
        f.bloc([0,-1.44+i*.32,h-.082],[1.898,.316,.164],CEDRE.varier(.92+.062*i),.015)
    for x in (-.336,.336):
        f.cyl([x,-5.99,-1.67],[x,-5.99,.65],.033,METAL)
        f.fil(bezier([[x,-5.99,.65],[x,-5.99,1.36],[x,-5.44,1.36],[x,-5.44,.62]],17),.036,BLEU,9)
    for j in range(7):
        f.cyl([-.336,-5.99,.418-j*.295],[.336,-5.99,.418-j*.295],.023,OR)
    f.anneau([.854,-4.55,.74],.287,.073,CORAIL,X)
    for i in range(4):
        t=tau*i/4
        f.fil(arc(.287,t-.21,t+.21,7,[.854,-4.55,.74],X),.078,TOILE,10)


def poissons(lot):
    for i, ton in enumerate(('FF9E31','FCF498','407AAA')):
        points=[[(.22+i*.125)+2.035*cos(a),-5.74+.788*sin(a),-1.11+.18*i+.23*sin(2*a)]
                for a in np.arange(20)*tau/20]
        f=lot.creer(f'poisson-{i}','Poisson-lune à rayures', mouvements=[
            dict(type='nage',amplitude=.068,longueur=.69,periode=1.16+i*.18),
            dict(type='trajet',points=points,duree=22+i*1.71,decalage=i*.022,boucle=True,oriente=True)])
        f.boule([0,0,0],[.273,.071,.129],Matiere(ton,5,85),18,10)
        plaque(f,[(-.224,0),(-.386,.136),(-.36,-.102)],[0,0,0],.022,CORAIL)
        for x in (-.108,-.037,.016):
            f.boule([x,0,0],[.019,.072,.126],BLEU,9,7)
        for s in (-1,1):
            f.boule([.157,.054*s,.036],.024,FONCE,8,7)
            f.boule([.164,.072*s,.049],.007,CHAUX,6,5)
