"""Découpes et lettres tracées à l'atelier. Repère de façade X, Z, face au sud."""
from math import cos, sin, tau, pi
import numpy as np
from volume import X, Y, Z, grille, unite, rotation, arc


def croix(a, b):
    return a[..., 0]*b[..., 1]-a[..., 1]*b[..., 0]


def oreilles(p):
    # Triangulation d'un contour simple orienté dans le sens trigonométrique.
    sommets = list(range(len(p)))
    f = []
    while len(sommets)>3:
        for i, b in enumerate(sommets):
            a, c = sommets[i-1], sommets[(i+1)%len(sommets)]
            u, v, w = p[[a,b,c]]
            if croix(v-u, w-u) < 1e-10:
                continue
            q = p[[j for j in sommets if j not in (a,b,c)]]
            if ((croix(v-u, q-u)>=-1e-10) & (croix(w-v, q-v)>=-1e-10) & (croix(u-w, q-w)>=-1e-10)).any():
                continue
            f.append([a,b,c])
            sommets.pop(i)
            break
        else:
            raise ValueError(f'Contour invalide {p}')
    return np.array([*f, sommets])


def plaque(f, contour, c, e, mat, u=X, v=Z):
    p = np.asarray(contour, float)
    if croix(p, np.roll(p,-1,axis=0)).sum() < 0:
        p = p[::-1]
    normal = unite(np.cross(u, v))
    q = c + p @ np.array([u,v])
    tri = oreilles(p)
    faces = np.vstack((grille(len(p),2,True),tri[:,::-1],tri+len(p)))
    f.ajouter([q-e*.5*normal,q+e*.5*normal],faces,mat)


def segment(f, centre, inner, outer, a, b, e, mat, n=12, u=X, v=Z):
    t = np.linspace(a,b,n+1)
    d = np.cos(t[:, None])*u+np.sin(t[:, None])*v
    w = unite(np.cross(u,v))
    p = [d*outer-w*e/2, d*outer+w*e/2, d*inner+w*e/2, d*inner-w*e/2]
    h = n+1
    f.ajouter(np.array(p)+centre, np.vstack((grille(h,4,False,True),[0,h,2*h],[2*h,3*h,0],
                                                  [n,2*h+n,h+n],[2*h+n,n,3*h+n])),mat)


# Coordonnées dans une grille de quatre colonnes sur six. Les retours lèvent le pinceau.
ALPHABET = {
    'A': '002640 1232', 'B': '00063645443403 3443413000', 'C': '4536160501103041',
    'D': '00062645412000', 'E': '46060040 0333', 'F': '460600 0333',
    'G': '45361605011030414323', 'H': '0006 4046 0343', 'I': '2620 1636 1030',
    'J': '4606 3631201001', 'K': '0600 460240', 'L': '060040',
    'M': '0006234640', 'N': '00064046', 'O': '163645413010010516',
    'P': '00063645433403', 'Q': '163645413010010516 2240', 'R': '00063645433403 2340',
    'S': '453616050413334241301001', 'T': '0646 2620', 'U': '060110304146',
    'V': '062046', 'W': '0600224046', 'X': '0640 0046',
    'Y': '062346 2320', 'Z': '06460040', '0': '163645413010010516',
    '1': '052620 0040', '2': '0516364543320040', '3': '06163645433423 3341301000',
    '4': '360243 3630', '5': '4606033341301001', '6': '36160501103041432303',
    '7': '064610', '8': '163645433413030516 13433130100113', '9': '400635160503133343',
    '-': '0343', '+': '0343 2521', '/': '0046',
    '!': '2622 2120',
}


def lettres(f, texte, centre, hauteur, mat, epaisseur=.102, u=X, v=Z, plein=True):
    """Enseigne dans l'espace. Une traverse en relief par segment, pas de texture."""
    pas = hauteur/6
    r = hauteur*epaisseur/2
    normal = unite(np.cross(u,v))
    for k, symbole in enumerate(texte):
        if symbole == ' ':
            continue
        origine = centre+u*((k-(len(texte)-1)*.5)*6.12-2)*pas-v*3*pas
        for trace in ALPHABET[symbole].split():
            path = [origine+pas*int(a)*u+pas*int(b)*v for a,b in zip(trace[::2],trace[1::2])]
            for a,b in zip(path,path[1:]):
                if np.linalg.norm(b-a) < 1e-8:
                    continue
                if plein:
                    f.poutre(a,b,2*r,1.35*r,mat,r*.21,normal)
                else:
                    f.cyl(a,b,r,mat,9)
            for p in path:
                f.cyl(p-normal*r*.58,p+normal*r*.58,r,mat,10) if plein else f.boule(p,r,mat,8,6)
