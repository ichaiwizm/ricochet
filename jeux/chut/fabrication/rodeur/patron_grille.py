"""blender : maille régulière du patron, bords nets, largeur en plus. → travail/patron.npz"""
import bpy,sys,os,numpy as np,bmesh
sys.path.insert(0,os.path.dirname(os.path.abspath(__file__)))
import types
d=np.load('travail/patron_brut.npz'); v,t=d['v'],d['t']
bpy.ops.wm.read_factory_settings(use_empty=True)
me=bpy.data.meshes.new('p'); me.from_pydata(v.tolist(),[],t.tolist()); me.update()
bm=bmesh.new(); bm.from_mesh(me)
L=.0125
for tour in range(6):      # remaillage isotrope : couper les longues arêtes, fondre les courtes, relâcher
    bmesh.ops.subdivide_edges(bm,edges=[e for e in bm.edges if e.calc_length()>L*1.35],cuts=1,use_grid_fill=False); bmesh.ops.triangulate(bm,faces=[f for f in bm.faces if len(f.verts)>3])
    court=[e for e in bm.edges if e.calc_length()<L*.72 and not any(x.is_boundary for x in e.verts)]
    pris=set(); choisi=[]
    for e in court:
        if not any(x in pris for x in e.verts): choisi.append(e); [pris.update(w for ed in x.link_edges for w in ed.verts) for x in e.verts]
    bmesh.ops.collapse(bm,edges=choisi); bmesh.ops.dissolve_degenerate(bm,dist=1e-5,edges=bm.edges[:]); bmesh.ops.triangulate(bm,faces=[f for f in bm.faces if len(f.verts)>3])
    bmesh.ops.beautify_fill(bm,faces=bm.faces[:],edges=[e for e in bm.edges if e.is_manifold])
    for _ in range(3): bmesh.ops.smooth_vert(bm,verts=[x for x in bm.verts if not x.is_boundary],factor=.5,use_axis_x=True,use_axis_y=True,use_axis_z=True)
bmesh.ops.holes_fill(bm,edges=[e for e in bm.edges if e.is_boundary],sides=7); bmesh.ops.triangulate(bm,faces=[f for f in bm.faces if len(f.verts)>3]); bm.verts.index_update(); bm.normal_update()
v=np.array([x.co for x in bm.verts]); f=np.array([[x.index for x in y.verts] for y in bm.faces]); bord=np.array([x.is_boundary for x in bm.verts])
# largeur en plus, à l'horizontale autour du corps, et autour du bras pour les manches
sys.modules.setdefault('forme',types.SimpleNamespace(mailler=None))
import corps as c, patron as p
gx=np.interp(v[:,2],[.4,.9,1.2,1.45,1.62,1.74,1.80],[1.92,1.78,1.62,1.52,1.38,1.08,1.0])
xc=np.interp(v[:,2],p.Z,p.XC); g=v.copy(); g[:,0]=xc+(v[:,0]-xc)*gx; g[:,1]=v[:,1]*gx
large=g.copy()
for s in 'gd':
    e,co,fi,_=p.manche(s); w=(co-e)/np.linalg.norm(co-e); u=(v-e)@w; ax=e+u[:,None]*w
    w2=(fi-co)/np.linalg.norm(fi-co); u2=(v-co)@w2; bas=u>np.linalg.norm(co-e); ax[bas]=(co+u2[:,None]*w2)[bas]
    r=np.linalg.norm(v-ax,axis=1); k=np.clip((.115-r)/.03,0,1)*np.clip((u-.05)/.08,0,1)
    large=large*(1-k[:,None])+(ax+(v-ax)*1.28)*k[:,None]
# amorce des plis : serrés sous l'empiècement, de plus en plus larges vers l'ourlet, jamais réguliers
th=np.arctan2(v[:,1]/1.15,v[:,0]-xc); br=np.abs(v[:,1])-np.interp(v[:,2],p.Z,p.AY)
A=np.interp(v[:,2],[.45,.9,1.25,1.5,1.70,1.76],[.017,.014,.009,.006,.003,0])*np.clip(1-br/.03,0,1)
on=np.cos(17*th+1.3*np.sin(2*th+.6)+.9*np.sin(5*th)+1.1*np.sin(3.1*v[:,2]+2*th))*(.72+.28*np.sin(3*th+1.)); r=np.stack([np.cos(th),np.sin(th),0*th],1); v=v+r*(A*(on+.35))[:,None]
dcol=np.abs((v-p.COL)@p.dc)*(np.linalg.norm(v-p.COL,axis=1)<.1)+9*(np.linalg.norm(v-p.COL,axis=1)>=.1)
tenu=np.clip((.055-dcol)/.03,0,1)
np.savez('travail/patron.npz',v=v,f=f,large=large,tenu=tenu,bord=bord); print('patron',len(v),len(f),bord.sum(),(tenu>0).sum())
