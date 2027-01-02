"""Disposition des données selon Encre.h. Lecture par mémoire projetée, sans reconstruire de maillage."""
import hashlib
import json
from pathlib import Path
import numpy as np

U, F, V = '<u4', '<f4', ('<f4', 4)
SOMMET = np.dtype([('p', F, 3), ('n', U), ('c', 'u1', 4), ('e', 'u1', 4)])
POSE = np.dtype([('base', V), ('c', F), ('s', F), ('numero', U), ('flaque', U)])
BLOC = np.dtype([('centre', V), ('demi', V), ('objet', U), ('premierePose', U),
                 ('poses', U), ('type', U), ('premier', U, 3), ('nombre', U, 3), ('ecart', F, 2)])
OBJET = np.dtype([('cle', 'S80'), ('nom', 'S80'), ('premierSommet', U), ('sommets', U),
                  ('premierePose', U), ('poses', U)])
PLAGE = np.dtype([('octet', '<u8'), ('nombre', U), ('pas', U)])
CARTES = np.dtype([('terrain', V), ('ombre', V), ('altitude', V), ('chutes', V, 3)])
SECTIONS = {k:np.dtype(t) for k,t in [
    ('sommets', SOMMET), ('indices', U), ('poses', POSE), ('blocs', BLOC), ('traits', (F,8)),
    ('obstacles', (F,8)), ('lampes', V), ('gouttes', (F,8)), ('sol', F), ('dessus',F),
    ('matieres','u1'), ('ombre','<u2'), ('vapeurs', V), ('objets', OBJET), ('aretes', (F,8)),
    ('relief','<u2')]}
ENTETE = np.dtype([('signature','S8'),('version',U),('entete',U),('longueur','<u8'),
                   ('cote',U),('coteOmbre',U),('cartes',CARTES)] +
                  [(k,PLAGE) for k in SECTIONS] +
                  [('bas',V),('haut',V),('triangles','<u8',3),('traitsPoses','<u8'),
                   ('empreinte','u1',32),('x0',F),('y0',F),('pas',F),('cotePluie',U),('reserve','u1',16)])
AJOUTS={k:np.dtype(t) for k,t in [
    ('animations',(U,4)), ('mouvements',(F,12)), ('points',V), ('effets',(U,4)),
    ('faisceaux',(F,8)), ('lumieres',(F,20)), ('atlas',('u1',4))]}
COMPLEMENT=np.dtype([('ambiance',U),('largeurAtlas',U),('hauteurAtlas',U),('cycle',U),
                      ('soleil',V),('depart',V)] + [(k,PLAGE) for k in AJOUTS] +
                     [('limites',V),('flottaison',PLAGE),('reserve','u1',64)])
assert COMPLEMENT.itemsize==256 and COMPLEMENT.fields['animations'][1]==48
assert ENTETE.itemsize == 512 and BLOC.itemsize == 80 and SOMMET.itemsize == 24
assert ENTETE.fields['bas'][1] == 384 and ENTETE.fields['sommets'][1] == 128


def verifier(test, explication):
    if not test:
        raise ValueError(f'Monde incohérent — {explication}')


def empreinte(fichier):
    """Le corps et les champs utiles de l'en-tête, empreinte mise à zéro."""
    with open(fichier,'rb') as f:
        debut = bytearray(f.read(512))
        debut[448:480] = bytes(32)
        h = hashlib.sha256(debut)
        while morceau := f.read(1024**2):
            h.update(morceau)
        return h.digest()


def depaqueter(n):
    v = np.stack([((n>>k)&1023).astype('i4') for k in (0,10,20)], axis=1)
    return (((v+512)%1024-512)/np.float32(511.)).astype('f4')


class Monde:
    """Vues sur les sections. Les indices sont globaux et comptent des sommets."""
    def __init__(self, fichier):
        self.fichier = Path(fichier)
        taille = self.fichier.stat().st_size
        verifier(taille>=512,'en-tête tronqué')
        self.memoire = np.memmap(self.fichier, mode='r', dtype='u1')
        h = self.entete = self.memoire[:512].view(ENTETE)[0]
        verifier(h['signature']==b'JPVILLE' and (int(h['version']),int(h['entete'])) in ((1,512),(2,768)) and taille>=h['entete'], 'signature ou version')
        verifier(h['longueur']==taille, 'longueur du fichier')
        verifier(0<h['cote']<=8192 and 0<h['coteOmbre']<=8192, 'taille des cartes')
        fin=int(h['entete'])
        self.suite=(self.memoire[512:768].view(COMPLEMENT)[0] if h['version']==2 else np.zeros(1,COMPLEMENT)[0])
        for cle,type_ in {**SECTIONS,**AJOUTS}.items():
            if cle in AJOUTS and h['version']==1:
                setattr(self,cle,np.empty(0,dtype=type_))
                continue
            debut, n, pas = map(int,(h if cle in SECTIONS else self.suite)[cle])
            verifier(pas==type_.itemsize and debut>=fin and debut%256==0 and debut+n*pas<=taille, cle)
            fin = debut+n*pas
            val = np.ndarray(n,dtype=type_,buffer=self.memoire,offset=debut)
            if cle in ('sol','dessus','matieres','relief','ombre'):
                cote=int(h['coteOmbre' if cle=='ombre' else 'cotePluie' if cle in ('matieres','relief') else 'cote'])
                verifier(n==cote*cote, f'dimensions de {cle}')
                val = val.reshape(cote,cote)
            setattr(self,cle,val)
        self.flottaison=None
        if self.suite['flottaison']['nombre']:
            debut,n,pas=map(int,self.suite['flottaison'])
            verifier(pas==1 and debut>=fin and debut%256==0 and n<=2**20 and debut+n==taille,'plage de flottaison')
            self.flottaison=json.loads(self.memoire[debut:].tobytes())
            fin=debut+n
        verifier(fin==taille,'octets après la dernière plage')

    def controler(self):
        h = self.entete
        verifier(empreinte(self.fichier)==bytes(h['empreinte']),'empreinte des données')
        verifier(len(self.objets) and len(self.poses) and len(self.blocs), 'monde vide')
        for cle in ('traits','obstacles','lampes','gouttes','vapeurs','sol','dessus','relief','mouvements','points','faisceaux','lumieres'):
            verifier(np.isfinite(getattr(self,cle)).all(), f'valeur non finie dans {cle}')
        largeurs=self.traits[:,3]
        verifier(((largeurs>0)&(largeurs<.2)).all(),'largeur de trait hors de ]0, 0,2[ m')
        verifier((self.poses['base'][:,3]>0).all() and np.isfinite(self.poses['base']).all(),'échelle ou position')
        verifier(np.max(abs(self.poses['c']**2+self.poses['s']**2-1.))<1e-5,'rotation de pose')
        verifier(not len(self.gouttes) or (self.gouttes[:,2]>=self.gouttes[:,6]).all(),'goutte ascendante')
        verifier(np.max(self.matieres)<=13,'matière du toit')
        v=self.suite
        verifier(v['ambiance']<=3 and len(self.lumieres)==v['cycle'],'cycle')
        verifier(len(self.atlas)==int(v['largeurAtlas'])*int(v['hauteurAtlas']),'dimensions de l’atlas')
        if v['ambiance']==3: verifier(len(self.atlas)>0 and v['cycle']>0,'ciel incomplet')
        animees=set()
        for i,a in enumerate(self.animations):
            debut,n,pose,_=map(int,a)
            verifier(n>0 and debut+n<=len(self.mouvements) and pose<len(self.poses) and pose not in animees,f'animation {i}')
            animees.add(pose)
        if self.flottaison is not None:
            regle=self.flottaison
            pose=regle['pose']
            verifier(type(pose) is int and pose in animees, 'pose flottante absente')
            mouvement = next(a for a in self.animations if a[2] == pose)
            verifier(mouvement[1] == 1 and self.mouvements[int(mouvement[0]), 0] == 3,
                     'la pose du voilier doit pouvoir flotter')
            verifier(3 <= len(regle['couples']) <= 256, 'coque sans profil')
            couples=np.asarray(regle['couples'])
            verifier(couples.shape == (len(couples),5) and (np.diff(couples[:,0])>0).all()
                     and (couples[:,1]>=0).all() and (couples[:,3]>=couples[:,1]).all()
                     and (couples[:,4]>np.maximum(0,couples[:,2])).all(), 'sections de la coque')
            if regle.get('profil'):
                profil=np.asarray(regle['profil'])
                verifier(profil.shape==(len(profil),2) and len(profil)<=128 and
                         (profil[0]==0).all() and (profil>=0).all() and (profil.max(axis=0)==1).all()
                         and (np.diff(profil[:,0])>=0).all(), 'profil du bordé')
            for nom in ('limites','quais'):
                cadres=np.atleast_2d(regle[nom])
                if nom=='quais' and not cadres.size: continue
                verifier(cadres.shape[1]==4 and len(cadres)<=1024 and (cadres[:,0]<cadres[:,1]).all()
                         and (cadres[:,2]<cadres[:,3]).all(), 'rectangle du bassin')
            cale=regle.get('cale',[])
            if cale:
                abscisses=np.asarray([c['x'] for c in cale])
                verifier(2<=len(cale)<=256 and np.isfinite(abscisses).all() and (np.diff(abscisses)>0).all()
                         and abscisses[0]>=couples[0,0]-.001 and abscisses[-1]<=couples[-1,0]+.001
                         and np.isfinite(regle['plancher']) and regle['plancher']>=0, 'fond de cale')
                for c in cale:
                    p=np.asarray(c['paroi'])
                    verifier(2<=len(p)<=128 and p.shape==(len(p),2) and np.isfinite(p).all()
                             and (np.diff(p,axis=0)<=0).all() and p[-1,0]==0
                             and p[-1,1]+regle['plancher']<p[0,1], 'coupe transversale du plancher')
            if regle.get('dalots'):
                dalots=np.asarray(regle['dalots'])
                ok=bool(cale) and len(dalots)<=32 and dalots.shape==(len(dalots),2,3) and np.isfinite(dalots).all()
                verifier(ok and (dalots[:,:,0]>=cale[0]['x']).all() and (dalots[:,:,0]<=cale[-1]['x']).all()
                         and len(regle['ouverture'])==2 and all(np.isfinite(v) and v>0 for v in regle['ouverture']),
                         'entrées ou sorties des dalots')
            clapets,flotteurs=regle.get('clapets',[]),regle.get('flotteurs',[])
            verifier(not clapets or len(clapets)==len(regle['dalots']), 'un clapet par dalot')
            verifier(len(flotteurs)<=32, 'trop de flotteurs')
            pieces={pose}
            for p in clapets+flotteurs:
                k=p['pose']
                verifier(type(k) is int and k in animees-pieces and
                         all(np.array_equal(self.poses[k][champ],self.poses[pose][champ]) for champ in ('base','c','s')),
                         'les accessoires flottants doivent partager le repère du bateau')
                pieces.add(k)
                verifier(len(p['pivot'])==len(p['axe'])==3 and np.isfinite(p['pivot']).all()
                         and abs(np.linalg.norm(p['axe'])-1)<1e-5, 'axe de suspension')
            for p in flotteurs:
                centres=np.asarray(p['centres'])
                verifier(1<=len(centres)<=128 and centres.shape==(len(centres),3) and np.isfinite(centres).all()
                         and 0<p['butee']<=np.pi and 0<p['rayon'] and 0<p['densite'], 'sections du flotteur')
            fond=regle['fond']
            nx,ny=fond['taille']
            verifier(type(nx) is int and type(ny) is int and nx>=2 and ny>=2 and fond['pas']>0
                     and np.isfinite(fond['pas']) and len(fond['origine'])==2 and np.isfinite(fond['origine']).all()
                     and len(fond['hauteurs'])==nx*ny,'relief navigable')
            for nom in ('couples','profil','limites','quais'):
                verifier(np.isfinite(regle.get(nom,[])).all(), f'valeurs de flottaison — {nom}')
            verifier(np.isfinite(fond['hauteurs']).all(), 'altitudes de la grève')
        for i,g in enumerate(self.mouvements):
            verifier(g[0] in (1,2,3,4,5),f'mouvement {i}')
            if g[0]==5:
                verifier(g[4]>=0 and g[5]>=2 and g[4]+g[5]<=len(self.points),f'trajet {i}')
        ensembles=[self.lampes,self.vapeurs,self.gouttes,self.faisceaux]
        for i,a in enumerate(self.effets):
            rang,typ,debut,n=map(int,a)
            verifier(rang<len(self.animations) and typ<4 and n>0 and debut+n<=len(ensembles[typ]),f'effet {i}')
        if len(self.faisceaux):
            verifier((self.faisceaux[:,3]>0).all() and (self.faisceaux[:,7]>0).all() and
                     (abs(np.linalg.norm(self.faisceaux[:,4:7],axis=1)-1)<1.e-4).all(),'direction du faisceau')
        verifier(abs(h['pas']-.1)<1.e-6 and np.isfinite(h['cartes']['altitude']).all(),'carte de marche')
        compte = np.zeros(3,'u8')
        traits = 0
        for k,o in enumerate(self.objets):
            a, n = int(o['premierSommet']), int(o['sommets'])
            i, m = int(o['premierePose']), int(o['poses'])
            verifier(n>0 and a+n<=len(self.sommets) and i+m<=len(self.poses),f'étendue objet {k}')
            verifier(np.isfinite(self.sommets['p'][a:a+n]).all(),f'sommets objet {k}')
        for k,b in enumerate(self.blocs):
            verifier(int(b['objet'])<len(self.objets) and b['type']<=(5 if h['version']==2 else 3),f'type de bloc {k}')
            obj=self.objets[b['objet']]
            i,j=int(b['premierePose']),int(obj['premierePose'])
            verifier(b['poses']==1 or all(p not in animees for p in range(i,i+int(b['poses']))),f'bloc mobile groupé {k}')
            verifier(i>=j and i+int(b['poses'])<=j+int(obj['poses']), f'poses du bloc {k}')
            verifier((b['demi']>=0.).all() and np.isfinite(b['centre']).all(),f'boîte du bloc {k}')
            verifier(0<b['ecart'][0]<=b['ecart'][1],f'niveaux du bloc {k}')
            a,n=int(obj['premierSommet']),int(obj['sommets'])
            for niv in range(3):
                debut, quantite = int(b['premier'][niv]), int(b['nombre'][niv])
                if b['type']==3:
                    verifier(debut+quantite<=len(self.traits),f'traits de {k}')
                    if not niv:
                        traits+=quantite*int(b['poses'])
                else:
                    verifier(debut+quantite<=len(self.indices) and quantite%3==0,f'indices du bloc {k}')
                    if quantite:
                        idx=self.indices[debut:debut+quantite]
                        verifier(idx.min()>=a and idx.max()<a+n,f'indice de sommet du bloc {k}')
                    compte[niv] += quantite//3 * int(b['poses'])
        verifier(np.array_equal(compte,h['triangles']) and traits==h['traitsPoses'],'décompte des formes')
        return self

    def bilan(self):
        h=self.entete
        return dict(fichier=str(self.fichier),version=int(h['version']),ambiance=int(self.suite['ambiance']),
                    animations=len(self.animations),mouvements=len(self.mouvements),effets=len(self.effets),
                    faisceaux=len(self.faisceaux),cycle=int(self.suite['cycle']),octets=int(h['longueur']),objets=len(self.objets),
                    poses=len(self.poses),blocs=len(self.blocs),sommets=len(self.sommets),
                    triangles=h['triangles'].tolist(),traits=int(h['traitsPoses']),
                    lumieres=len(self.lampes),aretes=len(self.aretes),gouttes=len(self.gouttes),
                    obstacles=len(self.obstacles),vapeurs=len(self.vapeurs),cote=int(h['cote']),
                    coteOmbre=int(h['coteOmbre']),empreinte=bytes(h['empreinte']).hex())
