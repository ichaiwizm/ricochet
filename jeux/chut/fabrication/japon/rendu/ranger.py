#!/usr/bin/env python3
"""Ranger les formes, les mouvements, les cartes et le ciel d’un monde de Ricochet."""
import os, sys, tempfile, subprocess, ctypes as ct, argparse, json, math
sys.dont_write_bytecode=True
os.environ['OPENBLAS_NUM_THREADS']='1'
import numpy as np
from pathlib import Path
from plans import RACINE, monde_du_montage, promenades

ICI=Path(__file__).resolve().parent

def arguments():
    # Résoudre et valider le plan avant que scene l’importe. Traiter toutes les
    # options ici évite de confondre le chemin de sortie avec celui du montage.
    mondes = promenades()
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--monde', choices=mondes, help='plan à employer pour une copie des lots')
    parser.add_argument('source', nargs='?', type=Path)
    parser.add_argument('-o','--sortie',type=Path,default=ICI/'.atelier/monde.bin')
    parser.add_argument('--compact',action='store_true',help='enveloppe zlib pour le transport et la distribution')
    parser.add_argument('--verifier',action='store_true')
    parser.add_argument('--complet',action='store_true',help='contrôler le montage des lots et le plafond du monde entier')
    a = parser.parse_args()
    if a.monde:
        os.environ['JAPON'] = str(RACINE / a.monde)
    elif 'JAPON' not in os.environ:
        nom = monde_du_montage(a.source) if a.source else None
        if not mondes:
            parser.error('Aucune promenade déclarée.')
        os.environ['JAPON'] = str(RACINE / (nom or next(iter(mondes))))
    if a.source is None:
        a.source = Path(os.environ['JAPON']) / 'reuni'
    return a


if __name__ == '__main__':
    demande = arguments()

from bibliotheque import cle_forme, objets
from scene import JAPON, plan, lire, placer, coins, ruisseler, ORIGINE, fenetres
from ambiances import choisir,COMETE,PLUIE
from mouvements import commandes,etendue
from monde import COMPLEMENT, AJOUTS
AIR=choisir(plan)
from monde import ENTETE, SECTIONS, SOMMET, POSE, BLOC, Monde, empreinte, verifier

VIDE=-1e9

def compiler(d):
    so=d/'cartes.so'
    subprocess.run(['c++','-std=c++17','-O3','-fPIC','-shared',str(ICI/'cartes.cpp'),
                    str(ICI/'../../humains/tiers/simplifier.cpp'),'-o',str(so)],check=True)
    lib=ct.CDLL(str(so))
    lib.jpTeintes.restype=lib.jpDessus.restype=lib.jpCartes.restype=None
    return lib

def adresse(a):
    assert a.flags.c_contiguous
    return ct.c_void_p(np.asarray(a).ctypes.data)

def texte(nom):
    return nom.encode()[:79].decode(errors='ignore').encode()

def couper(points):
    if len(points)<9000 or np.ptp(points,axis=0).max()<6:
        yield slice(None)
        return
    cases=np.floor(points/6).astype('i4')
    k=cases[:,0]+cases[:,1]*512+cases[:,2]*262144
    ordre=np.argsort(k,kind='stable')
    yield from np.split(ordre,np.nonzero(np.diff(k[ordre]))[0]+1)

def obstacle(b,pose):
    a,c,y,d,z,h=b
    p=placer([(a+c)/2,(y+d)/2,(z+h)/2],pose)
    r=math.radians(pose[3])
    s=pose[4]/2
    return [*p,abs(c-a)*s,math.cos(r),math.sin(r),abs(d-y)*s,abs(h-z)*s]

def ajuster_lisiere(f,poses):
    """Retrait demandé au montage à la rencontre des murs est et nord."""
    if poses!=[ORIGINE]: return
    p,e,ids=f['position'],f['encre'],f['indices']
    joint=plan.TERRASSES['milieu_nord'][2]
    morceau=((e[:,0]==1)&(e[:,3]==128)&(p[:,0]>plan.DEMI-.3)&
             (p[:,1]>joint-.6)&(p[:,1]<joint+.1))
    # Ne déplacer que la racine isolée de cette jonction dans la livraison
    # d'origine. Une lisière redessinée conserve ses propres coordonnées.
    if morceau.sum()!=35 or len(f['traits']) or p[morceau,0].max()<=plan.DEMI: return
    if np.any(morceau[ids].any(1)!=morceau[ids].all(1)): return
    p[morceau,0]-=p[morceau,0].max()-plan.DEMI+.012

def marche(obstacles,n,pas):
    axe=(np.arange(n)+.5)*pas-plan.DEMI
    valeurs=axe.tolist()
    sol=np.array([[plan.sol(x,y) for x in valeurs] for y in valeurs],'f4')
    sol[np.isnan(sol)]=VIDE
    y,x=np.ogrid[:n,:n]
    maisons=dict(plan.MAISONS)
    if getattr(plan,'SANCTUAIRE',None) and plan.SANCTUAIRE not in maisons.values(): maisons['sanctuaire']=plan.SANCTUAIRE
    for cle,(a,b,c,d,z,_) in maisons.items():
        if cle in ('phare','observatoire'):
            sol[((axe[x]-(a+b)*.5)**2+(axe[y]-(c+d)*.5)**2)<=((b-a)*.5)**2]=VIDE
        else:
            sol[(axe[x]>=a)&(axe[x]<=b)&(axe[y]>=c)&(axe[y]<=d)]=VIDE
    for a,b,z,l,c,s,w,h in obstacles:
        r=l+w+.1
        i,j,k,m=np.searchsorted(axe,[a-r,a+r,b-r,b+r])
        dx,dy=axe[None,i:j]-a,axe[k:m,None]-b
        v=sol[k:m,i:j]
        v[(abs(dx*c+dy*s)<=l)&(abs(dy*c-dx*s)<=w)&(v+1.95>z-h)&(v+.03<z+h)]=VIDE
    return sol

class Portee:
    """Distance minimale à un œil de promeneur, sur tout le sol utilisable."""
    pas=.20
    def __init__(self,sol,dessous,dessus):
        from scipy.ndimage import distance_transform_edt
        # Un léger retrait des murs, inférieur au rayon du corps, suffit ici.
        # Inclure même les rues non reliées à celle du départ.
        libre=sol>VIDE
        for direction in (0,1):
            for cote in (-1,1):
                libre&=abs(np.roll(sol,cote,direction)-sol)<=.36
        y,x=np.where(libre)
        yeux=np.column_stack(((x+.5)*.1-plan.DEMI,(y+.5)*.1-plan.DEMI,sol[y,x]+plan.OEIL))
        self.base=np.float32([-plan.DEMI,-plan.DEMI,dessous])
        self.fin=np.int32(np.ceil((np.float32([plan.DEMI,plan.DEMI,dessus])-self.base)/self.pas))
        vide=np.ones(tuple(self.fin+1),bool)
        vide[self.cases(yeux)]=False
        # La demi-diagonale de chaque case est retirée deux fois pour tenir
        # compte de l'arrondi du sommet et de l'œil, puis la marge de marche.
        self.distances=distance_transform_edt(vide).astype('f4')*self.pas-np.float32(self.pas*math.sqrt(3)+.09)
    def cases(self,p):
        return tuple(np.clip(np.rint((p-self.base)/self.pas).astype('i4'),0,self.fin).T)
    def au_plus_pres(self,p,poses):
        d=np.full(len(p),np.inf,'f4')
        for pose in poses:
            np.minimum(d,self.distances[self.cases(placer(p,pose))],out=d)
        return d


def simplifier(lib,ids,p,attr,etendue,cible,limite,retirer=False,verrou=None):
    if len(ids)<16: return ids
    tampon=np.empty_like(ids)
    erreur=ct.c_float()
    taille=lib.jpAlleger(adresse(tampon),adresse(ids),len(ids),adresse(p),len(p),adresse(attr),
                         ct.c_float(etendue),ct.c_float(cible),ct.c_float(limite),int(retirer),
                         adresse(verrou) if verrou is not None else None,ct.byref(erreur))
    verifier(0<=taille<=len(ids) and erreur.value<=limite+.00001,'simplification hors tolérance')
    return tampon[:taille] if taille<len(ids) else ids

def relief(liste):
    # Les limites verticales des objets et du plan servent aux deux cartes.
    bas,haut=plan.Z_DESSOUS,max(z[-1] for z in plan.TERRASSES.values())
    total=0
    for forme in liste:
        fichier,fiche = forme.fichier,forme.fiche
        with np.load(fichier,allow_pickle=False) as archive:
            total+=len(archive['indices'])*len(fiche.get('poses',[ORIGINE]))
            if fichier.parent.name=='ciel': continue
            z=archive['position'][:,2]
        a,b=float(z.min()),float(z.max())
        for pose in fiche.get('poses',[ORIGINE]):
            bas=min(bas,pose[2]+pose[4]*a)
            haut=max(haut,pose[2]+pose[4]*b)
        for g in fiche.get('mouvements',[]):
            if g.get('type')=='trajet':
                bas=min(bas,min(p[2] for p in g['points'])+a)
                haut=max(haut,max(p[2] for p in g['points'])+b)
    return math.floor(bas)-1,math.ceil(haut)+2,total

def eclairage(source,complement,tables):
    if AIR!=COMETE: return
    from PIL import Image
    from cycle import table, LOT
    dossier=Path(source)/'ciel'
    if not (dossier/'lumieres.json').exists(): dossier=LOT
    tables['lumieres']=table(dossier,int(plan.CYCLE))
    complement['cycle']=len(tables['lumieres'])
    with Image.open(dossier/'atlas.png') as im:
        complement['largeurAtlas'],complement['hauteurAtlas']=im.size
        tables['atlas']=np.array(im.convert('RGBA'),dtype='u1')

def emetteurs(tables,fiche,pose,anim):
    def joindre(cle,typ,series):
        debut=len(tables[cle])
        tables[cle].extend(series)
        if anim is not None and len(tables[cle])>debut:
            tables['effets'].append([anim,typ,debut,len(tables[cle])-debut])
    joindre('lampes',0,([*placer([x,y,z],pose),r*pose[4]] for x,y,z,r in fiche.get('lumieres',[])))
    joindre('vapeurs',1,([*placer([x,y,z],pose),-abs(r*pose[4])] for x,y,z,r in fiche.get('vapeurs',[])))
    rayons=[]
    for x,y,z,dx,dy,dz,l,angle in fiche.get('faisceaux',[]):
        a,b=placer([[x,y,z],[x+dx,y+dy,z+dz]],pose)
        rayon=(b-a)/max(1.e-10,np.linalg.norm(b-a))
        rayons.append([*a,l*pose[4],*rayon,math.tan(math.radians(angle))])
    joindre('faisceaux',3,rayons)

def flottaison(source,tables):
    """La forme reste réutilisable sans son bassin. La pose est celle du montage final."""
    fiches=list(source.glob('*/flottaison.json'))
    if not fiches:
        return b''
    verifier(len(fiches)==1,'plusieurs bassins pilotables dans le même montage')
    f=fiches[0]
    donnees=json.loads(f.read_text(encoding='utf-8'))
    def resoudre(piece):
        cle=texte(cle_forme(f.parent.name,piece.pop('forme')))
        candidats=[o for o in tables['objets'] if o[0]==cle]
        verifier(len(candidats)==1 and candidats[0][5]==1,'une pose unique est requise pour chaque pièce flottante')
        pose=candidats[0][4]
        gestes=[a for a in tables['animations'] if a[2]==pose]
        verifier(len(gestes)==1 and gestes[0][1]==1 and tables['mouvements'][gestes[0][0]][0]==3,
                 'la pièce doit porter le seul mouvement flotte')
        piece['pose']=pose
    resoudre(donnees)
    for piece in donnees.get('clapets',[])+donnees.get('flotteurs',[]):
        resoudre(piece)
    return json.dumps(donnees, allow_nan=False, separators=(',',':')).encode()


def construire(source,fichier,d):
    liste=list(objets(source, JAPON.name))
    verifier(len(liste)>0,'aucune forme à ranger')
    lib=compiler(d)
    h=np.zeros(1,ENTETE)[0]
    v=np.zeros(1,COMPLEMENT)[0]
    h['signature'],h['version'],h['entete']=b'JPVILLE',2,768
    largeur=plan.DEMI*2
    n,pl,om=round(largeur/.1),round(largeur*32),2048
    h['cote'],h['cotePluie'],h['coteOmbre']=n,pl,om
    h['x0']=h['y0']=-plan.DEMI
    h['pas']=largeur/n
    v['ambiance']=AIR.numero
    v['soleil']=(*AIR.soleil,1.,0.)
    v['limites']=(plan.DEMI,plan.Z_EAU,plan.Z_DESSOUS,plan.OEIL)
    dep=getattr(plan, 'DEPART', AIR.depart)
    v['depart']=(*dep,plan.sol(*dep),0.)
    bas,hautZ,total=relief(liste)
    cartes=h['cartes']
    cartes['terrain']=(-plan.DEMI,-plan.DEMI,1/largeur,1/largeur)
    pentes=np.asarray(AIR.soleil)
    coin=np.minimum(-pentes*bas,-pentes*hautZ)-plan.DEMI-.3
    cote=(abs(pentes)*(hautZ-bas)+largeur+.6).max()
    cartes['ombre']=(*coin,1./cote,1./cote)
    cartes['altitude']=(hautZ,1./(hautZ-bas),round(largeur/.43),VIDE)
    chutes=[(a,b,y,z) for a,b,y,_,z in plan.CASCADES.values()] if AIR==PLUIE else []
    cartes['chutes']=(chutes+[(0.,0.,0.,1.e5)]*3)[:3]
    dessus=np.full((n,n),VIDE,'f4')
    haut=np.full((pl,pl),VIDE,'f4')
    mat=np.zeros((pl,pl),'u1')
    ombre=np.full((om,om),VIDE,'f4')
    tables={k:[] for k in {**SECTIONS,**AJOUTS}}
    eclairage(source,v,tables)
    animation=nombreJets=0
    for forme in liste:
        f,fiche = forme.fichier,forme.fiche
        gestes=fiche.get('mouvements',[])
        for pose in fiche.get('poses',[ORIGINE]):
            verifier(len(pose)==5 and np.isfinite(pose).all() and pose[-1]>0,f'pose de {f}')
            if not any(g['type']=='trajet' for g in gestes):
                for b in fiche.get('obstacles',[]): tables['obstacles'].append(obstacle(b,pose))
            premier=nombreJets
            for bord in fiche.get('gouttes',[]):
                a,b=placer(np.reshape(bord,(2,3)),pose)
                tables['aretes'].append([*a,0,*b,0])
                nombreJets+=max(1,round(np.linalg.norm(b-a)/.205))
            if gestes:
                if nombreJets>premier: tables['effets'].append([animation,2,premier,nombreJets-premier])
                animation+=1
    jets=np.float32(list(ruisseler([np.reshape(b,(2,4))[:,:3] for b in tables['aretes']]))).reshape(-1,8)
    verifier(len(jets)==nombreJets,'décompte des filets')
    pieds=np.full(len(jets),VIDE,'f4')
    tables['sol']=marche(tables['obstacles'],n,.1)
    approche=Portee(tables['sol'],bas,hautZ) if total>=6000000 else None
    tables['dessus'],tables['matieres']=dessus,mat
    for a,b,y,z in chutes:
        for x in np.linspace(a+.32,b-.32,4):
            tables['vapeurs'].append([x,y-.34,z+.18,.77])
    sorties={k:open(d/k,'wb') for k in ('sommets','indices','traits')}
    mini,maxi=np.full(3,np.inf),np.full(3,-np.inf)
    compte=np.zeros(3,'i8')
    for forme in liste:
        fichier_npz,fiche = forme.fichier,forme.fiche
        poses=fiche.get('poses',[ORIGINE])
        if not poses: continue
        f=lire(fichier_npz)
        if AIR==PLUIE and fichier_npz.parent.name=='terrain' and fichier_npz.stem=='lisieres':
            ajuster_lisiere(f,poses)
        p,idx,e,c=f['position'],f['indices'],f['encre'],f['couleur']
        cle=fichier_npz.stem
        celeste=AIR==COMETE and fichier_npz.parent.name=='ciel'
        if AIR==COMETE and not celeste: fiche=fenetres(f,fiche)
        flaque=int('flaque' in cle.lower())
        mobile=bool(fiche.get('mouvements'))
        if mobile:
            gestes,points=commandes(fiche['mouvements'],len(tables['points']),tete=float(p[:,0].max()))
            initial=len(tables['mouvements'])
            tables['mouvements'].extend(gestes)
            tables['points'].extend(points)
        base=len(tables['poses'])
        for pose in poses:
            a=math.radians(pose[3])
            anim=None
            if mobile:
                anim=len(tables['animations'])
                tables['animations'].append([initial,len(gestes),len(tables['poses']),0])
            emetteurs(tables,fiche,pose,anim)
            tables['poses'].append(([*pose[:3],pose[4]],math.cos(a),math.sin(a),len(tables['poses'])+1,flaque+2*int(celeste)))
        inst=np.array(tables['poses'][base:],POSE)
        debut=sorties['sommets'].tell()//24
        objet=len(tables['objets'])
        tables['objets'].append((texte(forme.cle),texte(fiche.get('nom',cle)),debut,len(p),base,len(poses)))
        s=np.empty(len(p),SOMMET)
        s['p'],s['c'],s['e']=p,c,e
        norm=np.rint(np.clip(f['normale'],-1,1)*511).astype('i4')&1023
        s['n']=norm[:,0]|(norm[:,1]<<10)|(norm[:,2]<<20)
        uniques=np.empty(len(s),'u4')
        nb=lib.jpPartager(adresse(s),len(s),adresse(idx),idx.size,adresse(uniques))
        choix=uniques[:nb]
        p,c,e=p[choix],c[choix],e[choix]
        tables['objets'][-1]=(*tables['objets'][-1][:3],nb,base,len(poses))
        # Les sommets inutilisés par les trois niveaux ne partent pas vers l'app.
        sequences=[]
        def serie(ids):
            offset=sorties['indices'].tell()//4+sum(t.size for t in sequences)
            sequences.append(ids)
            return offset
        args=(adresse(p),len(p),adresse(idx),len(idx))
        suite=(adresse(inst),len(inst),adresse(cartes))
        if not mobile and not celeste:
            lib.jpCartes(*args,adresse(e),*suite,pl,om,adresse(haut),adresse(mat),None,None,
                         adresse(ombre),adresse(jets),len(jets),adresse(pieds),*(ct.c_float(x) for x in AIR.soleil))
            lib.jpDessus(*args,*suite,n,adresse(dessus))
        attr=np.ascontiguousarray(np.column_stack((f['normale'][choix],c[:,:3]/np.float32(255),e[:,0])),'f4')
        teintes=np.zeros(nb,'u1')
        couleurs=s[choix]
        lib.jpTeintes(adresse(couleurs),nb,adresse(teintes))
        # Le dessous du socle et ses tranches se voient dans la maquette
        # quelle que soit la distance aux rues. Ne jamais en changer la forme.
        socle=not mobile and min(q[2]+float(p[:,2].min())*q[4] for q in poses)<=plan.Z_DESSOUS+.05
        verrou=None
        echelle=max(a[4] for a in poses)
        if approche is not None and not mobile and not celeste and not socle:
            distance=approche.au_plus_pres(p,poses)
            # Un exemplaire proche protège tous les autres. Verrouiller aussi
            # chaque face qui touche la garde, pas seulement son premier point.
            verrou=np.uint8((distance<1.)|(teintes!=0))
            for q in poses:
                xy=placer(p,q)[:,:2]
                verrou[np.max(abs(xy),axis=1)>=plan.DEMI-.24]=1
            verrou[idx[verrou[idx].any(1)].ravel()]=1
            verrou|=teintes
        def bloc(type_,xyz,premier,nombre):
            nonlocal mini,maxi
            boite=coins(xyz.min(0),xyz.max(0))
            # Lots de poses proches. Ne pas développer les indices d'un objet répété.
            pas=1 if mobile else 12
            if len(poses)>1 and type_!=3 and nombre[0]*len(poses)>20000:
                if np.ptp(np.asarray(poses)[:,:2],axis=0).max()>10: pas=4
            for k in range(0,len(poses),pas):
                groupe=poses[k:k+pas]
                if mobile:
                    pose=groupe[0]
                    pts=placer(coins(*etendue(gestes,points,boite[0],boite[-1],pose[4])),pose)
                    if AIR==COMETE and not celeste: pts[:,:2]=np.clip(pts[:,:2],-plan.DEMI,plan.DEMI)
                    a,b=boite[0]-.055,boite[-1]+.055
                else:
                    pts=np.concatenate([placer(boite,q) for q in groupe])
                    a,b=pts.min(0)-.055,pts.max(0)+.055
                mini,maxi=np.minimum(mini,pts.min(0)-.055),np.maximum(maxi,pts.max(0)+.055)
                demi=(b-a)*.5
                ech=max(q[4] for q in groupe)
                tables['blocs'].append(([*((a+b)*.5),np.linalg.norm(demi)],[*demi,ech],
                    objet,base+k,len(groupe),type_,premier,nombre,[.007*ech,.025*ech]))
        matiere=e[idx[:,0],0]
        eau,verre=matiere==8,matiere==13
        for nature,masque in ((5 if celeste else 0,~(eau|verre)),(1+flaque,eau),(4,verre)):
            tri=idx[masque]
            if not len(tri): continue
            for selection in (couper(p[tri].mean(1)) if not mobile else [slice(None)]):
                ids=tri[selection]
                xyz=p[ids.ravel()]
                premier,nombre=[],[]
                etendue_locale=float(np.ptp(xyz,axis=0).max())
                fin=ids
                if verrou is not None and nature==0 and not (verrou[ids]&1).all():
                    fin=simplifier(lib,ids,p,attr,etendue_locale,.21,.00512/echelle,verrou=verrou)
                precedent=None
                for niv,(objectif,limite) in enumerate(((1.,0.),(.42,.0058),(.13,.021))):
                    res=fin
                    if niv and nature in (0,5) and not socle:
                        # L'élagage d'une petite forme entière est réservé aux
                        # maillages non coupés entre deux cellules du décor.
                        res=simplifier(lib,ids,p,attr,etendue_locale,objectif,limite,isinstance(selection,slice),teintes)
                        if len(res)>=len(precedent): res=precedent
                    premier.append(premier[-1] if res is precedent else serie(res))
                    nombre.append(res.size)
                    compte[niv]+=len(res)*len(poses)
                    precedent=res
                bloc(nature,xyz,premier,nombre)
        indices=np.concatenate(sequences)
        utiles=np.zeros(nb,bool)
        utiles[indices]=True
        tables['objets'][-1]=(*tables['objets'][-1][:3],int(utiles.sum()),base,len(poses))
        couleurs[utiles].tofile(sorties['sommets'])
        renvoi=np.cumsum(utiles,dtype='u4')+np.uint32(debut)-np.uint32(1)
        renvoi[indices].tofile(sorties['indices'])
        traits=f['traits']
        if len(traits):
            traits=traits[np.argsort(-traits[:,6],kind='stable')]
            debutT=sorties['traits'].tell()//32
            traits[:,[0,1,2,6,3,4,5,7]].tofile(sorties['traits'])  # ordre de JPTrait
            bloc(3,traits[:,:6].reshape(-1,3),[debutT]*3,[len(traits),int(sum(traits[:,6]>.0028)),int(sum(traits[:,6]>.010))])
            h['traitsPoses']=int(h['traitsPoses'])+len(traits)*len(poses)
    for fd in sorties.values(): fd.close()
    h['bas'][:3],h['haut'][:3],h['triangles']=mini,maxi,compte
    jets[:,6]=np.where(pieds>VIDE,pieds,jets[:,6])
    tables['gouttes']=jets
    for nom,carte in [('ombre',ombre),('relief',haut)]:
        tables[nom]=np.rint(np.clip((hautZ-carte)/(hautZ-bas),0,1)*65535).astype('<u2')
    import shutil
    with fichier.open('wb') as out:
        out.write(h.tobytes()+v.tobytes())
        for k,dtype in {**SECTIONS,**AJOUTS}.items():
            out.write(bytes(-out.tell()%256))
            pos=out.tell()
            if k in sorties:
                with (d/k).open('rb') as src: shutil.copyfileobj(src,out)
            else:
                np.asarray(tables[k],dtype=dtype.base).tofile(out)
            (h if k in SECTIONS else v)[k]=(pos,(out.tell()-pos)//dtype.itemsize,dtype.itemsize)
        # Extension facultative de la version 2. Sans elle, aucun octet supplémentaire.
        navigation=flottaison(source,tables)
        if navigation:
            out.write(bytes(-out.tell()%256))
            v['flottaison']=(out.tell(),len(navigation),1)
            out.write(navigation)
        h['longueur']=out.tell()
        out.seek(0)
        out.write(h.tobytes()+v.tobytes())
    h['empreinte']=np.frombuffer(empreinte(fichier),'u1')
    with fichier.open('r+b') as out: out.write(h.tobytes())

def origine_des_lots(source):
    """Refuser un montage partiel même si les outils de copie ont réussi."""
    attendu=JAPON/'reuni'
    def relever(racine):
        lots={p.parent.name for p in racine.glob('*/actif.json') if not p.parent.name.startswith('.')}
        return {lot:{p.name for p in (racine/lot).glob('*.npz') if not p.name.startswith('.')} for lot in lots}
    initial=relever(attendu)
    copie=relever(source)
    verifier(bool(initial),'aucun lot livré')
    for chemin in [Path('placements.json'), *(Path(lot)/nom for lot in sorted(initial)
                                               for nom in ('placements.json','flottaison.json'))]:
        if (attendu/chemin).is_file():
            verifier((source/chemin).is_file(), f'données absentes du montage — {chemin}')
    for nom in sorted(initial.keys()|copie.keys()):
        verifier(nom in initial and nom in copie, f'lot absent ou inattendu dans le montage — {nom}')
        ecart=initial[nom]^copie[nom]
        verifier(not ecart, f'montage incomplet — {nom} — {sorted(ecart)}')
    return {texte(o.cle): len(o.fiche.get('poses',[ORIGINE])) for o in objets(source, JAPON.name)
            if o.fiche.get('poses',[ORIGINE])}

def verifier_montage(monde,attendu):
    effectif={bytes(o['cle']):int(o['poses']) for o in monde.objets}
    verifier(len(monde.objets)==len(effectif) and effectif==attendu,
             'les poses du fichier rangé ne correspondent pas aux fiches du montage')
    verifier(int(monde.entete['triangles'][0])<6000000,'le niveau le plus proche dépasse le budget')

def main(a):
    attendu=origine_des_lots(a.source.resolve()) if a.complet else None
    if not a.verifier:
        a.sortie.parent.mkdir(parents=True,exist_ok=True)
        with tempfile.TemporaryDirectory(dir=a.sortie.parent) as tmp:
            d=Path(tmp)
            f=d/'monde.bin'
            construire(a.source,f,d)
            lu=Monde(f).controler()
            if attendu is not None: verifier_montage(lu,attendu)
            if a.compact:
                from compacter import compacter
                compacter(f,a.sortie)
                print(Monde(f).bilan())
                return
            f.replace(a.sortie)
    lu=Monde(a.sortie).controler()
    if attendu is not None: verifier_montage(lu,attendu)
    print(json.dumps(lu.bilan(),ensure_ascii=False,indent=2))

if __name__=='__main__': main(demande)
