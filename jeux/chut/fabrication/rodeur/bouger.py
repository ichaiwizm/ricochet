"""Clips du rôdeur, calculés (aucune prise captée) : appuis d'abord, corps ensuite, vêtement et cheveux enfin.
python3 bouger.py → travail/clips.npz"""
import numpy as np, sys
from numpy.linalg import norm
from scipy.interpolate import PchipInterpolator
from scipy.ndimage import gaussian_filter1d
import corps as c
from corps import V,X,Y,Z,rot,unit,P,indice
I3=np.eye(3); G9=9.81
def lisse(a,b,x): u=np.clip((x-a)/(b-a),0,1); return u*u*(3-2*u)
def cle(t,ts,vs,T=None,saut=0):
    """courbe par points, périodique si T ; `saut` : ce qu'elle gagne en un tour"""
    ts,vs=np.asarray(ts,float),np.asarray(vs,float)
    if T:
        ts=np.r_[ts-T,ts,ts+T]; vs=np.r_[vs-saut,vs,vs+saut]
    return PchipInterpolator(ts,vs,axis=0)(t)
APPUI=V(.168,0,-.073)            # de la cheville à la plante, pied à plat
class Pose:
    def __init__(s):
        s.L={}; s.G=None; s.bassin=P('bassin').copy()
    def monter(s,de=None):
        n=len(c.NOMS); s.G=np.zeros((n,3,3)); s.T=np.zeros((n,3))
        for i in range(n):
            p=c.PARENT[i]; L=s.L.get(i,I3)
            if p<0: s.G[i]=L; s.T[i]=0; continue
            s.G[i]=s.G[p]@L; s.T[i]=s.T[p]+s.G[p]@(c.REPOS[i]-c.REPOS[p])
            if c.NOMS[i]=='bassin': s.T[i]=s.bassin
        return s
    def loc(s,n,R): i=indice[n]; s.L[i]=R@s.L.get(i,I3)
    def fixer(s,n,R):           # rotation voulue dans le repère du personnage
        i=indice[n]; s.L[i]=s.G[c.PARENT[i]].T@R; s.monter()
    def deux(s,a,b,d,but,pole):
        """chaîne a-b-d, longueurs gardées, bout en `but`"""
        A=s.T[indice[a]]; ra,rb=P(b)-P(a),P(d)-P(b); la,lb=norm(ra),norm(rb); v=but-A; D=norm(v); s.trop=max(0,D-(la+lb)*.9995); D=np.clip(D,abs(la-lb)+.01,(la+lb)*.9995); u=unit(v)
        pole=unit(pole-u*(pole@u)); x=(la*la-lb*lb+D*D)/(2*D); h=np.sqrt(max(0,la*la-x*x)); B=A+u*x+pole*h; C=A+u*D
        def base(d1,n): d1=unit(d1); n=unit(n-d1*(n@d1)); return np.stack([d1,n,np.cross(d1,n)],1)
        ur=unit(P(d)-P(a)); pr=ra-ur*(ra@ur); pr=pr if norm(pr)>1e-3 else V(1,0,0)
        nr,nn=np.cross(ur,unit(pr)),np.cross(u,pole)
        s.fixer(a,base(B-A,nn)@base(ra,nr).T); s.fixer(b,base(C-B,nn)@base(rb,nr).T)
    def jambe(s,k,plante,alpha,cap,orteil):
        """plante : point sous l'avant du pied. alpha : talon levé, degrés."""
        R=rot(Z,cap)@rot(Y,alpha); q=APPUI*V(1,0,1); ch=np.asarray(plante)+V(0,0,.022)-R@q
        s.deux('cuisse.'+k,'jambe.'+k,'pied.'+k,ch,V(1,(-.10 if k=='g' else .10),0)); t=s.trop
        s.fixer('pied.'+k,R); s.fixer('orteils.'+k,rot(Z,cap)@rot(Y,alpha*(1-orteil))); return t
    def tete(s,yaw=0,pitch=0,roll=0,tenue=1.,vers=None,part=0):
        """la tête garde son sens dans l'espace, le cou s'y prête"""
        veut=rot(Z,yaw)@rot(Y,pitch)@rot(X,roll)
        from scipy.spatial.transform import Rotation as Ro
        if vers is not None: veut=veut@Ro.from_rotvec(Ro.from_matrix(veut.T@vers).as_rotvec()*part).as_matrix()      # visage tourné vers un sens donné
        for n,k in (('cou1',.22),('cou2',.30),('cou3',.45),('tete',1.)):
            i=indice[n]; g=s.G[i]; e=Ro.from_matrix(veut@g.T).as_rotvec(); s.fixer(n,Ro.from_rotvec(e*k*(tenue if n!='tete' else 1)).as_matrix()@g)
    def main(s,k,pos,a,n,pole,partage=.5):
        """poignet en pos, doigts vers a, dos de la main vers n"""
        s.deux('bras.'+k,'coude.'+k,'main.'+k,np.asarray(pos,float),np.asarray(pole,float))
        a=unit(np.asarray(a,float)); n=np.asarray(n,float); n=unit(n-a*(a@n)); t=np.cross(n,a) if k=='g' else np.cross(a,n)
        F=c.MAIN[k][1]; Fr=np.stack([a,t,n],1); 
        if np.linalg.det(F)*np.linalg.det(Fr)<0: Fr[:,1]*=-1
        R=Fr@F.T; s.tordre(k,R,partage)
    def tordre(s,k,R,partage=.5):
        from scipy.spatial.transform import Rotation as Ro
        g=s.G[indice['coude.'+k]]; ax=unit(P('main.'+k)-P('coude.'+k)); d=Ro.from_matrix(g.T@R).as_quat(); tw=2*np.arctan2(d[:3]@ax,d[3]); tw=(tw+np.pi)%(2*np.pi)-np.pi
        s.fixer('torsion.'+k,g@rot(ax,np.degrees(tw)*partage)); s.fixer('main.'+k,R)
    def doigts(s,k,plie=0,ecart=0,un={}):
        F=c.MAIN[k][1]; a,t,n=F.T; sg=np.sign(np.linalg.det(F))
        for j,d in enumerate(c.DOIGTS):
            q=un.get(d,plie); q=(q,q,q) if np.isscalar(q) else q
            for m in (1,2,3):
                nom=f'{d}{m}.{k}'; suite=P(f'{d}{m+1}.{k}') if m<3 else c.MAIN[k,d]; f=unit(suite-P(nom))
                ax=np.cross(f,-n) if d!='pouce' else np.cross(f,unit(-.6*n-.8*t)); R=rot(ax,q[m-1]*(1 if d!='pouce' else .6))
                if m==1 and ecart: R=rot(np.cross(a,t),ecart*(1.6,1,.15,-.75,-1.6)[j])@R
                s.loc(nom,R)
    def pend(s,k,serre=11,avant=0,coude=8,tourne=0):
        g=1 if k=='g' else -1
        s.loc('bras.'+k,rot(Y,-avant)@rot(X,-g*serre)); s.loc('coude.'+k,rot(Y,-coude)); s.loc('torsion.'+k,rot(unit(P('main.'+k)-P('coude.'+k)),g*tourne/2)); s.loc('main.'+k,rot(unit(P('main.'+k)-P('coude.'+k)),g*tourne/2))
def dos(p,pen=0,tor=0,inc=0):
    for n,k in (('lombes',.38),('dos',.34),('poitrine',.28)): p.loc(n,rot(Z,tor*k)@rot(X,inc*k)@rot(Y,pen*k))

# --- le pied : une plante posée, un talon qui se lève, un trajet ----------------------------------
class Pas:
    """un appui par tour. pose, plat, leve, part : instants. x : où la plante se pose dans le monde au tour 0."""
    def __init__(s,T,L,pose,plat,leve,part,x,y,cap,haut,amax,aterre,frotte=False): s.__dict__.update(locals())
    def a(s,t):
        T,L=s.T,s.L; k=np.floor((t-s.pose)/T); u=t-k*T; x0=s.x+k*L
        if u<s.part:
            al=s.aterre*(1-lisse(s.pose,s.plat,u))+s.amax*lisse(s.leve,s.part,u)**.8
            return V(x0,s.y,0),al,1.
        w=(u-s.part)/(T+s.pose-s.part); e=w*w*w*(w*(6*w-15)+10)*.55+.45*(w*w*(3-2*w)); h=s.haut*np.sin(np.pi*w)**1.2
        al=s.amax+(s.aterre-s.amax)*lisse(.08,.92,w); return V(x0+L*e,s.y,h),al,1. if s.frotte else (1-lisse(0,.3,w))+lisse(.8,1,w)
def bassin_haut(voulu,hanches,chevilles,T_boucle=True,marge=.012):
    """le bassin descend quand une jambe ne suffit pas, sans à-coup"""
    l=norm(P('jambe.g')-P('cuisse.g'))+norm(P('pied.g')-P('jambe.g'))-marge
    h=np.asarray(voulu).copy()
    for a,b in zip(hanches,chevilles):
        d=np.asarray(a)-np.asarray(b); r=np.sqrt(np.maximum(.05,l*l-d[:,0]**2-d[:,1]**2)); h=np.minimum(h,b[:,2]+r+.035)
    m='wrap' if T_boucle else 'nearest'; s=h.copy()
    from scipy.ndimage import minimum_filter1d
    n=max(3,len(h)//14); s=gaussian_filter1d(minimum_filter1d(h,2*n+1,mode=m),n*.5,mode=m); return s

def marcher(N,T,Lg,pg,pd,D,voulu,corps_,avant=0.):
    ts=np.arange(N)/N*T; v=Lg/T; F={}; 
    for k,q in (('g',pg),('d',pd)): F[k]=[q.a(t) for t in ts]
    x=np.array([D(t) for t in ts])-v*ts; lat=np.array([corps_(None,t)['y'] for t in ts])
    ch={k:np.array([f[0]+V(-v*t,0,.022)-rot(Z,(pg if k=='g' else pd).cap)@rot(Y,f[1])@APPUI for f,t in zip(F[k],ts)]) for k in 'gd'}
    h=[np.stack([x+0*ts,lat+s*.082,0*ts],1) for s in (1,-1)]; z=bassin_haut(np.array([voulu(t) for t in ts]),h,[ch['g'],ch['d']])
    r=[]; trop=0
    for i,t in enumerate(ts):
        p=Pose(); o=corps_(p,t); p.bassin=V(x[i]-.03+avant,o['y'],z[i]); p.monter(); o['apres'](p)
        for k,q in (('g',pg),('d',pd)):
            f=F[k][i]; trop=max(trop,p.jambe(k,f[0]+V(-v*t,0,0),f[1],q.cap,f[2]))
        r.append(p)
    return r,trop

# --- les six allures ------------------------------------------------------------------------------
CLIPS={}
def debout(p,t,T,poids=1.,z=1.192):
    """les pieds ne bougent jamais ; le bassin est au-dessus du pied gauche"""
    p.bassin=V(-.035,.022*poids,z)
def pieds_debout(p,x=0):
    return max(p.jambe('g',V(.175+x,.088,0),0,5,1),p.jambe('d',V(.075+x,-.112,0),0,-16,1))
def immobile(N=135,T=9.):
    r=[]; tr=0
    for i in range(N):
        t=i/N*T; p=Pose(); debout(p,t,T); s=np.sin(2*np.pi*t/T-.6)      # un souffle en neuf secondes
        p.loc('bassin',rot(X,-2.5)@rot(Z,-3)); dos(p,.35*s+1,2,3.5); p.pend('g',9,2,9,6); p.pend('d',8,5,13,10)
        p.doigts('g',3,1); d=9*lisse(5.2,5.9,t)*(1-lisse(7.1,8.6,t)); p.doigts('d',5,1,{'index':(5-d*1.6,5-d*.9,5)})
        p.monter(); p.tete(0,.25*s,-3); tr=max(tr,pieds_debout(p)); r.append(p)
    return dict(poses=r,duree=T,foulee=0,boucle=1,appuis=[(0,1,0,0),(0,1,1,0)],fondu=.9,trop=tr)
def net(t,a,b):
    """part doucement, s'arrête net"""
    u=np.clip((t-a)/(b-a),0,1); return u**1.25
def ecoute(N=240,T=8.):
    r=[]; tr=0
    for i in range(N):
        t=i/N*T; p=Pose(); debout(p,t,T); q=net(t,.5,2.7)-lisse(5.6,7.7,t); w=net(t,3.55,3.95)-lisse(5.3,7.2,t)
        p.loc('bassin',rot(X,-2.5)@rot(Z,-3+4*q)); dos(p,2+3*w,2+7*q,3.5-3*w); p.pend('g',8,3,10,6); p.pend('d',7,5,14,10)
        p.doigts('g',3,1+3*w); p.doigts('d',5,1+4*w); p.monter(); p.tete(-16+50*q,2*w,-3-15*w); tr=max(tr,pieds_debout(p)); r.append(p)
    return dict(poses=r,duree=T,foulee=0,boucle=1,appuis=[(0,1,0,0),(0,1,1,0)],fondu=.6,trop=tr)
def marche(N=96,T=2.4,Lg=1.30):
    pg=Pas(T,Lg,.72,.86,T+.02-.10,T+.12-.0,1.06,.075,4,.055,34,13); pd=Pas(T,Lg,1.72,1.86,T+.62,T+1.02,1.54,-.095,-13,.0,30,20,True)
    # le gauche part à 0,12 s et se pose à 0,72 ; le droit part à 1,02, frotte et rejoint à 1,72 ; puis on attend
    D=lambda t: cle(t,[.0,.12,.72,1.02,1.60,1.85],[.02,.07,.66,.80,1.22,1.27],T,Lg)-.10
    def corps_(p,t):
        y=float(cle(t,[.05,.45,1.0,1.4,1.95],[-.030,-.050,.030,.042,.0],T)); o={'y':y}
        if p is None: return o
        g=float(cle(t,[.1,.72,1.02,1.72,2.1],[0,1,.75,-.35,-.1],T)); f=float(cle(t,[.3,1.0,1.45,1.9],[0,1.2,2.2,0],T))
        p.loc('bassin',rot(Z,-7*g)@rot(X,float(cle(t,[.4,1.35,2.1],[3,-4.5,-1],T)))); dos(p,3+2.2*f,5*g,float(cle(t,[.4,1.35,2.1],[-2.5,5,2],T)))
        r=float(cle(t,[.25,.95,1.35,1.95],[0,1,-.4,0],T))      # les bras suivent en retard
        p.pend('g',2,3-6*r,11,8); p.pend('d',1,4+8*r,14+3*r,10); p.doigts('g',5+2*r,1); p.doigts('d',7-2*r,1)
        def apres(p):
            q=net((t-1.95)%T,0,.22)*(1-lisse(.95,1.5,(t-1.95)%T)); p.tete(-3,1.5,-3-7*q)
        o['apres']=apres; return o
    r,tr=marcher(N,T,Lg,pg,pd,D,lambda t:1.165-.02*lisse(1.02,1.35,t%T)*(1-lisse(1.5,1.8,t%T)),corps_)
    ap=[(.86,T-.08,0,0),(1.86,T+.62,1,0),(1.05,1.72,1,1)]
    return dict(poses=r,duree=T,foulee=Lg,boucle=1,appuis=[(a/T,b/T,k,g) for a,b,k,g in ap],fondu=.45,trop=tr,pas=(pg,pd))
def cherche(N=120,T=4.,Lg=.90):
    pg=Pas(T,Lg,1.0,1.15,T+.05,T+.30,.60,.070,4,.04,22,12); pd=Pas(T,Lg,3.0,3.15,T+2.0,T+2.3,1.05,-.095,-10,.03,22,12)
    D=lambda t: cle(t,[.3,1.0,1.9,2.4,3.0,3.8],[.05,.30,.42,.53,.76,.90],T,Lg)-.08
    HX=lambda t: cle(t,[.0,1.25,1.95,3.15,3.75],[.0,.03,.44,.48,.90],T,Lg)       # la main tient, puis glisse
    HZ=lambda t: float(cle(t,[.4,1.6,2.6,3.5],[1.50,1.42,1.36,1.52],T))
    def corps_(p,t):
        y=float(cle(t,[.6,1.6,2.6,3.6],[-.028,.045,.050,-.01],T)); o={'y':y}
        if p is None: return o
        p.loc('bassin',rot(Z,8)@rot(X,-2)); dos(p,4,9,-4); p.pend('d',3,3,16,12); p.doigts('d',9,1)
        b=lambda a,l: np.sin(np.pi*np.clip(((t-a)%T)/l,0,1))**2
        un={}
        for j,d in enumerate(('index','majeur','annulaire','petit')):
            l=b(.25+.17*j,.5)+b(2.15+.17*j,.5); un[d]=(-19-13*l,2+6*l,3+3*l)
        un['pouce']=(-8,0,0); p.doigts('g',0,8+4*b(1.25,.9)+4*b(3.15,.9),un)
        def apres(p):
            w=V(HX(t)-Lg/T*t+.40,.405,HZ(t)); p.main('g',w,V(.55,.13,.83),V(-.25,-1,0),V(-.35,-.10,-1)); p.tete(34,1,-7+3*np.sin(2*np.pi*t/T))
        o['apres']=apres; return o
    r,tr=marcher(N,T,Lg,pg,pd,D,lambda t:1.165,corps_)
    ap=[(1.15,T+.05,0,0),(3.15,T+2.,1,0)]
    return dict(poses=r,duree=T,foulee=Lg,boucle=1,appuis=[(a/T,b/T,k,g) for a,b,k,g in ap],fondu=.6,trop=tr,pas=(pg,pd))
def poursuit(N=48,T=1.16,Lg=2.90):
    d=.42*T; pg=Pas(T,Lg,0,.04,.24,d,.60,.050,2,.13,60,12); pd=Pas(T,Lg,T/2,T/2+.04,T/2+.24,T/2+d,.60+Lg/2,-.055,-3,.13,60,12)
    D=lambda t: Lg/T*t+.018*np.sin(4*np.pi*t/T+.6)
    def corps_(p,t):
        w=2*np.pi*t/T; y=.020*np.sin(w+.35); o={'y':y}
        if p is None: return o
        s=np.cos(w); p.loc('bassin',rot(Z,-15*s)@rot(Y,13)@rot(X,2*np.sin(w+.3))); dos(p,19,19*s,-2*np.sin(w+.3))
        p.pend('g',-1,24-7*np.cos(w-.7),16+3*np.sin(w),10); p.pend('d',-1,28+7*np.cos(w-.7),20-3*np.sin(w),14); p.doigts('g',-3,3); p.doigts('d',0,3)
        p.loc('main.g',rot(Y,-8)); p.loc('main.d',rot(Y,-10))
        o['apres']=lambda p: p.tete(-6,7,-4); return o
    r,tr=marcher(N,T,Lg,pg,pd,D,lambda t:1.02,corps_)
    ap=[(.04,.24,0,0),(T/2+.04,T/2+.24,1,0)]
    return dict(poses=r,duree=T,foulee=Lg,boucle=1,appuis=[(a/T,b/T,k,g) for a,b,k,g in ap],fondu=.35,trop=tr,pas=(pg,pd))
def _saisi():
    x=unit(V(1,-.10,-.02)); y=unit(rot(x,15)@V(.10,1,0)); y=unit(y-x*(x@y)); return np.stack([x,y,np.cross(x,y)],1)@c.TETE.T
VISAGE_SAISI=_saisi()            # le visage lisse face à l'œil, un peu penché
RECUL=.17                       # le corps se tient en arrière de son origine : visage et mains entiers dans l'image à 0,75 m
def saisit(N=36,T=.8):
    r=[]; tr=0
    for i in range(N):
        t=i/(N-1)*T; p=Pose(); e=lisse(.04,.34,t); m=net(t,.04,.34); f=lisse(.42,.8,t)
        p.bassin=V(-.035-RECUL+.02*e,.022*(1-e)-.075*e,1.192-.13*e); p.loc('bassin',rot(X,-2.5*(1-e))@rot(Y,10*e)); dos(p,1+13*e,2*(1-e),3.5*(1-e))
        for k in 'gd': p.pend(k,11,3,11,7); p.doigts(k,4*(1-e)-8*e*(1-f)+22*f,9*e*(1-.5*f)+2)
        p.monter()
        for k,g in (('g',1),('d',-1)):      # du bas vers les deux côtés du visage de qui regarde
            if m>0:
                w0=p.T[indice['main.'+k]].copy(); R0=p.G[indice['main.'+k]]; F0=R0@c.MAIN[k][1]; u=m
                but=V(.29+.05*f,g*(.205-.02*f),1.45+.03*f); pas=w0*(1-u)+but*u+V(.10,g*.10,-.02)*np.sin(np.pi*u)
                a=unit(F0[:,0]*(1-u)+V(.24+.22*f,g*(.06-.16*f),.95-.1*f)*u); n=unit(F0[:,2]*(1-u)+V(-1.+.55*f,g*(.15+.75*f),.30)*u)
                p.main(k,pas,a,n,V(-.35,g*.55,-1)*u+V(-1,g*.2,0)*(1-u))
        p.tete(0,0,-3,vers=VISAGE_SAISI,part=net(t,.04,.34)); tr=max(tr,pieds_debout(p,-RECUL)); r.append(p)
    return dict(poses=r,duree=T,foulee=0,boucle=0,appuis=[(0,1,0,0),(0,1,1,0)],fondu=.10,trop=tr)

# --- ce qui pend : pans de jupe et mèches --------------------------------------------------------
def capsule(p,a,b,r):
    ab=b-a; h=np.clip(((p-a)@ab)/(ab@ab),0,1); q=a+h[:,None]*ab; d=p-q; n=norm(d,axis=1); m=n<r; p[m]=q[m]+d[m]/np.maximum(n[m],1e-6)[:,None]*r; return m
def tendre(pj,J,o,rz):
    """le tissu passe toujours autour des jambes : à chaque hauteur, l'enveloppe des deux"""
    z=pj[:,1:,2]; S=None
    for h,g,k in J:
        q=np.where((z>g[2])[...,None],g+(h-g)*np.clip((z-g[2])/max(h[2]-g[2],.02),0,1)[...,None],k+(g-k)*np.clip((z-k[2])/max(g[2]-k[2],.02),0,1)[...,None])
        s=(q*o[:,None]).sum(2); S=s if S is None else np.maximum(S,s)
    m=S+rz-(pj[:,1:]*o[:,None]).sum(2); pj[:,1:]+=np.maximum(m,0)[...,None]*o[:,None]
def pendre(clip,tours=3,sous=6):
    P_=clip['poses']; N=len(P_); boucle=clip['boucle']; dt=clip['duree']/(N if boucle else N-1); v=clip['foulee']/clip['duree']; 
    nP,nK=c.NP,5; repP=np.array([[c.rayon_jupe(c.ZP[k],a) for k in range(nK)] for a in c.PAN]); lP=norm(np.diff(repP,axis=1),axis=2); lat=norm(repP-np.roll(repP,-1,0),axis=2)
    nM=c.NM; repM=np.array([[P(f'meche{i}.{k}') if k<3 else P(f'meche{i}.2')+V(0,0,-c.LM) for k in range(4)] for i in range(nM)]); lM=c.LM
    ib,it,ip,id_=indice['bassin'],indice['tete'],indice['poitrine'],indice['dos']; Tb,Tt=P('bassin'),P('tete')
    def monde(j,k): return V(v*clip['duree']*k,0,0)+V(v*dt*j,0,0)
    def etat(f): 
        k,j=divmod(f,N) if boucle else (0,min(f,N-1)); q=P_[j]; o=V(v*dt*f if boucle else 0,0,0); return q,o
    ou=np.array([[np.cos(a),np.sin(a),0] for a in c.PAN]); rz=np.array([.082,.082,.076,.068]); pj=mc=None; sortie=[None]*N; total=N*tours if boucle else N; chauffe=0 if boucle else 60
    vj=vm=0; h=dt/sous; 
    for f in range(-chauffe,total):
        q,o=etat(max(f,0)); q0,o0=etat(max(f-1,0)) if f>0 else (q,o)
        for s in range(sous):
            u=(s+1)/sous; mel=lambda i: (q0.T[i]+o0)*(1-u)+(q.T[i]+o)*u
            G=q.G[ib]; # la jupe suit le bassin, la mèche la tête
            yaw=np.arctan2(G[1,0],G[0,0]); Rz=rot(Z,np.degrees(yaw)); cb=mel(ib); veutP=cb+(repP-Tb)@Rz.T; racP=cb+(repP[:,0]-Tb)@G.T
            ct=mel(it); racM=ct+(repM[:,0]-Tt)@q.G[it].T
            if pj is None: pj=veutP.copy(); mc=racM[:,None]+np.arange(4)[None,:,None]*V(0,0,-lM); aj,am=pj.copy(),mc.copy()
            nj=pj+(pj-aj)*np.exp(-h*3.2)+V(0,0,-G9)*h*h; nm=mc+(mc-am)*np.exp(-h*4.5)+V(0,0,-G9)*h*h
            aj,am=pj,mc; pj,mc=nj,nm
            pj+=(veutP-pj)*(1-np.exp(-h*np.array([0,30,16,10,7])))[None,:,None]
            mc+=(racM[:,None]+np.arange(4)[None,:,None]*V(0,0,-lM)-mc)*(1-np.exp(-h*np.array([0,16,9,6])))[None,:,None]      # un cheveu a de la tenue
            J=[(mel(indice['cuisse.'+k]),mel(indice['jambe.'+k]),mel(indice['pied.'+k])) for k in 'gd']; tc=ct+q.G[it]@(c.TETE@V(.03,0,.075)); pa,pb=mel(ip)+V(.03,0,.05),mel(id_)+V(.03,0,0)
            for _ in range(4):
                pj[:,0]=racP
                for k in range(nK-1):
                    d=pj[:,k+1]-pj[:,k]; n=norm(d,axis=1,keepdims=True); e=d*(1-lP[:,k,None]/n); w=1. if k==0 else .5; pj[:,k+1]-=e*w; 
                    if k: pj[:,k]+=e*(1-w)
                nx=np.roll(pj,-1,0); d=nx-pj; n=norm(d,axis=2,keepdims=True); l=lat[:,:,None]; e=np.where(n>l*1.28,d*(1-l*1.28/n),np.where(n<l*.55,d*(1-l*.55/n),0))*.5; e[:,0]=0; pj+=e; pj-=np.roll(e,1,0)
                tendre(pj,J,ou@Rz.T,rz)
                mc[:,0]=racM
                for k in range(3):
                    d=mc[:,k+1]-mc[:,k]; n=norm(d,axis=1,keepdims=True); e=d*(1-lM/n); w=1. if k==0 else .5; mc[:,k+1]-=e*w
                    if k: mc[:,k]+=e*(1-w)
                Q=mc[:,1:].reshape(-1,3); capsule(Q,tc,tc+V(0,0,.001),.075); capsule(Q,pa,pb,.135); mc[:,1:]=Q.reshape(nM,3,3)
            for k in range(nK-1):                       # longueurs exactes
                d=pj[:,k+1]-pj[:,k]; pj[:,k+1]=pj[:,k]+d/norm(d,axis=1,keepdims=True)*lP[:,k,None]
            for k in range(3): d=mc[:,k+1]-mc[:,k]; mc[:,k+1]=mc[:,k]+d/norm(d,axis=1,keepdims=True)*lM
        if f>=0:
            k=f%N; e=(pj-o,mc-o)
            if boucle and f>=N*(tours-1): sortie[k]=e
            elif boucle and f>=N*(tours-2): 
                if k==0: avant=[]
                avant.append(e)
            elif not boucle: sortie[k]=e
    if boucle:                                          # raccord : la fin rejoint le début
        ferme=max(norm(avant[0][0]-sortie[0][0],axis=2).max(),norm(avant[0][1]-sortie[0][1],axis=2).max())
        m=N//3                                          # la fin de l'avant-dernier tour mène exactement à la première image du dernier
        for k in range(N-m,N):
            u=lisse(N-m,N,k+1.); sortie[k]=tuple(sortie[k][z]*(1-u)+avant[k][z]*u for z in (0,1))
        clip['ferme']=ferme
    # points → rotations d'os
    def base(d,l): d=unit(d); l=unit(l-d*(l@d)); return np.stack([d,l,np.cross(d,l)],1)
    def ranger_pans(q,A):
        for i in range(nP):
            for k in range(nK-1):
                j=indice[f'pan{i}.{k}']; dr=repP[i,k+1]-repP[i,k]; lr=repP[(i+1)%nP,k+1]-repP[i-1,k+1]; q.G[j]=base(A[i,k+1]-A[i,k],A[(i+1)%nP,k+1]-A[i-1,k+1])@base(dr,lr).T; q.T[j]=A[i,k]
    def poser(A):
        for q,a in zip(P_,A): ranger_pans(q,a)
        return [(q.G,q.T) for q in P_]
    from ajuster import ajuster
    clip['jupe']=ajuster(poser([s[0] for s in sortie]),boucle)
    for q,(_,B) in zip(P_,sortie):
        for i in range(nM):
            a=q.G[it]
            for k in range(3):
                j=indice[f'meche{i}.{k}']; d=B[i,k+1]-B[i,k]; y=np.arctan2(a[1,0],a[0,0]); l=rot(Z,np.degrees(y))@Y; q.G[j]=base(d,l)@base(V(0,0,-1),Y).T; q.T[j]=B[i,k]
ORDRE=(('Immobile',1,immobile),('Ecoute',2,ecoute),('Marche',3,marche),('Cherche',4,cherche),('Poursuit',5,poursuit),('Saisit',6,saisit))
def un(e):
    nom,al,f=e; k=f(); pendre(k); G=np.array([p.G for p in k['poses']]); T=np.array([p.T for p in k['poses']]); 
    # contrôle : plante posée immobile dans le monde, longueurs
    N=len(G); v=k['foulee']/k['duree']; g=[]
    for a,b,pied,genre in k['appuis']:
        if genre or not k['foulee']: continue
        i=indice['pied.'+'gd'[pied]]; fr=[j for j in range(N) if a<=((j/N)-a)%1+a<=b]; x=[T[j,i]+V(k['foulee']*(((j/N)-a)%1),0,0) for j in fr]; g.append(np.ptp(np.array(x),axis=0).max()*1000)
    return nom,al,G,T,{z:k[z] for z in ('duree','foulee','boucle','appuis','fondu')},dict(glisse_mm=np.round(g,2).tolist(),trop_mm=round(k['trop']*1000,1),jupe_mm=[round(float(x)*1000,1) for x in k['jupe']],ferme_mm=round(k.get('ferme',0)*1000,1),bassin=(round(T[:,1,2].min(),3),round(T[:,1,2].max(),3)))
if __name__=='__main__':
    from multiprocessing import Pool
    import pickle
    with Pool(6) as p: r=p.map(un,ORDRE,chunksize=1)
    for x in r: print(x[0],x[2].shape[0],x[5])
    pickle.dump(r,open('travail/clips.pkl','wb'))
