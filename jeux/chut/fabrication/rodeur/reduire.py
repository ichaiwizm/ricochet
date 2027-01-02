"""blender : réduit les pièces en trois niveaux, ajoute col, boutons et envers, mesure les creux. → travail/pieces.npz"""
import bpy,sys,os,numpy as np,bmesh,types,math
sys.path.insert(0,os.path.dirname(os.path.abspath(__file__)))
sys.modules.setdefault('forme',types.SimpleNamespace(mailler=None))
from mathutils import Vector
from mathutils.bvhtree import BVHTree
import corps as c, patron as p
bpy.ops.wm.read_factory_settings(use_empty=True); S=bpy.context.scene
ch=np.load('travail/chair.npz'); ve=np.load('travail/vetement.npz'); cx=np.load('travail/cheveux.npz')
def maillage(v,t): me=bpy.data.meshes.new('m'); me.from_pydata(np.asarray(v).tolist(),[],np.asarray(t).tolist()); me.update(); return me
def lire(me):
    v=np.empty(len(me.vertices)*3); me.vertices.foreach_get('co',v); me.calc_loop_triangles(); t=np.empty(len(me.loop_triangles)*3,int); me.loop_triangles.foreach_get('vertices',t); return v.reshape(-1,3),t.reshape(-1,3)
def reduire(v,t,n):
    if len(t)<=n: return np.asarray(v),np.asarray(t)
    o=bpy.data.objects.new('o',maillage(v,t)); S.collection.objects.link(o); m=o.modifiers.new('d','DECIMATE'); m.ratio=n/len(t); m.use_collapse_triangulate=True
    r=lire(o.evaluated_get(bpy.context.evaluated_depsgraph_get()).to_mesh()); bpy.data.objects.remove(o); return r
rv,rt=ve['robe/v'],ve['robe/t']; no=np.empty(len(rv)*3); me=maillage(rv,rt); me.vertices.foreach_get('normal',no); no=no.reshape(-1,3)
# le patron tourne-t-il ses faces vers l'extérieur ?
if ((rv-np.array([-.03,0,1.2]))*no*np.array([1,1,0])).sum(1).mean()<0: rt=rt[:,::-1]; no=-no
# col : bande debout, un peu fatiguée, le long de l'encolure
def boucles(t):
    e=np.concatenate([t[:,[0,1]],t[:,[1,2]],t[:,[2,0]]]); k={tuple(x) for x in e}; s={a:b for a,b in k if (b,a) not in k}; r=[]
    while s:
        a,b=s.popitem(); l=[a,b]
        while l[-1] in s: l.append(s.pop(l[-1]))
        r.append(l[:-1] if l[0]==l[-1] else l)
    return r
cols=[]
for b in boucles(rt):
    q=rv[b]
    if np.linalg.norm(q-p.COL,axis=1).mean()<.1 and len(b)>12: cols.append(q)
assert cols,'encolure introuvable'
q=cols[0]; L=np.r_[0,np.cumsum(np.linalg.norm(np.diff(np.r_[q,q[:1]],axis=0),axis=1))]; n=72; u=np.linspace(0,L[-1],n,endpoint=False); q=np.stack([np.interp(u,L,np.r_[q[:,k],q[:1,k]]) for k in range(3)],1)
for _ in range(6): q=(np.roll(q,1,0)+q*2+np.roll(q,-1,0))/4
ce=q.mean(0); dc=p.dc; ra=q-ce; ra-=np.outer(ra@dc,dc); rn=ra/np.linalg.norm(ra,axis=1,keepdims=True); th=np.arange(n)/n*2*np.pi
prof=[(-.006,.0035),(.004,.0050),(.014,.0035),(.024,.0060),(.0265,.0040),(.024,.0015),(.012,-.0008),(-.006,-.0005)]
cv=np.concatenate([q+np.outer(h+.0022*np.sin(5*th+1)*max(0,h)/.02+.0012*np.sin(13*th)*max(0,h)/.02,dc)+rn*(e+.0025*np.sin(4*th)*max(0,h)/.02)[:,None] for h,e in prof]); m=len(prof)
ct=np.array([x for k in range(m-1) for i in range(n) for x in ((k*n+i,k*n+(i+1)%n,(k+1)*n+i),((k+1)*n+i,k*n+(i+1)%n,(k+1)*n+(i+1)%n))])
def dehors(v,t,cen):
    g=np.cross(v[t[:,1]]-v[t[:,0]],v[t[:,2]]-v[t[:,0]]); return t if ((v[t].mean(1)-cen)*g).sum()>0 else t[:,::-1]
ct=dehors(cv,ct,ce)
# patte de boutonnage et boutons, posés sur le devant
arbre=BVHTree.FromPolygons(rv.tolist(),rt.tolist()); devant=lambda y,z:(lambda h:None if h[0] is None else np.array(h[0]))(arbre.ray_cast(Vector((.34,y,z)),Vector((-1,0,0)),.6))
zs=np.linspace(1.765,1.36,56); ys=np.linspace(-.013,.013,5); G=np.array([[(lambda h:h[0] if h is not None else np.nan)(devant(y,z)) for y in np.linspace(-.02,.02,7)] for z in zs]); 
x=np.nanmax(G,axis=1); from numpy import convolve; x=np.convolve(np.pad(x,4,mode='edge'),np.ones(9)/9,'valid'); x=np.maximum(x,np.nanmax(G,axis=1)-.004)
pv=[]; 
for i,z in enumerate(zs):
    for e,y in ((-.014,-.0145),(.0030,-.0135),(.0040,-.0115),(.0034,0),(.0040,.0115),(.0030,.0135),(-.014,.0145)): pv.append((x[i]+e,y+.0015*math.sin(z*31),z))
pv=np.array(pv); k=7; pt=dehors(pv,np.array([a for i in range(len(zs)-1) for j in range(k-1) for a in ((i*k+j,(i+1)*k+j,i*k+j+1),(i*k+j+1,(i+1)*k+j,(i+1)*k+j+1))]),np.array([-.2,0,1.55]))
bv,bt=[],[]
for i,z in enumerate((1.735,1.655,1.575,1.415)):      # le quatrième manque
    j=np.abs(zs-z).argmin(); o=np.array([x[j]+.0045,.0015*math.sin(z*31),z]); a=np.arange(12)/12*2*np.pi; r0=sum(map(len,bv)); anneaux=[(.0066,0),(.0070,.0016),(.0058,.0028),(.0042,.0020)]
    v=np.concatenate([np.stack([0*a+h,r*np.cos(a),r*np.sin(a)],1) for r,h in anneaux]+[np.array([[.0016,0,0]])])@c.rot(c.V(0,1,0),[8,3,-4,14][i]).T+o
    t=[y for e in range(3) for s in range(12) for y in ((e*12+s,e*12+(s+1)%12,(e+1)*12+s),((e+1)*12+s,e*12+(s+1)%12,(e+1)*12+(s+1)%12))]+[(36+s,36+(s+1)%12,48) for s in range(12)]; t=dehors(v,np.array(t),o-np.array([.01,0,0])); bv.append(v); bt.append(t+r0)
bv,bt=np.concatenate(bv),np.concatenate(bt)
# poche plaquée, à droite, déformée d'avoir trop servi
zq=np.linspace(1.10,.935,12); yq=np.linspace(-.155,-.045,10); hq=[]
for i,z in enumerate(zq):
    for j,y in enumerate(yq):
        bo=min(i,11-i,j,9-j); yy=y+.004*np.sin(i*.5)+(-.10-y)*.10*(i/11)**2; zz=z-(.010*np.sin(np.pi*j/9) if i==0 else .012*np.sin(np.pi*j/9)*(i/11)); h=[devant(yy+dy,zz+dzz) for dy in (-.012,0,.012) for dzz in (-.01,.01)]; h=[a[0] for a in h if a is not None]
        hq.append((max(h)+(.0045 if bo>0 else (.0065 if i==0 else -.003))+.007*np.sin(np.pi*j/9)*(1-i/11)**2,yy,zz))
hq=np.array(hq); hx=hq[:,0].reshape(12,10)
for _ in range(2): hx[1:-1,1:-1]=.5*hx[1:-1,1:-1]+.125*(hx[:-2,1:-1]+hx[2:,1:-1]+hx[1:-1,:-2]+hx[1:-1,2:])
hq[:,0]=hx.ravel(); ht=dehors(hq,np.array([a for i in range(11) for j in range(9) for a in ((i*10+j,(i+1)*10+j,i*10+j+1),(i*10+j+1,(i+1)*10+j,(i+1)*10+j+1))]),np.array([-.2,0,1.0]))
NIV={'poche':(9999,60,20),'tete':(12000,4200,900),'bras.g':(7600,3300,800),'bras.d':(7600,3300,800),'jambe.g':(5200,1800,420),'jambe.d':(5200,1800,420),'robe':(21000,7000,1700),'envers':(0,0,0),'col':(9999,500,160),'patte':(9999,300,80),'boutons':(9999,200,0),'cheveux':(1,1,1)}
ENVERS=(.0022,.0035,.007)      # l'envers a les sommets de l'endroit, juste derrière : même forme, mêmes poids, il ne peut pas ressortir
def ouvrir(k):
    """ôte la chair que le vêtement cache toujours, loin derrière chaque ouverture"""
    v,t=ch[k+'/v'],ch[k+'/t']
    if k=='tete': garde=(v-p.COL)@p.dc>-.030
    elif k.startswith('bras'): co,po=c.P('coude.'+k[-1]),c.P('main.'+k[-1]); garde=(v-co)@c.unit(po-co)>.140
    else: garde=v[:,2]<HAUT_JAMBE
    t=t[garde[t].all(1)]; u,i=np.unique(t,return_inverse=True); return v[u],i.reshape(-1,3)
HAUT_JAMBE=.86
SRC={k:ouvrir(k) for k in ('tete','bras.g','bras.d','jambe.g','jambe.d')}
SRC.update(poche=(hq,ht),robe=(rv,rt),col=(cv,ct),patte=(pv,pt),boutons=(bv,bt),cheveux=None)
out={}
import multiprocessing as mp
def creuser(ix):
    A,v,n,H=JEU; r=np.zeros(len(ix))
    for e,q in enumerate(ix):
        nq=n[q]; tt=np.cross(nq,(1,0,0) if abs(nq[0])<.8 else (0,1,0)); tt/=max(np.linalg.norm(tt),1e-9); bb=np.cross(nq,tt); o=Vector(v[q]+nq*.0016); W=H@np.stack([tt,bb,nq]); s=0.
        for h in W:
            d=A.ray_cast(o,Vector(h),.22)[3]
            if d is not None: s+=1-(d/.22)**.6*.75
        r[e]=s/len(H)
    return r
for i in range(3):
    pi={}
    for k,vt in SRC.items():
        if NIV[k][i]==0: continue
        a,b=(cx[f'{i}/v'],cx[f'{i}/t']) if k=='cheveux' else reduire(*vt,NIV[k][i]); pi[k]=(np.asarray(a),np.asarray(b))
        if k=='robe':
            me=maillage(*pi[k]); n=np.empty(len(pi[k][0])*3); me.vertices.foreach_get('normal',n); pi['envers']=(pi[k][0]-n.reshape(-1,3)*ENVERS[i],pi[k][1][:,::-1])
    V_=np.concatenate([x[0] for x in pi.values()]); base=np.cumsum([0]+[len(x[0]) for x in pi.values()]); T_=np.concatenate([x[1]+b for x,b in zip(pi.values(),base)])
    A=BVHTree.FromPolygons(V_.tolist(),T_.tolist()); r=np.random.default_rng(3); g=(1+5**.5)/2; R=64; j=np.arange(R); z=np.sqrt((j+.5)/R); a=2*np.pi*j/g
    H=np.stack([np.sqrt(1-z*z)*np.cos(a),np.sqrt(1-z*z)*np.sin(a),z],1)
    for k,(v,t) in pi.items():
        me=maillage(v,t); n=np.empty(len(v)*3); me.vertices.foreach_get('normal',n); n=n.reshape(-1,3); JEU=(A,v,n,H[::1 if i==0 else 2])
        with mp.get_context('fork').Pool(8) as po: cr=np.concatenate(po.map(creuser,np.array_split(np.arange(len(v)),32)))
        out[f'{i}/{k}/v'],out[f'{i}/{k}/t'],out[f'{i}/{k}/n'],out[f'{i}/{k}/creux']=v,t,n,cr
    print('niveau',i,{k:len(x[1]) for k,x in pi.items()},'total',len(T_),flush=True)
np.savez('travail/pieces.npz',**out)
