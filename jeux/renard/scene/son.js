// Les bruits et la musique d'un lieu, d'après ses fiches. Tout est coupé tant que la personne n'a rien demandé.
const PRES=.35, LARGE=2, ECOUTE=8, VOLUME=.64, MUSIQUE=.42, MAIN=[0,.42,-.14], VOIX=48;
const MATIERES=["pierre","bois","toit","enduit","tissu","feuillage","metal","terre","eau","","","neige"];
const db=x=>10**((x??0)/20), borne=(x,a,b)=>Math.max(a,Math.min(b,x));
const scalaire=(a,b)=>a[0]*b[0]+a[1]*b[1]+a[2]*b[2], moins=(a,b)=>[a[0]-b[0],a[1]-b[1],a[2]-b[2]];
const lire=async chemin=>{ const r=await fetch(chemin); if(!r.ok) throw Error(chemin.split("/").pop()+" absent"); return r; };

/// Les extraits d'une musique se suivent sur une fin de phrase, sans couture.
export class Enchainement {
  constructor(pistes) { this.pistes=pistes; this.actuelle=null; this.etape=0; }
  convient(p, heure) {
    if(!p.heures || !(heure>=0)) return true;
    const [a,b]=p.heures;
    return a<b ? heure>=a && heure<b : heure>=a || heure<b;
  }
  prochain(heure) {
    const voulue=this.pistes.find(p=>this.convient(p, heure))??null;
    if(this.actuelle && this.actuelle!==voulue) {
      const p=this.actuelle, s=p.fins.sorties[this.etape-1];
      this.actuelle=null;
      return {piste:p, fin:true, depuis:s.depuis, images:s.images};
    }
    if(!this.actuelle) { if(!voulue) return null; this.actuelle=voulue; this.etape=0; }
    const p=this.actuelle, s=p.fins.sorties, debut=this.etape ? s[this.etape-1].a : 0, bout=this.etape<s.length ? s[this.etape].a : p.images;
    if(++this.etape>s.length) this.actuelle=null;
    return {piste:p, fin:false, depuis:debut, images:bout-debut};
  }
}
/// Ce que le pied touche : la première zone qui contient le corps, sinon le sol commun.
export function solSous(pas, pieds, matiere) {
  for(const z of pas?.sols??[])
    if(["x","y","z"].every((a,i)=>!z[a] || pieds[i]>=z[a][0] && pieds[i]<=z[a][1]) && (!z.matieres || z.matieres.includes(MATIERES[matiere]))) return z;
  return pas?.ailleurs ? {son:pas.ailleurs} : null;
}

export async function sonoriser(id, m, {heure=()=>-1, musique=[]}={}) {
  const reponse=await fetch("./mondes/"+id+"/sons.json");
  const fiche=reponse.ok ? await reponse.json() : null;
  if(!fiche && !musique.length) return null;
  const sons=fiche ? (await lire("./mondes/commun/sons/sons.json").then(r=>r.json())).sons : {};
  const index=musique.length ? await lire("./mondes/commun/musiques/musiques.json").then(r=>r.json()) : null;
  const ensemble=ECOUTE*db(fiche?.niveau);
  let averse=1, contexte=null, sortie=null, actif=false, suspendu=false, pret=false, partis=false, ici=null;
  let chemin=0, marchait=false, file=[], prevu=0, suite=null;
  const prises=new Map(), dernieres=new Map(), voix=new Set(), pistes=new Map();
  const hasards=(fiche?.hasards??[]).filter(h=>h.ou).map(h=>({...h, reste:h.attente[0]*Math.random(), dernier:-1}));
  const ambiances=(fiche?.ambiances??[]).filter(a=>a.ou);
  const mots=p=>m.UTF8ToString(p);

  const noms=()=>new Set([...ambiances, ...hasards, ...fiche?.gestes??[], ...fiche?.pas?.sols??[], ...fiche?.pas?.ailleurs ? [{son:fiche.pas.ailleurs}] : []].map(x=>x.son));
  async function ouvrir() {
    const Contexte=window.AudioContext||window.webkitAudioContext;
    contexte=new Contexte({sampleRate:index?.frequence??48000});
    sortie=contexte.createGain(); sortie.gain.value=VOLUME;
    const garde=contexte.createDynamicsCompressor();
    Object.assign(garde.threshold,{value:-4}); garde.knee.value=3; garde.ratio.value=20; garde.attack.value=.002; garde.release.value=.12;
    sortie.connect(garde).connect(contexte.destination);
    await Promise.all([...noms()].flatMap(n=>sons[n].variantes).map(async v=>{
      const octets=await lire("./mondes/commun/sons/"+v.fichier).then(r=>r.arrayBuffer());
      prises.set(v.fichier, await contexte.decodeAudioData(octets));
    }));
    pret=true;
    if(musique.length) suite=new Enchainement(musique.map(c=>({...index.musiques[c.morceau], heures:c.heures})));
  }
  function choisir(nom) {
    const v=sons[nom].variantes, d=dernieres.get(nom);
    let k=Math.floor(Math.random()*(v.length>1 && d!==undefined ? v.length-1 : v.length));
    if(v.length>1 && d!==undefined && k>=d) k++;
    dernieres.set(nom, k);
    return v[k];
  }
  function placer(x) {
    let r=MAIN;
    if(!x.main) { const q=moins(x.ou, ici.oreille); r=[scalaire(q,ici.droite), scalaire(q,ici.devant), scalaire(q,ici.haut)]; }
    const l=Math.hypot(...r), t=borne((l/x.portee-.6)/.4, 0, 1), but=ensemble*x.force*(x.pluie ? averse : 1)/Math.max(x.large ? LARGE : PRES, l)*(1-t*t*(3-2*t));
    const quand=contexte.currentTime, u=l>1e-4 ? 1/l : 0, d=x.neuf ? 0 : .03;
    // Le navigateur regarde vers -z, le haut est y.
    const ou=u ? [r[0]*u, r[2]*u, -r[1]*u] : [0,0,-1];
    ["positionX","positionY","positionZ"].forEach((a,i)=>{ if(d) x.tete[a].setTargetAtTime(ou[i], quand, d); else x.tete[a].value=ou[i]; });
    if(d || x.boucle) x.gain.gain.setTargetAtTime(but, quand, d||.3); else x.gain.gain.value=but;
    x.neuf=false;
  }
  function partir(nom, ou, {gain=0, portee, retard=0, main=false, variante, large=false}={}) {
    const s=sons[nom];
    if(!s || voix.size>=VOIX) return;
    const v=variante ? s.variantes[variante-1] : choisir(nom), noeud=contexte.createBufferSource(), boucle=!!s.boucle;
    noeud.buffer=prises.get(v.fichier); noeud.loop=boucle;
    if(!boucle) noeud.playbackRate.value=1+(Math.random()-.5)*.05;
    const g=contexte.createGain(), tete=new PannerNode(contexte, {panningModel:"HRTF", distanceModel:"linear", rolloffFactor:0});
    g.gain.value=0;
    noeud.connect(g).connect(tete).connect(sortie);
    const x={ou:[...ou], main, portee:portee??s.portee, large:boucle||large, boucle, force:s.pascals*db(gain)*db(boucle ? 0 : (Math.random()-.5)*3), gain:g, tete, pluie:nom.startsWith("pluie"), neuf:true, nom:v.fichier};
    placer(x); voix.add(x);
    noeud.onended=()=>{ voix.delete(x); tete.disconnect(); };
    noeud.start(contexte.currentTime+retard+(main||boucle ? 0 : Math.hypot(...moins(ou, ici.oreille))/343), boucle ? Math.random()*noeud.buffer.duration : 0);
    journal.push(v.fichier); if(journal.length>200) journal.shift();
  }
  const journal=[];
  async function piste(p) {
    if(!pistes.has(p)) pistes.set(p, Promise.all([p.fichier, p.fins.fichier].map(f=>lire("./mondes/commun/musiques/"+f).then(r=>r.arrayBuffer()).then(o=>contexte.decodeAudioData(o)))));
    return pistes.get(p);
  }
  let occupe=false;
  async function prevoir() {
    if(!suite || occupe || suspendu) return;
    occupe=true;
    try {
      while(prevu-contexte.currentTime<1.5) {
        const e=suite.prochain(heure());
        if(!e) break;
        const [corps, fins]=await piste(e.piste), noeud=contexte.createBufferSource(), f=index.frequence;
        noeud.buffer=e.fin ? fins : corps;
        const g=contexte.createGain(); g.gain.value=MUSIQUE;
        noeud.connect(g).connect(sortie);
        const debut=Math.max(prevu, contexte.currentTime+.05);
        noeud.start(debut, e.depuis/f, e.images/f);
        prevu=debut+e.images/f;
        file=file.filter(q=>q.fin>contexte.currentTime); file.push({titre:e.piste.titre, fin:prevu});
      }
    } catch(e) { suite=null; console.warn("La musique n’est pas disponible :", e.message); }
    occupe=false;
  }
  return {
    get actif() { return actif; },
    get etat() { return {contexte:contexte?.state, pret, voix:voix.size, journal:[...journal], musique:file[0]?.titre, niveaux:[...voix].map(x=>[x.nom, x.gain.gain.value])}; },
    async basculer() {
      actif=!actif;
      if(actif && !contexte) await ouvrir().catch(e=>{ actif=false; console.warn("Le son n’est pas disponible :", e.message); });
      if(!contexte) return;
      if(actif && !suspendu) await contexte.resume(); else await contexte.suspend();
    },
    /// De 1 sous l’averse à 0 quand elle a cessé.
    pleuvoir(part) { averse=part; },
    pause(oui) { suspendu=oui; if(contexte && actif) oui ? contexte.suspend() : contexte.resume(); },
    suivre(dt) {
      if(!actif || !pret || suspendu) return;
      const o=m._ecoute(dt)/4, r=m.HEAPF32.slice(o, o+18), v=i=>[r[i],r[i+1],r[i+2]];
      ici={oreille:v(0), droite:v(3), devant:v(6), haut:v(9), pieds:v(12)};
      const vitesse=r[15], pied=!!r[16], matiere=r[17];
      for(const x of voix) placer(x);
      if(!partis) { partis=true; for(const a of ambiances) partir(a.son, a.ou, {...a, variante:a.variante??1}); }
      for(const h of hasards) if((h.reste-=dt)<=0) {
        const n=h.ou.length; let k=Math.floor(Math.random()*(n>1 && h.dernier>=0 ? n-1 : n));
        if(n>1 && h.dernier>=0 && k>=h.dernier) k++;
        h.dernier=k; partir(h.son, h.ou[k], h);
        h.reste=h.attente[0]+Math.random()*(h.attente[1]-h.attente[0]);
      }
      for(let i=0;i<m._nombreEvenements();i++) {
        const quand=mots(m._momentEvenement(i)), geste=mots(m._gesteEvenement(i)), ou=m.HEAPF32.slice(m._lieuEvenement(i)/4, m._lieuEvenement(i)/4+3);
        for(const g of fiche?.gestes??[]) if(g.quand===quand && (!g.geste || g.geste===geste) && Math.random()<(g.chance??1)) partir(g.son, ou, g);
      }
      prevoir();
      // Un pied se pose à chaque foulée parcourue.
      if(!pied || vitesse<.25) { marchait=false; return; }
      const k=borne((vitesse-1.6)/1.8, 0, 1), [court, long]=fiche?.pas?.foulee??[.74,1.2], foulee=court+k*(long-court);
      if(!marchait) { marchait=true; chemin=.6*foulee; }
      if((chemin+=vitesse*dt)<foulee) return;
      chemin%=foulee;
      const sol=solSous(fiche?.pas, ici.pieds, matiere);
      if(sol) partir(sol.son, ici.pieds, {gain:(sol.gain??0)+4*k});
    }
  };
}
