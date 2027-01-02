// Les bruits d'un monde, d'après sa fiche. Tout est coupé tant que la personne n'a rien demandé.
const PRES=.35, LARGE=2, ECOUTE=8, VOLUME=.64, MAIN=[0,.42,-.14], VOIX=48;
const MATIERES=["pierre","bois","toit","enduit","tissu","feuillage","metal","terre","eau","","","neige"];
const db=x=>10**((x??0)/20), borne=(x,a,b)=>Math.max(a,Math.min(b,x));
const scalaire=(a,b)=>a[0]*b[0]+a[1]*b[1]+a[2]*b[2], moins=(a,b)=>[a[0]-b[0],a[1]-b[1],a[2]-b[2]];
const lire=async chemin=>{ const r=await fetch(chemin); if(!r.ok) throw Error(chemin.split("/").pop()+" absent"); return r; };

/// Ce que le pied touche : la première zone qui contient le corps, sinon le sol commun.
export function solSous(pas, pieds, matiere) {
  for(const z of pas?.sols??[])
    if(["x","y","z"].every((a,i)=>!z[a] || pieds[i]>=z[a][0] && pieds[i]<=z[a][1]) && (!z.matieres || z.matieres.includes(MATIERES[matiere]))) return z;
  return pas?.ailleurs ? {son:pas.ailleurs} : null;
}

export async function sonoriser(id, m) {
  const fiche=await lire("./mondes/"+id+"/sons.json").then(r=>r.json());
  const {sons}=await lire("./mondes/commun/sons/sons.json").then(r=>r.json());
  const ensemble=ECOUTE*db(fiche.niveau);
  let contexte=null, sortie=null, actif=false, suspendu=false, pret=false, partis=false, ici=null;
  let chemin=0, marchait=false;
  const prises=new Map(), dernieres=new Map(), voix=new Set();
  // Un son peut suivre un objet du monde : le train, une clochette, un oiseau.
  const suivre=(cle, mouvement=1)=>{
    const texte=new TextEncoder().encode(cle+"\0"), ou=m._malloc(texte.length);
    m.HEAPU8.set(texte, ou);
    const i=m._attacher(ou, mouvement);
    m._free(ou);
    if(i<0) throw Error("« "+cle+" » ne bouge pas dans ce monde.");
    return i;
  };
  const objet=i=>{ const o=m._suivi(i)/8, r=m.HEAPF64.slice(o, o+5); return {ou:[r[0],r[1],r[2]], tours:r[3], allure:r[4]}; };
  const attache=x=>x.suit===undefined ? {...x} : {...x, suit:[x.suit].flat().map(c=>suivre(c, x.mouvement))};
  const hasards=(fiche.hasards??[]).map(h=>({...attache(h), reste:h.attente[0]*Math.random(), dernier:-1}));
  const ambiances=(fiche.ambiances??[]).map(attache), instants=(fiche.instants??[]).map(x=>({...attache(x), avant:null}));
  const mots=p=>m.UTF8ToString(p);

  const noms=()=>new Set([...ambiances, ...hasards, ...instants, ...fiche.gestes??[], ...fiche.pas?.sols??[], ...fiche.pas?.ailleurs ? [{son:fiche.pas.ailleurs}] : []].map(x=>x.son));
  async function ouvrir() {
    const Contexte=window.AudioContext||window.webkitAudioContext;
    contexte=new Contexte({sampleRate:48000});
    sortie=contexte.createGain(); sortie.gain.value=VOLUME;
    const garde=contexte.createDynamicsCompressor();
    Object.assign(garde.threshold,{value:-4}); garde.knee.value=3; garde.ratio.value=20; garde.attack.value=.002; garde.release.value=.12;
    sortie.connect(garde).connect(contexte.destination);
    await Promise.all([...noms()].flatMap(n=>sons[n].variantes).map(async v=>{
      const octets=await lire("./mondes/commun/sons/"+v.fichier).then(r=>r.arrayBuffer());
      prises.set(v.fichier, await contexte.decodeAudioData(octets));
    }));
    pret=true;
  }
  function choisir(nom) {
    const v=sons[nom].variantes, d=dernieres.get(nom);
    let k=Math.floor(Math.random()*(v.length>1 && d!==undefined ? v.length-1 : v.length));
    if(v.length>1 && d!==undefined && k>=d) k++;
    dernieres.set(nom, k);
    return v[k];
  }
  function placer(x) {
    let r=MAIN, allure=1;
    if(x.suit!==undefined) { const o=objet(x.suit); x.ou=o.ou; if(x.boucle) allure=o.allure; }
    if(!x.main) { const q=moins(x.ou, ici.oreille); r=[scalaire(q,ici.droite), scalaire(q,ici.devant), scalaire(q,ici.haut)]; }
    const l=Math.hypot(...r), t=borne((l/x.portee-.6)/.4, 0, 1), but=ensemble*x.force*allure/Math.max(x.large ? LARGE : PRES, l)*(1-t*t*(3-2*t));
    const quand=contexte.currentTime, u=l>1e-4 ? 1/l : 0, d=x.neuf ? 0 : .03;
    // Le navigateur regarde vers -z, le haut est y.
    const ou=u ? [r[0]*u, r[2]*u, -r[1]*u] : [0,0,-1];
    ["positionX","positionY","positionZ"].forEach((a,i)=>{ if(d) x.tete[a].setTargetAtTime(ou[i], quand, d); else x.tete[a].value=ou[i]; });
    if(d || x.boucle) x.gain.gain.setTargetAtTime(but, quand, d||.3); else x.gain.gain.value=but;
    x.neuf=false;
  }
  function partir(nom, ou, {gain=0, portee, retard=0, main=false, variante, large=false, accord=0, suit}={}) {
    const s=sons[nom];
    if(!s || voix.size>=VOIX) return;
    const v=variante ? s.variantes[variante-1] : choisir(nom), noeud=contexte.createBufferSource(), boucle=!!s.boucle;
    noeud.buffer=prises.get(v.fichier); noeud.loop=boucle;
    if(accord) noeud.playbackRate.value=accord; else if(!boucle) noeud.playbackRate.value=1+(Math.random()-.5)*.05;
    const g=contexte.createGain(), tete=new PannerNode(contexte, {panningModel:"HRTF", distanceModel:"linear", rolloffFactor:0});
    g.gain.value=0;
    noeud.connect(g).connect(tete).connect(sortie);
    const x={ou:[...ou], suit, main, portee:portee??s.portee, large:boucle||large, boucle, force:s.pascals*db(gain)*db(boucle ? 0 : (Math.random()-.5)*3), gain:g, tete, neuf:true, nom:v.fichier};
    placer(x); voix.add(x);
    noeud.onended=()=>{ voix.delete(x); tete.disconnect(); };
    noeud.start(contexte.currentTime+retard+(main||boucle ? 0 : Math.hypot(...moins(ou, ici.oreille))/343), boucle ? Math.random()*noeud.buffer.duration : 0);
    journal.push(v.fichier); if(journal.length>200) journal.shift();
  }
  const journal=[];
  return {
    get actif() { return actif; },
    get etat() { return {contexte:contexte?.state, pret, voix:voix.size, journal:[...journal], niveaux:[...voix].map(x=>[x.nom, x.gain.gain.value])}; },
    async basculer() {
      actif=!actif;
      if(actif && !contexte) await ouvrir().catch(e=>{ actif=false; console.warn("Le son n’est pas disponible :", e.message); });
      if(!contexte) return;
      if(actif && !suspendu) await contexte.resume(); else await contexte.suspend();
    },
    pause(oui) { suspendu=oui; if(contexte && actif) oui ? contexte.suspend() : contexte.resume(); },
    suivre(dt) {
      if(!actif || !pret || suspendu) return;
      const o=m._ecoute(dt)/4, r=m.HEAPF32.slice(o, o+18), v=i=>[r[i],r[i+1],r[i+2]];
      ici={oreille:v(0), droite:v(3), devant:v(6), haut:v(9), pieds:v(12)};
      const vitesse=r[15], pied=!!r[16], matiere=r[17];
      for(const x of voix) placer(x);
      if(!partis) { partis=true; for(const a of ambiances) partir(a.son, a.suit ? objet(a.suit[0]).ou : a.ou, {...a, suit:a.suit?.[0], variante:a.variante??1}); }
      for(const h of hasards) if((h.reste-=dt)<=0) {
        const n=(h.suit??h.ou).length; let k=Math.floor(Math.random()*(n>1 && h.dernier>=0 ? n-1 : n));
        if(n>1 && h.dernier>=0 && k>=h.dernier) k++;
        h.dernier=k; partir(h.son, h.suit ? objet(h.suit[k]).ou : h.ou[k], {...h, suit:h.suit?.[k]});
        h.reste=h.attente[0]+Math.random()*(h.attente[1]-h.attente[0]);
      }
      // Un instant revient à chaque tour de l'objet suivi : un essieu sur un joint, un sifflet avant la gare.
      for(const x of instants) {
        const o=objet(x.suit[0]), avant=x.avant;
        x.avant=o.tours;
        if(avant===null || o.tours<=avant || o.tours-avant>.5) continue;
        for(const q of x.quand) if(Math.floor(o.tours-q)>Math.floor(avant-q) && Math.random()<(x.chance??1)) partir(x.son, x.ou??o.ou, {...x, suit:x.ou ? undefined : x.suit[0]});
      }
      for(let i=0;i<m._nombreBruits();i++) {
        const quand=mots(m._quandBruit(i)), ou=m.HEAPF32.slice(m._lieuBruit(i)/4, m._lieuBruit(i)/4+3), main=!!m._procheBruit(i);
        for(const g of fiche.gestes??[]) if(g.quand===quand && Math.random()<(g.chance??1)) partir(g.son, ou, {...g, main});
      }
      // Un pied se pose à chaque foulée parcourue.
      if(!pied || vitesse<.25) { marchait=false; return; }
      const k=borne((vitesse-1.6)/1.8, 0, 1), [court, long]=fiche.pas?.foulee??[.74,1.2], foulee=court+k*(long-court);
      if(!marchait) { marchait=true; chemin=.6*foulee; }
      if((chemin+=vitesse*dt)<foulee) return;
      chemin%=foulee;
      const sol=solSous(fiche.pas, ici.pieds, matiere);
      if(sol) partir(sol.son, ici.pieds, {gain:(sol.gain??0)+4*k});
    }
  };
}
