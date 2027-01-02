// Rejouer un trajet écrit, avec les commandes du jeu seulement. Aucun déplacement direct du corps.
// Les mêmes fichiers passent par l'application.
const RAD=Math.PI/180, TOUR=2*Math.PI;
const reste=a=>a-TOUR*Math.round(a/TOUR), entre=(a,b,x)=>Math.max(a,Math.min(b,x));

/// `photo(nom, largeur, hauteur)` est appelée à chaque prise. Rend le journal du trajet.
export async function trajet(m, texte, {photo=()=>{}, noter=()=>{}, evenement=()=>{}}={}) {
  const mots=p=>m.UTF8ToString(p);
  let frequence=60, largeur=1344, hauteur=840, avant=0, cote=0, court=false, numero=0, ligne="";
  const refuser=quoi=>{ throw Error(`ligne ${numero} (« ${ligne} ») ${quoi}`); };
  const vue=()=>{ const [x,y,z,cap,site,part]=m.HEAPF64.subarray(m._position()/8, m._position()/8+6); return {x,y,z,cap,site,part}; };
  const lire=()=>({verbe:mots(m._verbe()), titre:mots(m._titre()), texte:mots(m._passage()), dit:mots(m._dit()),
    page:m._page(), pages:m._pages(), parole:!!m._parole(), selle:!!m._enSelle()});
  const pas=dt=>{
    m._avancer(dt, avant, cote, court);
    for(let i=0;i<m._nombreEvenements();i++) evenement(mots(m._gesteEvenement(i)), mots(m._momentEvenement(i)));
    m._oublierEvenements();
  };
  const marcher=(a,c,vite=false)=>{ avant=a; cote=c; court=vite; };
  const attendre=s=>{
    if(!(s>=0 && s<=600)) refuser("durée illisible");
    const n=Math.max(1, Math.ceil(s*frequence));
    for(let i=0;i<n;i++) pas(s/n);
  };
  const tourner=(cap,site)=>{ const v=vue(); m._regarder(reste(v.cap-cap)/2.4, (v.site-site)/2.4); attendre(.30); };
  const etat=nom=>{
    const v=vue(), g=lire();
    noter([m._heure().toFixed(3), v.x.toFixed(3), v.y.toFixed(3), v.z.toFixed(3), nom, g.selle?"à vélo":"", g.verbe,
      g.texte && `${g.titre} ${g.page}/${g.pages} ${g.texte}`, g.dit].filter(Boolean).join("  "));
  };
  function aller(x,y,vite) {
    let v=vue();
    if(v.part<.999 || m._enSelle()) refuser("aller attend un départ à pied");
    const distance=()=>Math.hypot(x-v.x,y-v.y), limite=Math.min(120, 21+distance()/.8);
    if(distance()>.38) tourner(Math.atan2(y-v.y,x-v.x), -6*RAD);
    for(let n=0;n<limite*frequence;n++) {
      v=vue();
      const d=distance();
      if(d<.039) break;
      const cap=v.cap-Math.atan2(y-v.y,x-v.x), effort=Math.min(1,d*2.7);
      marcher(Math.cos(cap)*effort, Math.sin(cap)*effort, vite && d>.9);
      pas(1/frequence);
    }
    marcher(0,0); attendre(.32); v=vue();
    if(distance()>.19) refuser(`arrêt à ${distance().toFixed(2)} m du repère`);
  }
  function rouler(x,y) {
    if(!m._enSelle()) refuser("rouler attend la selle");
    let v=vue(), allure=0;
    const distance=()=>Math.hypot(x-v.x,y-v.y), limite=6+distance()/.9;
    for(let t=0;distance()>.55;t+=1/frequence) {
      if(t>limite) refuser(`vélo arrêté à ${distance().toFixed(2)} m du repère`);
      const a=reste(Math.atan2(y-v.y,x-v.x)-v.cap);
      marcher(Math.abs(a)<.5 || allure<1.15 ? 1 : allure>1.5 ? -1 : 0, a>.06?-1:a<-.06?1:0);
      pas(1/frequence);
      const u=vue(); allure=Math.hypot(u.x-v.x,u.y-v.y)*frequence; v=u;
    }
    marcher(0,0);
  }
  function rejoindre(i, attendu) {
    let t=0;
    for(;t<60 && !lire().verbe.includes(attendu);t+=1/frequence) {
      const v=vue(), [qx,qy,qz]=m.HEAPF64.subarray(m._place(i)/8, m._place(i)/8+3);
      const a=Math.atan2(qy-v.y,qx-v.x), z=Math.atan2(qz+1.5-v.z,Math.hypot(qx-v.x,qy-v.y));
      m._regarder(entre(-.05,.05,reste(v.cap-a))/2.4, entre(-.03,.03,v.site-z)/2.4);
      marcher(Math.hypot(qx-v.x,qy-v.y)>1.3?1:0, 0);
      pas(1/frequence);
    }
    marcher(0,0);
    if(t>=60) refuser("habitant jamais rejoint");
  }
  etat("départ");
  for(ligne of texte.split(/\r?\n/)) {
    numero++;
    const [op, ...suite]=ligne.trim().split(/\s+/), n=suite.map(Number), dit=suite.join(" ");
    if(!op || op[0]==="#") continue;
    switch(op) {
      case "pause": attendre(n[0]); continue;
      case "cadence": frequence=entre(12,180,n[0]); continue;
      case "taille": [largeur,hauteur]=n; continue;
      case "descendre": if(!m._descendre()) refuser("descente refusée"); attendre(2.72); break;
      case "remonter": m._remonter(); attendre(2.74); break;
      case "cap": tourner(n[0]*RAD, n[1]*RAD); break;
      case "viser": { const v=vue(), x=n[0]-v.x, y=n[1]-v.y, z=n[2]-v.z; tourner(Math.atan2(y,x), Math.atan2(z,Math.hypot(x,y))); break; }
      case "tourner": m._tourner(n[0],n[1]); attendre(1); break;
      case "aller": case "courir": aller(n[0],n[1],op==="courir"); break;
      case "rouler": rouler(n[0],n[1]); break;
      case "rejoindre": rejoindre(n[0], suite.slice(1).join(" ")); break;
      case "regard": { const e=m._ecartRegard(n[0])/RAD; if(!(e<=n[1])) refuser(`regard à ${e.toFixed(1)}°`); break; }
      case "tenir": marcher(n[0],n[1]); attendre(n[2]); marcher(0,0); break;
      case "agir": if(!m._agir()) refuser("geste refusé"); attendre(.12); break;
      case "retour": if(!m._annuler()) refuser("rien à refermer"); attendre(.85); break;
      case "page": m._feuilleter(n[0]); attendre(.12); break;
      case "verbe": case "titre": if(!lire()[op].includes(dit)) refuser("intitulé différent"); break;
      case "lecture": case "parole": {
        const g=lire();
        if(!g.texte || (op==="parole")!==g.parole || g.page!==n[0] || g.pages!==n[1]) refuser("passage incorrect");
        break;
      }
      case "libre": if(m._page() || m._enSelle()) refuser("geste en cours"); break;
      case "selle": if(!m._enSelle()) refuser("à pied"); break;
      case "position": { const v=vue(); if(Math.hypot(n[0]-v.x,n[1]-v.y)>n[2]) refuser("position différente"); break; }
      case "photo": etat(ligne); await photo(dit, largeur, hauteur); continue;
      case "mesure": for(let i=0;i<entre(1,600,n[0]);i++) pas(1/60); break;
      case "ici": break;
      default: refuser("commande inconnue");
    }
    etat(ligne);
  }
  etat("arrivée");
}
