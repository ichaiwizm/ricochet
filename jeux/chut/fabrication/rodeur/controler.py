"""Relit rodeur.bin tel qu'il est livré et refuse ce qui sort des bornes : boîte de chaque image de chaque mouvement aux
trois niveaux, longueur des arêtes, cadre de Saisit vu de l'œil du jeu. controler.py [fichier.bin] → sorties/controle.json"""
import sys,json,numpy as np,os
ICI=os.path.dirname(os.path.abspath(__file__)); src=open(ICI+'/voir.py').read().split('def neuf()')[0].replace('import bpy,','import ').replace("a=sys.argv[sys.argv.index('--')+1:]; scenes=a[0].split(','); pre=a[1]; ECH=int(a[2]) if len(a)>2 else 40","")
if len(sys.argv)>1: assert "(SORTIE/'rodeur.bin').read_bytes()" in src; src=src.replace("(SORTIE/'rodeur.bin').read_bytes()","open(sys.argv[1],'rb').read()")
__file__=ICI+'/voir.py'; exec(src)
#          x bas   x haut  y bas  y haut  z bas  z haut  plus grande arête
BORNES={'Immobile':(-.45,.60,-.60,.60,-.03,2.04,.12),'Ecoute':(-.45,.60,-.60,.60,-.03,2.04,.12),'Marche':(-.95,.95,-.60,.60,-.03,2.04,.16),'Cherche':(-.80,.95,-.60,.60,-.03,2.04,.16),'Poursuit':(-1.20,1.10,-.70,.70,-.03,1.85,.30),'Saisit':(-.65,.62,-.60,.60,-.03,2.04,.16)}
fautes=[]; J={}
for k in C:
    b=BORNES[k]; N=int(C[k]['n']); bo=[]; ar=0
    for j in range(N):
        for nv in range(3):
            v,t,*_=pose(k,(j+.01)/N if C[k]['b'] else j/(N-1),nv); lo,hi=v.min(0),v.max(0); e=max(np.linalg.norm(v[t[:,a]]-v[t[:,(a+1)%3]],axis=1).max() for a in range(3)) if nv==0 else 0; ar=max(ar,e); bo.append((lo,hi))
            if not np.isfinite(v).all() or (lo<np.array(b[0:6:2])).any() or (hi>np.array(b[1:6:2])).any() or e>b[6]: fautes.append(f'{k} image {j} niveau {nv} boîte {lo.round(2).tolist()} {hi.round(2).tolist()} arête {e:.2f}')
    lo=np.min([x[0] for x in bo],0); hi=np.max([x[1] for x in bo],0); J[k]=dict(images=N,bas=lo.round(3).tolist(),haut=hi.round(3).tolist(),arete_max=round(float(ar),3)); print(k,J[k])
# Saisit : du moment où la pose est prise jusqu'au noir, visage et doigts dans l'image 16:10, champ vertical 1,13
ty=np.tan(1.13/2); tx=ty*1.6; cad=[]
for ph in np.arange(.45,1.001,.05):
    b=I[niv[0]:niv[0]+niv[3]]; u=np.unique(b); s=S[u]; v=pose('Saisit',ph,0)[0]; noms=np.array([n.decode() for n in O['nom']]); os1=noms[s['os'][:,0]]; r=[]
    for g,m in (('visage',s['e'][:,0]==1),('main gauche',np.array([n.endswith('.g') and n[:4] in('main','pouc','inde','maje','annu','peti') for n in noms])[s['os'][:,0]]),('main droite',np.array([n.endswith('.d') and n[:4] in('main','pouc','inde','maje','annu','peti') for n in noms])[s['os'][:,0]])):
        p=v[m]; d=.75-p[:,0]; x=p[:,1]/d/tx; y=(p[:,2]-1.62)/d/ty; r.append((g,x.min(),x.max(),y.min(),y.max(),d.min()))
        if ph<.96 and (d.min()<.08 or np.abs([x.min(),x.max(),y.min(),y.max()]).max()>.97): fautes.append(f'Saisit {ph:.2f} {g} hors cadre x {x.min():.2f} {x.max():.2f} y {y.min():.2f} {y.max():.2f}')
    cad.append((round(float(ph),2),[(g,*np.round(z,2).tolist()) for g,*z in r])); print(cad[-1])
json.dump(dict(mouvements=J,cadre_saisit=cad,fautes=fautes),open(ICI+'/sorties/controle.json','w'),ensure_ascii=False,indent=1); print('FAUTES',len(fautes),*fautes[:12],sep='\n'); sys.exit(bool(fautes))
