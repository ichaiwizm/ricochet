"""L'observatoire et sa coupole fendue, sur la terrasse orientale."""
from math import sin, cos, pi, tau
import numpy as np
from volume import Matiere, X, Y, Z, grille, arc, unite, rotation, bezier
from decoupe import segment, plaque, lettres
from rivage import (SOL, CHAUX, PIERRE, GRES, OCRE, TUILE, TURQUOISE, BLEU, FONCE,
                    ACAJOU, CEDRE, OR, METAL, TOILE, HUBLOT, CORAIL)


def coupole(lot):
    x,y=4.46,4.38
    poses=[[x,y,SOL,0,1]]
    f=lot.creer('rotonde','Rotonde des cartes marines',poses)
    f.obstacle([0,0,2.1],[3.79,3.8,4.2])
    f.profil([0,0,0],[(0,0),(2.122,0),(2.122,.16),(2.051,.20),(2.02,.46),(1.942,.52),
                       (1.86,3.57),(1.92,3.74),(1.921,3.97),(0,3.97)],CHAUX,n=64)
    bandes=[(.128,2.138,.061,GRES),(.506,1.987,.05,PIERRE),(2.724,1.93,.077,PIERRE),
            (2.845,1.964,.046,CORAIL),(3.38,1.944,.042,CORAIL),(3.57,2.087,.119,BLEU),
            (3.703,2.14,.056,TOILE),(4.008,1.97,.057,METAL)]
    for h,r,e,m in bandes:
        f.anneau(Z*h,r,e,m,Z,80,7)
    for i in range(12):
        a=tau*i/12
        u=X*cos(a)+Y*sin(a)
        v=np.cross(Z,u)
        R=rotation(a+pi/2)
        p=1.936*u
        if i!=9:
            f.bloc(p+1.68*Z,[.54,.103,1.36],BLEU,.023,R)
            f.bloc(p+1.68*Z+.057*u,[.416,.025,1.19],HUBLOT,.009,R)
            for h in (1.46,1.91):
                f.bloc(p+h*Z+.083*u,[.44,.034,.064],BLEU,.013,R)
            f.bloc(p+1.68*Z+.095*u,[.044,.025,1.24],BLEU,.009,R)
            f.bloc(p+Z*.988,[.68,.37,.11],GRES,.022,R)
            f.bloc(p+Z*2.39,[.69,.294,.127],TUILE,.026,R)
            f.noter('lumieres',*list(p+1.68*Z+.212*u),1.39)
        q=u*1.873+3.108*Z
        f.cyl(q-.03*u,q+.083*u,.176,BLEU,18,biseau=.013)
        f.anneau(q+.074*u,.177,.034,OR,u,24,7)
        f.boule(q+.094*u,.061,OR,12,8)
        f.poutre(1.94*u+3.16*Z,2.223*u+3.576*Z,.12,.13,ACAJOU,.017)
        f.cyl(2.121*u+3.632*Z,2.121*u+4.222*Z,.033,METAL,9)
        f.boule(2.121*u+4.24*Z,.058,OR)
    f.anneau(Z*4.204,2.12,.036,METAL,Z,72)
    for i in range(11):
        p=np.array([.704,-2.14,0])
        f.poutre(p+1.95*Z+i*.209*Z,p+.536*X+Z*(1.95+i*.209),.043,.05,OR,.008)
    for dx in (.704,1.24):
        f.cyl([dx,-2.14,.5],[dx,-2.14,4.281],.032,ACAJOU,10)
    f.bloc([0,-1.92,1.218],[1.137,.254,2.187],BLEU,.043)
    for i in range(7):
        f.bloc([(i-3)*.127,-2.055,1.215],[.123,.06,2.01],TURQUOISE.varier(.87+.09*(i%3)),.012)
    f.anneau([0,-2.106,1.664],.257,.038,OR,-Y)
    f.cyl([0,-2.08,1.664],[0,-2.116,1.664],.232,HUBLOT,32)
    f.boule([.326,-2.118,.99],.059,OR)
    f.noter('lumieres',0,-2.19,1.66,1.01)
    for i in (0,1):
        f.bloc([0,-2.15+.28*i,.066+.14*i],[1.39,.44,.132],PIERRE,.021)

    d=lot.creer('coupole','Coupole de cuivre et grande lunette',[[x,y,SOL+3.93,0,1]],
                mouvements=[dict(type='balance',centre=[0,0,0],axe=[0,0,1],degres=28,periode=93,phase=.08)])
    # Fuseaux incurvés laissant entre eux le passage du tube.
    r=1.893
    d.cyl([0,0,-.045],[0,0,.183],1.902,FONCE,64,biseau=.047)
    d.boule([0,0,.218],[1.78,1.78,1.64],BLEU,40,16)
    for i in range(24):
        if i in (17,18):
            continue
        a=np.linspace(i*tau/24,(i+1)*tau/24,6)
        t=np.linspace(.0,pi/2-.078,16)[:,None]
        n=np.stack((np.cos(t)*np.cos(a),np.cos(t)*np.sin(a),np.broadcast_to(np.sin(t),(16,6))),axis=-1)
        p=r*n+Z*.184
        m=TURQUOISE.varier(1+.108*sin(3.47*i))
        q=p-.047*n
        d.ajouter(p,grille(6,16),m,n)
        d.ajouter(q,grille(6,16)[:,::-1],BLEU,-n)
        for k in (0,-1):
            d.ajouter([p[:,k],q[:,k]],grille(16,2)[:,::(1 if k==0 else -1)],m)
        if i%2==1 or i==19:
            d.fil(p[:,0],.024 if i!=19 else .06,OR if i==19 else BLEU,7)
        if i==16:
            d.fil(p[:,-1],.06,OR,8)
    d.cyl(Z*2.028,Z*2.16,.205,METAL,32,biseau=.03)
    d.cyl(Z*2.07,Z*2.49,.051,OR,14)
    d.boule(Z*2.454,.109,OR)
    v=unite([0,-1,.61])
    p=Z*.204
    d.cyl(p+1.25*v,p+3.18*v,.208,OR,32,r2=.347,biseau=.035)
    for h,ra in ((1.914,.338),(2.17,.348),(2.94,.39),(3.194,.421)):
        d.cyl(p+(h-.053)*v,p+(h+.053)*v,ra,ACAJOU if h<3 else BLEU,32,biseau=.021)
        d.anneau(p+h*v,ra,.016,OR,v)
    d.cyl(p+3.219*v,p+3.26*v,.355,FONCE,40)
    d.boule(p+3.258*v,[.32,.32,.067],Matiere("3999AC",12,55),32,14,R=rotation(1.022,X))
    d.anneau(p+3.261*v,.36,.033,OR,v)
    d.boule(p+3.338*v+.109*Z-.123*X,.041,CHAUX)
    d.cyl(Z*2.221,Z*3.407,.029,OR,9)
    pavillon(d,np.array([0,0,3.391]),1.26,.616)


def pavillon(f,p,longueur,h):
    n=21
    t=np.linspace(0,1,n)
    for k in range(3):
        q=p+np.column_stack((longueur*t,.143*t*np.sin(10*t),t*.064+.061*np.sin(t*5)))
        a=q-Z*h*(k/3.)
        b=q-Z*h*((k+1)/3.)
        m=Matiere('E7402F' if k!=1 else 'FFF0AB',4,44,0,92)
        f.ajouter([a,b,a-.008*Y,b-.008*Y],np.vstack((grille(n,2)[:,::-1],grille(n,2)+2*n)),m)


def cafe(lot):
    f=lot.creer('chalet','Glacier à la marquise de safran', [[-4.05,-.36,SOL,0,1]])
    f.obstacle([0,0,1.26],[3.96,2.13,2.53])
    f.obstacle([0,-1.32,.53],[3.49,.557,1.06])
    f.bloc([0,0,1.24],[3.96,2.13,2.48],CHAUX,.075)
    f.bloc([0,0,.293],[3.987,2.163,.58],GRES,.052)
    f.bloc([0,0,2.393],[4.189,2.293,.186],TUILE,.039)
    f.bloc([0,0,2.529],[4.23,2.34,.101],PIERRE,.025)
    f.bloc([0,0,2.64],[3.879,2.12,.142],CHAUX,.038)
    f.bloc([0,-1.077,1.48],[3.411,.068,1.415],BLEU,.019)
    for i in range(7):
        x=(i-3)*.457
        f.bloc([x,-1.124,1.538],[.416,.048,1.167],FONCE,.01)
        for j in range(3):
            y=(j-1)*.112
            h=.119+.097*(1+sin(i+5.33*j))
            p=X*(x+y)-Y*1.181+Z*1.204
            f.cyl(p,p+h*Z,.048,(OR,CORAIL,TURQUOISE)[(i+j)%3],10,biseau=.008)
            f.cyl(p+h*Z,p+(h+.071)*Z,.023,TOILE,10)
    f.bloc([0,-1.20,1.16],[3.463,.236,.085],CEDRE,.014)
    f.bloc([0,-1.288,.506],[3.5,.461,.93],TURQUOISE,.044)
    f.bloc([0,-1.34,1.0],[3.673,.619,.099],CEDRE,.019)
    f.bloc([0,-1.54,.542],[2.143,.047,.481],BLEU,.038)
    lettres(f,'GLACES',np.array([0,-1.593,.54]),.282,TOILE)
    # Une marquise cintrée, ourlée d’une bande de festons, sous les fruits confits.
    n=21
    t=np.linspace(0,pi/2,n)
    flanc=np.column_stack((0*t,-1.022-.967*np.sin(t),2.021+.465*np.cos(t)))
    voile=Matiere('E98732',4,28)
    for i in range(7):
        x=.56*(i-3)
        a,b=flanc+X*(x-.28),flanc+X*(x+.28)
        f.ajouter([a,b],grille(n,2),voile.varier(1-.017*(i%2)))
        f.ajouter([a-.018*Z,b-.018*Z],grille(n,2)[:,::-1],TOILE)
        f.fil(a,.021,TOILE,7)
        if i==6:
            f.fil(b,.021,TOILE,7)
        f.bloc([x,-1.984,1.978],[.56,.061,.092],voile,.008)
        fond=np.linspace(-1,1,24)
        ourlet=np.column_stack((x+.28*fond, -2.009+0*fond, 1.94-.12*np.sqrt(np.maximum(0,1-fond**2))))
        f.ajouter([ourlet,ourlet+Z*(1.97-ourlet[:,2])[:,None]],grille(len(fond),2),voile)
        f.ajouter([ourlet-.008*Y,ourlet-.008*Y+Z*(1.97-ourlet[:,2])[:,None]],grille(len(fond),2)[:,::-1],voile)
        f.fil(ourlet-.012*Y,.021,TOILE,7)
        f.boule([x,-2.015,1.972],[.047,.018,.047],CHAUX,12,8)
    for s in (-1,1):
        f.poutre([s*1.83,-1.05,1.534],[s*1.83,-1.93,2.086],.053,.066,BLEU,.012)
        for i in range(2):
            p=X*s*1.99+Y*(i-.5)*.81+1.43*Z
            f.bloc(p,[.076,.65,.90],BLEU,.015)
            f.bloc(p+X*s*.046,[.034,.506,.748],HUBLOT,.009)
            for j in range(6):
                f.bloc(p+X*s*.089+(j-2.5)*.127*Z,[.098,.593,.069],TURQUOISE,.012)
    for x in (-1.25,1.25):
        f.noter('lumieres',x,-1.33,1.94,1.72)
        f.boule([x,-1.31,1.971],.085,HUBLOT)
    f.bloc([.74,.36,2.879],[.922,.734,.352],GRES,.047)
    f.cyl([.74,.36,2.97],[.74,.36,3.438],.156,ACAJOU,18)
    f.cyl([.74,.36,3.404],[.74,.36,3.48],.225,TOILE,18)
    f.noter('vapeurs',.74,.36,3.5,.27)
    # Cornet en relief à la pointe du toit.
    p=np.array([-.922,-.433,2.666])
    f.cyl(p,p+.784*Z,.044,OCRE,16,r2=.29)
    for k in range(3):
        f.boule(p+Z*(.817+.152*k)+X*(k-1)*.099,[.27,.271,.26],(CHAUX,CORAIL,TOILE)[k])
    f.boule(p+Z*1.372,.087,TUILE)


def sphere(lot):
    p=[-4.28,3.43,SOL,0,1]
    f=lot.creer('sphere','Astrolabe sur sa table de pierre',[p])
    f.obstacle([0,0,1.15],[1.55,1.55,2.3])
    f.profil([0,0,0],[(0,0),(.924,0),(.94,.137),(.747,.21),(.536,.71),
                       (.647,.836),(.68,.923),(.523,1.06),(0,1.06)],CHAUX,n=12)
    f.anneau(Z*.819,.637,.053,OR,Z,36,7)
    f.cyl(Z*.947,Z*1.16,.42,ACAJOU,24)
    f.anneau(Z*2.05,.988,.051,BLEU,-Y,68,9)
    f.cyl(Z*1.02,Z*3.187,.033,OR)
    f.boule(Z*3.176,.126,OR)
    f.boule(Z*2.05,.287,HUBLOT,24,16)
    f.noter('lumieres',0,0,2.05,1.76)
    g=lot.creer('orbites','Couronnes de l’astrolabe',[p],
                mouvements=[dict(type='tourne',centre=[0,0,0],axe=[0,0,1],tours_minute=1.82)])
    for i in range(3):
        v=rotation(.82*i+.21)
        n=unite([0,.4+.59*i,1])@v
        r=.882-i*.18
        g.anneau(Z*2.05,r,.027,OR,n,54,8)
        g.boule(Z*2.05+r*(X@v),.096,(CORAIL,BLEU,TURQUOISE)[i])
