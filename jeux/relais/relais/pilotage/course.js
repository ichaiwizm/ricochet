import { souffle } from '../relais/parcours.js';
import { commandes } from './commandes.js';

const borne = (x,a,b) => Math.min(b,Math.max(a,x));
const amortir = (a,b,k,dt) => a+(b-a)*(-Math.expm1(-k*dt));

// La physique et les touches sont indépendantes de la lecture des gestes.
export function courir({camera,toile,sol,jardins,plan,mur,parapet,vide,action,son}) {
  let x,z,y,vx,vz,vy,cap,site,yeux,vitesse,distance,appui,coyote,saut,glisse,roulis;
  let rappel,regard,retombee,elan,contre,demandeGlisse;
  const jouer = nom => son.emettre(nom,camera.position);
  function tourner(h,v) {
    cap-=h; site=borne(site+v,-1.25,1.22); regard=true;
  }
  function arreter() { vx=vz=vitesse=saut=demandeGlisse=0; }
  const touches=commandes({toile,action,tourner,arreter,course:true});
  function depart() {
    touches.relacher();
    x=.045; z=plan.depart; y=sol(x,z); yeux=y+1.19;
    cap=-.262; site=-.215; vy=distance=glisse=roulis=retombee=0;
    appui=true; coyote=.12; elan=0; regard=false; contre='';
    rappel=0;
  }
  function sauter() { saut=.18; }
  function glisser() {
    if (glisse<=0 && plan.stores.some(s=>s.z-z>-.2 && s.z-z<5.4)) demandeGlisse=.22;
  }
  const sous = (a,b,r=.25) => plan.stores.some(s=>Math.abs(a-s.x)<s.demi+.25 && Math.abs(b-s.z)<.31+r);
  const dessus = (a,b) => Math.abs(a-mur.x)<mur.largeur/2+.18 && Math.abs(b-mur.z)<.27;
  function libre(a,b) {
    if (Math.abs(a)>(plan.ponton?3.76:4.06) || b<plan.depart-.45 || b>plan.arrivee+.3) return false;
    if (!plan.marche && !plan.ponton && Math.abs(a-parapet.x)<parapet.profondeur/2+.24 &&
        Math.abs(b-parapet.z)<parapet.largeur/2+.21) return false;
    if (plan.marche ? Math.abs(a)>3.28 : !plan.ponton && jardins(a,b,.22)) {
      contre='bord'; return false;
    }
    if (dessus(a,b) && y<mur.y-.3) { contre='mur'; return false; }
    if (plan.stores.some(s=>Math.abs(Math.abs(a-s.x)-s.demi)<.23 && Math.abs(b-s.z)<.22)) {
      contre='montant'; return false;
    }
    if (sous(a,b,1.04) && glisse<=0) { contre='store'; return false; }
    return true;
  }
  function pas(h,avant,droite,limite) {
    // Accepter une pression légèrement anticipée à la réception du saut.
    if (demandeGlisse>0 && appui) {
      glisse=.87;
      demandeGlisse=saut=0;
      jouer('glisse');
    }
    demandeGlisse=Math.max(0,demandeGlisse-h);
    const direction=regard?cap:0;
    const s=Math.sin(direction), c=Math.cos(direction);
    elan+=h;
    const acceleration=.23+.77*borne((elan-.33)/.66,0,1);
    const allure=acceleration*(glisse>0 ? 6.3 : 4.18+.95*borne(distance/42,0,1))/Math.max(1,Math.hypot(avant,droite));
    const k=appui ? 16 : 5;
    const vent=souffle(plan,z)*Math.min(1,Math.abs(avant))*
      (Math.sign(x)===Math.sign(souffle(plan,z)) ? borne((3.1-Math.abs(x))/.9,0,1) : 1);
    vx=amortir(vx,(s*avant-c*droite)*allure+vent,k,h);
    vz=amortir(vz,(c*avant+s*droite)*allure,k,h);
    if (appui) coyote=.12;
    else coyote-=h;
    if (saut>0 && coyote>0 && !sous(x,z)) {
      vy=7.1; appui=false; coyote=glisse=saut=0;
      jouer('saut');
    }
    saut-=h;
    if (glisse>0) glisse=Math.max(sous(x,z,1.04) ? .18 : 0,glisse-h);
    const a=x,b=z;
    if (libre(x+vx*h,z)) x+=vx*h; else vx=0;
    if (libre(x,z+vz*h)) {
      z=Math.min(limite,z+vz*h);
      if(z===limite && vz>0) vz=0;
    } else {
      // Un contact rasant avec un pot ou un montant doit dévier la foulée.
      // Le muret et la toile continuent de demander un geste volontaire.
      if(vz>0 && (contre==='bord'||contre==='montant')) {
        const ecart=(droite?-droite:-Math.sign(x))*h*3.4;
        if(libre(x+ecart,z)) x+=ecart;
      }
      vz=0;
    }
    distance+=Math.hypot(a-x,b-z);
    const base=sol(x,z);
    const niveau=dessus(x,z) ? mur.y : base;
    vy-=18*h;
    y+=vy*h;
    if (Number.isFinite(niveau) && y<=niveau && (y>niveau-.36 || appui)) {
      if (!appui && vy<-3) { retombee=.105; jouer('reception'); }
      y=niveau; appui=true; vy=0;
    } else appui=false;
    if (y< -1.75) {
      // Un saut trop court ramène à la dernière dalle avec assez d’élan.
      x=0; z=vide.z-6; y=sol(x,z); cap=0; site=-.12;
      arreter(); vy=0; appui=true; rappel=1.1; yeux=y+1.4;
    }
  }
  function avancer(dt,actif,arrive,limite=Infinity) {
    const t=touches.appui;
    const avant=t('KeyW')-t('KeyS'), droite=t('KeyD')-t('KeyA');
    const horiz=t('ArrowRight')-t('ArrowLeft'), vert=t('ArrowUp')-t('ArrowDown');
    if (horiz||vert) tourner(horiz*dt*2,vert*dt*1.65);
    contre=''; rappel=Math.max(0,rappel-dt);
    if (actif) {
      if (!regard) cap=amortir(cap,0,12,dt);
      if (!regard) {
        const bord=plan.marche ? 0 : borne((z-26)/5,0,1)*borne((38-z)/3,0,1);
        site=amortir(site,(z>20&&z<35?-.22:-.105)-.225*bord,5,dt);
      }
      const n=Math.max(1,Math.ceil(dt*120));
      for(let i=0;i<n;i++) pas(dt/n,avant,droite,limite);
      vitesse=Math.hypot(vx,vz);
      retombee=amortir(retombee,0,12,dt);
      // À l'arrêt devant le linteau, garder le passage bas dans le champ.
      const pret=appui && sous(x,z,1.43) && !glisse;
      const hauteur=glisse>0 ? .68 : pret ? 1.17 : 1.51;
      yeux=amortir(yeux,y+hauteur-retombee,glisse>0?22:14,dt);
      roulis=amortir(roulis,glisse > 0 ? .055 : -droite*.018+souffle(plan,z)*.009,11,dt);
    }
    if (arrive) {
      // Fin de course vers le port, dans le prolongement du dernier pas.
      vitesse=0;
      x=amortir(x,plan.marche ? -.78 : 1.22,4.6,dt); z=amortir(z,46.19,4.6,dt);
      const retour=plan.marche ? .38 : plan.ponton ? -1.05 : -.83;
      cap=amortir(Math.atan2(Math.sin(cap),Math.cos(cap)),retour,5,dt);
      site=amortir(site,-.178,5,dt); roulis=amortir(roulis,0,9,dt);
      yeux=amortir(yeux,1.45,4,dt);
    }
    const bob=appui && !glisse ? Math.min(1,vitesse/4)*.018*Math.sin(distance*4.8) : 0;
    // Le champ s'ouvre dans l'élan et se resserre sans à-coup à l'arrêt.
    const focale=borne(54+(1.35-camera.aspect)*20,54,73);
    const visee=focale+(actif ? 3.4*borne(vitesse/5,0,1)+(glisse>0?3.5:0) : 0);
    if(Math.abs(camera.fov-visee)>.02){
      camera.fov=amortir(camera.fov,visee,6.8,dt);
      camera.updateProjectionMatrix();
    }
    camera.position.set(x,yeux+bob,z);
    camera.rotation.set(site,Math.PI+cap,roulis,'YXZ');
    camera.updateMatrixWorld();
    return {x,z,hauteur:y,vitesse,distance,glisse,contre,rappel,cap,avant,droite,appui,vy,retombee};
  }
  depart();
  return {avancer,depart,sauter,glisser,suspendre:touches.suspendre,detruire:touches.detruire};
}
