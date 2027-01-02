import { courir } from '../pilotage/course.js';
import { observer } from './observation.js';
import { course, tournee, souffle, solDuQuartier } from './parcours.js';

// L'avance de la guide dépend du terrain déjà parcouru par le joueur.
// L'horloge Ajian traverse chaque appui dans l'ordre, y compris au ralenti.
function conducteur(montage,rig) {
  const {suite,retour}=montage;
  const temps=[];
  for(let t=5.4;t<retour;t+=.05) {
    suite.appliquer(rig,t);
    const z=rig.os.hips.position.z;
    if (!temps.length || z>temps.at(-1).z) temps.push({z,t});
  }
  return z=>{
    if (z>40) return retour;
    const i=temps.findIndex(r=>r.z>z+4.65);
    return i<0?retour:temps[i].t;
  };
}

export function organiser({camera,toile,montage,regles,rig,sol,parapet,visite,son,survol,eviter,appui,vide}) {
  const {suite,lecture,debut,retour,placer}=montage;
  const guide=conducteur(montage,rig);
  const revue=observer({camera,toile,montage,regles,rig,survol,eviter,action});
  // La trajectoire du squelette reste commune, le plan change à chaque escale.
  const plan={...course};
  const solLocal=(x,z)=>solDuQuartier(plan,sol,x,z);
  const joueur=courir({camera,toile,sol:solLocal,jardins:eviter,plan,mur:appui,parapet,vide,action,son});
  let salut, cibleCourrier, etape, phase, temps, chrono, score, pris, flash, pret;
  let ferme=false,coupe=false,postes,proche,reaction,total,timbres,record=Infinity,album=0;
  let recordBattu=false;
  const cle='ricochet.relais.tournee.2';
  try {
    const sauvegarde=JSON.parse(localStorage.getItem(cle));
    record=Number(sauvegarde?.record)||Infinity;
    album=Number(sauvegarde?.album)||0;
  } catch {}
  function depart(numero=0) {
    etape=numero;
    if(!numero) {total=timbres=0;recordBattu=false;}
    Object.assign(plan,{postes:[],vent:[],marche:false,ponton:false,fete:false},tournee[numero]);
    reaction=postes=salut=0; proche=false; cibleCourrier=-1;
    revue.quitter(); joueur.suspendre(ferme); joueur.depart();
    phase='offre'; chrono=flash=0; pret=false; temps=debut; score=null; pris=new Set();
    placer(debut,retour);
  }
  function finir() {
    phase='rendre'; salut=0;
    score=Math.max(.01,chrono-pris.size*course.bonus);
    total+=score; timbres+=pris.size;
    for(const i of pris) album |= 1<<(etape*3+i);
    if(etape===tournee.length-1 && total<record) { record=total; recordBattu=true; }
    try { localStorage.setItem(cle,JSON.stringify({record,album})); } catch {}
    son.emettre('rendre',camera.position);
  }
  const toileDevant=p=>plan.stores.some(s=>p.z>s.z-4.55 && p.z<s.z+.4 && Math.abs(p.x-s.x)<s.demi+.25);
  let glissade=false;
  function action(nom,valeur) {
    if (ferme) return;
    if(nom==='son') {coupe=!coupe; son.muet(coupe);return;}
    if(revue.ouvert) {
      if(nom==='revoir'&&!visite) depart();
      else revue.commande(nom,valeur);
      return;
    }
    if(phase==='rendre') return;
    if(phase==='fin') {
      if(nom==='revoir') {joueur.suspendre(true);revue.choisir(3,false);}
      else if(nom==='agir'||nom==='rejouer') depart((etape+1)%tournee.length);
      return;
    }
    if(phase==='offre' && (nom==='agir'||nom==='sauter')) {
      phase='course';placer(montage.reperes[1].debut,retour);son.emettre('prendre',camera.position);return;
    }
    if(nom==='sauter') joueur.sauter();
    else if(nom==='agir') {
      if(pret) finir();
      else if(proche) {
        postes++; proche=false; reaction=.95;
        son.emettre('signe',camera.position);
      } else if(glissade) joueur.glisser();
      else if(cibleCourrier>=0) {
        pris.add(cibleCourrier);
        cibleCourrier=-1;
        flash=.78; reaction=.65;
        son.emettre('sceau',camera.position);
      } else joueur.glisser();
    }
  }
  function avancer(dt) {
    if(revue.ouvert) return {...revue.avancer(dt),coupe};
    const poste=plan.postes[postes];
    // Un passage de relais ne se rate pas à cause d'un pas de trop.
    const p=joueur.avancer(dt,phase==='course',phase==='rendre'||phase==='fin',
      poste ? poste.z-1.6 : Infinity);
    if(phase==='offre' && (p.avant||p.droite)) action('agir');
    let rythme=0;
    if(phase==='course') {
      chrono+=dt;
      flash=Math.max(0,flash-dt); reaction=Math.max(0,reaction-dt);
      let cible=guide(p.z);
      for(const i of [0,3]) {
        const f=montage.phases[i];
        if(cible>=f.de && cible<f.a) cible=f.a;
      }
      const ecart=cible-lecture.maintenant;
      const virage=lecture.maintenant<6.95;
      rythme=Math.min(virage?7.3:3.85,Math.max(0,ecart*3.4));
      if(rythme>0) { lecture.regler(rythme);temps=lecture.avancer(dt); }
      glissade=toileDevant(p) && !p.glisse && p.appui;
      proche=!!poste && poste.z-p.z<3.65 && Math.abs(poste.x-p.x)<1.07;
      cibleCourrier=plan.timbres.findIndex((t,i)=>{
        const dz=t.z-p.z, dx=t.x-p.x;
        return !pris.has(i) && Math.abs(dx)<1.12 && dz<=(t.vol?2.45:3.35) && dz>-.85
          && (!t.vol || p.hauteur>.28);
      });
      pret=!poste && p.z>plan.arrivee-1.6 && Math.abs(p.x-.2)<2.1;
    } else if(phase==='rendre') {
      salut+=dt;
      rythme=3.8; lecture.regler(rythme);
      temps=lecture.avancer(dt);
      if(lecture.enAttente && salut>=1.04) {
        phase='fin'; son.emettre('fin',camera.position); placer(retour);
      }
    } else if(phase==='fin') {
      rythme=1; lecture.regler(1);temps=lecture.avancer(dt);
    }
    suite.appliquer(rig,temps);
    // Retirer le dénivelé des marches quand le tracé passe au niveau
    // du marché ou de la mer. Le saut et le contact de main restent intacts.
    const bassin=rig.os.hips.position;
    if((plan.marche||plan.ponton) && bassin.z>3 && bassin.z<31) {
      let hauteur=0;
      for(let j=-4;j<=4;j++) hauteur+=sol(0,bassin.z+j*.12);
      bassin.y-=hauteur/9;
    }
    let info='';
    if(phase==='offre') info='depart';
    else if(phase==='course') {
      const approche=(z,d)=>p.z>z-d && p.z<z+.4;
      if(pret) info='livrer';
      else if(proche) info='poste';
      else if(p.z>plan.arrivee-1.6) info=p.x>.2?'droite':'gauche';
      // En gardant la marche enfoncée on revient au bord avant la fin du
      // rappel. Laisser le temps de voir la passerelle puis la touche de saut.
      else if(p.rappel && p.z<vide.z-4) info='elan';
      else if(Math.cos(p.cap)<.15) info='tourner';
      else if(p.appui && (p.contre==='mur'||(approche(appui.z,3.55)&&p.hauteur<appui.y-.2&&Math.abs(p.x)<1.4))) info='saut';
      else if(p.appui && glissade) info='glisse';
      else if(!plan.marche && p.appui && approche(vide.z,7) && Math.abs(p.x)<2.05) info=p.z<vide.z-2.85?'pont':'saut';
      else if(cibleCourrier>=0) info='attraper';
      else if(poste && approche(poste.z,7.2)) info=Math.abs(poste.x-p.x)<.98?'avance':poste.x>p.x?'versGauche':'versDroite';
      else if(souffle(plan,p.z)) info=souffle(plan,p.z)>0?'ventGauche':'ventDroite';
      else if(chrono<2.1) info='suivre';
      else if(reaction>0) info='merci';
    }
    // Une seule priorité entre la touche, le clic, le timbre et la toile.
    if(info==='glisse') cibleCourrier=-1;
    return {...p,progression:phase==='rendre'?Math.min(1,salut/1.04):0,
      etape,postes,poste,proche,reaction,total,timbres,album,recordBattu,
      cibleCourrier,phase,temps,rythme,chrono,info,score,record,pris,flash,coupe};
  }
  function suspendre(oui) {
    ferme=oui; revue.suspendre(oui); joueur.suspendre(oui||revue.ouvert);
  }
  depart();
  if(visite) { joueur.suspendre(true); revue.choisir(0,false); }
  return {avancer,action,suspendre,detruire(){joueur.detruire();revue.detruire();}};
}
