"""Une horloge à ciel ouvert sur une terrasse de bois noirci."""
from math import sin, cos, pi, tau
from pathlib import Path
import numpy as np
import sys
sys.path.insert(0, str(Path(__file__).resolve().parents[1]))
from volume import Lot, Matiere, X, Y, Z, rotation, arc, unite
from echappement import (fabriquer, couronne, direction, boulon, LAITON, OR, BRONZE,
                         ACIER, ARGENT, BLEU, CIEL, NOIR, RUBIS, IVOIRE, AXE)

LUMIERE = Matiere("FFE2A9", 10, 4)
BOIS = Matiere("754636", 1, 38)
SOMBRE = Matiere("392738", 1, 25)


def etoile(f, p, taille, a=0, ton=OR):
    """Quatre pointes embouties entre deux contre-poinçons."""
    n = 8
    motif = [p+direction(a+i*tau/n)*taille*(.31 if i%2 else 1.) for i in range(n)]
    f.ajouter([*motif, p+AXE*taille*.31, p-AXE*taille*.31],
              [[8, i, (i+1)%n] for i in range(n)] + [[9, (i+1)%n, i] for i in range(n)], ton)


def cadran(lot, roues):
    centre = Z*2.52+Y*.27
    f = lot.creer('cadran', 'Cercle du ciel et flasques du mécanisme')
    f.obstacle([0, .13, 2.4], [4.52, .94, 4.8])
    f.obstacle([0, .12, 1.65], [5.02, .38, 1.31])
    f.cyl(centre+Y*.09, centre+Y*.052, 2.308, NOIR, 144, biseau=.012)
    couronne(f, centre, 2.03, 2.373, .20, BLEU, .032, 160)
    couronne(f, centre-.063*Y, 2.306, 2.401, .15, BRONZE, .022, 160)
    for r, y, d in ((2.026,.127,.023),(2.064,.108,.009),(2.282,.11,.015),(2.347,.154,.027),(2.395,.082,.021)):
        f.anneau(centre-Y*y, r, d, OR if d < .023 else LAITON, AXE, 192, 10)
    for i in range(120):
        a = i*tau/120
        v = direction(a)
        o = centre-Y*.115
        if not i%10:
            etoile(f, o+v*2.167, .099, a, OR)
            f.boule(o+v*2.167+AXE*.021, [.024,.017,.024], LUMIERE)
        else:
            long = .149 if not i%5 else .064 if i%2 else .038
            f.poutre(o+v*2.244, o+v*(2.244-long), .014 if i%5 else .027, .021, OR, .004, AXE)
    rng = np.random.default_rng(128)
    for i in range(160):
        a, r = rng.uniform(0,tau), 2.*np.sqrt(rng.uniform(.06,1))
        p = centre+direction(a)*r+Y*.049
        if i%7:
            f.boule(p, rng.uniform(.006,.019), LUMIERE if i%3 else CIEL, 7, 5)
        else:
            etoile(f, p, rng.uniform(.047,.096), a/18)
    for k, (z,p,_,_) in enumerate(roues):
        # Les paliers traversent la plaque jusqu'au cache vissé du revers.
        f.cyl(p+.64*Y, p+Y*.035, .043+z*.0005, BRONZE, 28, biseau=.009)
        for y in (.22,.61):
            f.cyl(p+(y-.044)*Y, p+(y+.044)*Y, .135, LAITON, 32, biseau=.008)
            f.anneau(p+y*Y, .141, .012, OR, Y)
        f.cyl(p+Y*.628, p+Y*.692, .09, BLEU, 12, biseau=.008)
        f.cyl(p+Y*.675, p+Y*.715, .045, ACIER, 6, biseau=.01)
    # Jour de la lune. Croissant en métal usiné sur le cache arrière.
    o = centre+Y*.143
    couronne(f, o, 1.77, 1.86, .098, CIEL)
    for i in range(29):
        a = tau*i/29
        v = direction(a)
        p = o+v*1.632
        f.cyl(p-.079*Y,p+.013*Y,.126,BRONZE,24,biseau=.009)
        f.boule(p, [.114,.036,.114], IVOIRE, 24)
        # Disque d'ombre en rotation relative, de la nouvelle lune à la pleine lune.
        f.boule(p+.16*sin(a/2)*X+.024*Y, [.106*abs(cos(a/2))+.008,.026,.115], BLEU, 24)
    # Une minuterie fine borde les 29 phases et guide le regard jusqu’au centre.
    f.anneau(o+.015*Y, 1.831, .017, OR, AXE, 128)
    f.anneau(o, 1.366, .021, LAITON, AXE, 128)
    for i in range(60):
        a = tau*i/60
        v = direction(a)
        origine = o+Y*.018
        f.poutre(origine+v*(1.385 if i%5 else 1.345), origine+v*1.450,
                 .010 if i%5 else .026, .016, LUMIERE if not i%5 else OR, plat=Y)
    for i in range(12):
        v = direction(tau*i/12)
        etoile(f, o+v*1.20, .105, tau*i/12, LUMIERE if not i%3 else OR)
    # Les deux pieds sont fixés au plateau par une platine boulonnée.
    for s in (-1, 1):
        p = X*1.57*s+Y*.21
        f.obstacle(p+Z*.56,[.79,1.08,1.12])
        f.bloc(p+Z*.125,[.79,1.08,.24],BLEU,.055)
        f.bloc(p+Z*.257,[.7,.93,.055],LAITON,.013)
        for dx in (-.287,.287):
            for dy in (-.366,.366):
                q = p+X*dx+Y*dy
                f.cyl(q+.284*Z,q+.32*Z,.045,ARGENT,6,biseau=.006)
        for dy in (-.19,.25):
            p1 = p+Y*dy
            f.poutre(p1+.28*Z,p1+Z*1.074-X*.302*s,.266,.23,CIEL,.032,AXE)
            f.poutre(p1+.28*Z,p1+Z*1.21+X*.342*s,.211,.18,BRONZE,.023,AXE)
            f.cyl(p1+Z*.285,p1+Z*.808,.082,OR,biseau=.011)
    f.bloc([0,.27,.15],[3.4,.53,.30],BOIS,.057)
    f.obstacle([0,.27,.15],[3.4,.53,.3])
    f.bloc([0,-.013,.16],[1.84,.041,.19],LAITON,.014)
    for i in range(-7,8):
        etoile(f, np.array([i*.115,-.04,.16]),.045,.24,BLEU)
    pendule = lot.creer('balancier','Balancier à verre ambré', [[0,.89,2.50,0,1]],
                        mouvements=[dict(type='balance',centre=[0,0,0],axe=[0,1,0],degres=14,periode=2.85,phase=.13)])
    pendule.cyl([0,-.39,0],[0,.058,0],.089,BRONZE)
    pendule.cyl(Y*.058,Y*.132,.144,LAITON,28,biseau=.009)
    pendule.anneau(Y*.136,.118,.016,OR,Y)
    pendule.boule(Y*.125,[.085,.06,.085],LUMIERE,24,12)
    for x in (-.047,.047):
        pendule.cyl(X*x,X*x-1.80*Z,.017,OR,12)
    p = -1.72*Z
    pendule.boule(p,[.253,.081,.253],LAITON,32,14)
    pendule.anneau(p+.057*Y,.205,.022,OR,Y)
    pendule.boule(p+.067*Y,[.166,.066,.166],RUBIS,32,14)
    # L’étoile sertie poursuit le mouvement du verre. Le centre reste reconnaissable au clic.
    pendule.anneau(p+.084*Y,.184,.011,LUMIERE,Y)
    etoile(pendule, p+.135*Y, .113, 0, LUMIERE)
    for i in range(8):
        v=direction(i*tau/8)
        pendule.boule(p+.082*Y+v*.211,.019,LUMIERE,10,7)
    pendule.obstacle([0,0,-1.],[1.44,.35,2.])


def terrasse(lot):
    f = lot.creer('parquet','Parquet en éventail incrusté de filets dorés')
    f.cyl(-1.28*Z,-.05*Z,5.08,BLEU,144,r2=5.28,biseau=.073)
    for z, r in ((-.17,5.27),(-.28,5.245),(-1.17,5.11)):
        f.anneau(Z*z,r,.045,LAITON,Z,144)
    # Les lames suivent les rayons, les joints sont décalés entre les couronnes.
    rng=np.random.default_rng(986)
    for k,(r1,r2,n) in enumerate(((.042,1.62,28),(1.63,3.796,52),(3.81,5.26,84))):
        for i in range(n):
            angle=tau*(i+k*.31)/n
            a=np.linspace(angle+.0017,angle+tau/n-.0017,5)
            v=np.column_stack((np.cos(a),np.sin(a),np.zeros_like(a)))
            p=[r2*v-.09*Z,r2*v-.006*Z,(r2-.009)*v, (r1+.009)*v,r1*v-.006*Z,r1*v-.09*Z]
            from volume import grille
            faces=grille(5,6,False,True)
            f.ajouter(p,faces,SOMBRE.varier(rng.uniform(.85,1.22)))
    f.cyl(-.079*Z,Z*.001,.044,OR)
    for r in (1.625,3.802,4.745,4.79,5.17):
        f.anneau(-.006*Z,r,.013,LAITON,Z,176,6)
    for i in range(72):
        t=tau*i/72
        u=np.array([cos(t),sin(t),0])
        f.poutre(u*4.729+Z*.002,u*(4.38 if i%6==0 else 4.568)+Z*.002,.019,.005,OR)
    # La rambarde repose exactement entre les inserts du sol.
    poteaux=[]
    for i in range(32):
        a=tau*(i+.5)/32
        u=X*cos(a)+Y*sin(a)
        p=u*5.003
        poteaux.append([*p,360*i/32,1])
    pilier=lot.creer('garde-corps','Montant de la galerie',poteaux)
    pilier.profil([0,0,0],[(0,0),(.098,0),(.098,.062),(.073,.092),(.045,.19),(.031,.88),
                           (.056,.918),(.061,1.006),(.089,1.063),(0,1.063)],BRONZE,n=16)
    pilier.boule([0,0,1.099],.075,OR,12,8)
    for z,d,m in ((.21,.021,LAITON),(.49,.016,BRONZE),(.995,.039,LAITON)):
        f.anneau(Z*z,5.003,d,m,Z,192,9)
    for s in (-1,1):
        p=X*s*3.47+Y*.72
        f.obstacle(p+Z*.864,[.55,.55,1.73])
        f.profil(p,[(0,0),(.284,0),(.204,.19),(.125,.24),(.08,1.34),(.201,1.46),(.22,1.55),(0,1.57)],CIEL)
        f.anneau(p+Z*1.51,.224,.036,OR)
        f.boule(p+Z*1.797,.246,LUMIERE,32,18)
        for a in range(3):
            f.anneau(p+Z*1.80,.25,.012,LAITON,direction(a*pi/3))
        f.noter('lumieres',*list(p+Z*1.80),1.38)


if __name__ == '__main__':
    lot=Lot()
    cadran(lot, fabriquer(lot))
    terrasse(lot)
    lot.enregistrer(sys.argv[1])
