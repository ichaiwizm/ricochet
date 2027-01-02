"""Chemise de nuit : patron, tombé calculé par Blender sur le corps, encolure et boutons.
blender -b --python-exit-code 1 -P vetement.py -- [images] → travail/vetement.npz"""
import bpy,sys,os,numpy as np,time
sys.path.insert(0,os.path.dirname(os.path.abspath(__file__)))
from mathutils import Vector
from mathutils.bvhtree import BVHTree
a=sys.argv[sys.argv.index('--')+1:] if '--' in sys.argv else []; N=int(a[0]) if a else 110
g=np.load('travail/patron.npz'); b=np.load('travail/chair.npz')
bpy.ops.wm.read_factory_settings(use_empty=True); S=bpy.context.scene
def objet(n,v,t):
    me=bpy.data.meshes.new(n); me.from_pydata(v.tolist(),[],t.tolist()); me.update(); o=bpy.data.objects.new(n,me); S.collection.objects.link(o); return o
corps=objet('corps',b['buste/v'],b['buste/t'])
m=corps.modifiers.new('c','COLLISION'); corps.collision.thickness_outer=.006; corps.collision.cloth_friction=12; corps.collision.damping=.6
rob=objet('robe',g['v'],g['f'])
rob.shape_key_add(name='Basis'); k=rob.shape_key_add(name='large'); k.data.foreach_set('co',g['large'].ravel()); k.value=0
vg=rob.vertex_groups.new(name='tenu')
for i,w in enumerate(g['tenu']):
    if w>0: vg.add([i],float(w),'REPLACE')
m=rob.modifiers.new('tissu','CLOTH'); c=m.settings
c.quality=6; c.mass=.22; c.air_damping=1.6; c.tension_stiffness=22; c.compression_stiffness=22; c.shear_stiffness=6; c.bending_stiffness=.10; c.tension_damping=8; c.compression_damping=8; c.shear_damping=5; c.bending_damping=.6
c.vertex_group_mass='tenu'; c.pin_stiffness=5; c.rest_shape_key=k
q=m.collision_settings; q.collision_quality=2; q.distance_min=.004; q.use_self_collision=True; q.self_distance_min=.0045; q.self_friction=6
m.point_cache.frame_end=N; S.frame_end=N
t=time.time()
for i in range(1,N+1):
    S.frame_set(i)
    if i%10==0: print('image',i,round(time.time()-t),flush=True)
e=rob.evaluated_get(bpy.context.evaluated_depsgraph_get()).to_mesh()
v=np.empty(len(e.vertices)*3); e.vertices.foreach_get('co',v); v=v.reshape(-1,3)
# lissage léger : ôte le grain du calcul, garde les plis
E=np.empty(len(e.edges)*2,int); e.edges.foreach_get('vertices',E); E=E.reshape(-1,2); deg=np.bincount(E.ravel(),minlength=len(v))[:,None]
for pas in (.45,-.47,.45,-.47):
    s=np.zeros_like(v); np.add.at(s,E[:,0],v[E[:,1]]); np.add.at(s,E[:,1],v[E[:,0]]); v=v+pas*(s/deg-v)
f=[tuple(p.vertices) for p in e.polygons]; tri=np.array([t for p in f for t in ((p[0],p[1],p[2]),(p[0],p[2],p[3])) ] if len(f[0])==4 else f)
np.savez('travail/vetement.npz',**{'robe/v':v,'robe/t':tri,'robe/q':np.array(f)})
print('robe',len(v),len(tri),v.min(0),v.max(0))
