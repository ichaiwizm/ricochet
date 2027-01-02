// Jouer une partie écrite, avec les seuls gestes de la page : cliquer, glisser, attendre et regarder.
// Le même fichier conduit le moteur seul dans Node et la page dans un navigateur.

/// `hote` : clic(x,y), appui(x,y), glisser(x,y), lever(x,y), pas(dt), allonge(), photo(nom), noter(ligne).
/// Les places sont en parts de l'image. Rend le nombre d'étapes.
export async function partie(m, texte, hote) {
  const mots=p=>m.UTF8ToString(p), PAS=1/60;
  let numero=0, ligne="", temps=0;
  const refuser=quoi=>{ const r=regle(); throw Error(`ligne ${numero} (« ${ligne} ») ${quoi}. À l'écran : ${r.titre} · ${r.phrase}`); };
  const regle=()=>{
    m._regle(hote.allonge(), false);
    const n=m._nombreReperes(), ou=m._reperes()/4, r=m.HEAPF32.slice(ou, ou+5*n), reperes=[];
    for(let i=0;i<n;i++) reperes.push({x:r[5*i], y:r[5*i+1], aspect:r[5*i+3]});
    return {titre:mots(m._titre()), phrase:mots(m._phrase()), reperes};
  };
  const attendre=async s=>{ for(let n=Math.max(1, Math.round(s/PAS));n>0;n--) { await hote.pas(PAS); temps+=PAS; } };
  const clic=async(x=.5, y=.5)=>{ await hote.clic(x, y); await attendre(.05); };
  const dernier=()=>regle().reperes.at(-1) ?? refuser("aucun repère");
  const jusque=async(vrai, limite, quoi)=>{ const t=temps; while(!vrai()) { if(temps-t>limite) refuser(quoi); await attendre(PAS); } };
  const dit=mots=>{ const r=regle(); return mots.split("|").some(mot=>r.titre.includes(mot) || r.phrase.includes(mot)); };
  function projeter(x, y, z) {
    const v=m.HEAPF64.slice(m._position()/8, m._position()/8+7), d=[x-v[0], y-v[1], z-v[2]];
    const f=v.slice(3, 6);
    const h=Math.hypot(f[0], f[1]), fond=d[0]*f[0]+d[1]*f[1]+d[2]*f[2];
    if(fond<.02 || h<.01) refuser("le point est derrière la vue");
    const k=.5/(fond*Math.tan(v[6]/2));
    const u=.5+(d[0]*f[1]-d[1]*f[0])/h*k/hote.allonge(), t=.5-(d[2]*h-f[2]*(f[0]*d[0]+f[1]*d[1])/h)*k;
    if(!(u>0 && u<1 && t>0 && t<1)) refuser(`le point sort de l'image (${u.toFixed(2)}, ${t.toFixed(2)})`);
    return [u, t];
  }
  // La place d'un objet suivi et sa vitesse, comme l'œil les lit.
  const suivis=new Map();
  function objet(cle) {
    if(!suivis.has(cle)) {
      const o=new TextEncoder().encode(cle+"\0"), ou=m._malloc(o.length);
      m.HEAPU8.set(o, ou); suivis.set(cle, m._attacher(ou, 1)); m._free(ou);
      if(suivis.get(cle)<0) refuser(cle+" ne se suit pas");
    }
    const ou=m._suivi(suivis.get(cle))/8;
    return [...m.HEAPF64.slice(ou, ou+3)];
  }
  // Le taxi tourne sur deux droites et deux boucles. On passe quand il a plus de trente mètres à faire.
  function taxiLoin(x, y) {
    const DROIT=36, DEMI=Math.PI*1.85, TOUR=2*(DROIT+DEMI), [u, v]=objet("traverse/taxi");
    const s=v>27 ? TOUR-.5*DEMI : v<-9 ? DROIT+.5*DEMI : u>0 ? 27-v : DROIT+DEMI+v+9;
    const reste=((x>0 ? 27-y : DROIT+DEMI+y+9)-s+2*TOUR)%TOUR;
    return reste>30 && reste<TOUR-6;
  }
  // Un glissement parcourt la même distance sur un écran étroit que sur un écran large.
  let debut=0;
  const large=x=>debut+(Number(x)-debut)*Math.max(1, 1.6/hote.allonge());
  const verbes={
    async pause(ms) { await attendre(ms/1000); },
    async photo(nom) { const r=regle(); hote.noter?.(`${temps.toFixed(1)} s  ${nom}  ${r.titre} · ${r.phrase}`); await hote.photo?.(nom); },
    async clic(x, y) { if(x==="signe") { const r=dernier(); await clic(r.x, r.y); } else await clic(Number(x), Number(y)); },
    async appui(x, y) { debut=Number(x); await hote.appui(debut, Number(y)); },
    async glisser(x, y) { await hote.glisser(large(x), Number(y)); await attendre(PAS); },
    async lever(x, y) { await hote.lever(large(x), Number(y)); },
    async viser(x, y, z) { await clic(...projeter(Number(x), Number(y), Number(z))); },
    async aspect(n) { const r=regle().reperes.find(r=>r.aspect===Number(n)) ?? refuser("repère absent"); await clic(r.x, r.y); },
    async attendre(mot, s) { await jusque(()=>dit(mot), Number(s), "jamais lu"); },
    async verifier(...mot) { if(!dit(mot.join(" "))) refuser("la consigne attendue manque"); },
    async suivre(mot, s) {
      const t=temps;
      while(!regle().titre.includes(mot)) {
        if(temps-t>Number(s)) refuser("jamais atteint");
        const r=regle().reperes.at(-1);
        if(r) { await clic(r.x, r.y); await attendre(1.3); } else await attendre(.15);
      }
    },
// Un clic envoie le cadre à la rencontre de la comète. Dès qu'elle y entre, la main la ramène au centre.
    async cadrer() {
      const t=temps; let corrige=0;
      while(!dit("Maintenant")) {
        if(temps-t>30) refuser("comète jamais cadrée");
        if(dit("Glisse") || dit("Clique une fois")) { await clic(); corrige=temps+1.6; }
        else if((dit("Elle entre") || dit("Presque")) && temps>corrige) {
          const cadre=regle().reperes.find(r=>r.aspect===9), [x, y]=projeter(...objet("ciel/deux_fils"));
          if(cadre) { const u=.5-(x-cadre.x)/1.93, v=.6-(y-cadre.y)/1.7; await hote.appui(.5, .6); await hote.glisser(u, v); await attendre(PAS); await hote.lever(u, v); corrige=temps+.3; }
        }
        await attendre(PAS);
      }
    },
    async freiner(mot, s) {
      const t=temps;
      while(!regle().titre.includes(mot)) {
        if(temps-t>Number(s)) refuser("terminus jamais atteint");
        const f=regle().phrase;
        if(f.startsWith("Arr") && f.includes("Clique")) { await attendre(.9); await clic(); await attendre(.6); }
        else if(f.startsWith("Freine maintenant")) { await attendre(.18); await clic(); await attendre(.45); }
        else await attendre(.04);
      }
    },
    async sonner(mot, s) {
      const t=temps;
      while(!regle().phrase.startsWith(mot)) {
        if(temps-t>Number(s)) refuser("air jamais fini");
        const r=regle().reperes.find(r=>r.aspect===4);
        if(r) { await clic(r.x, r.y); await attendre(.26); } else await attendre(PAS);
      }
    },
    async gonfler(bar) {
      await jusque(()=>regle().phrase.includes("ouvrir l’air"), 10, "la pompe n'est pas prête");
      const bars=()=>Number((regle().titre.match(/(\d+,\d+|\d+) bar/)?.[1]??"0").replace(",", "."));
      // Le premier clic peut tomber pendant que le pneu précédent s'en va.
      for(let i=0;i<4;i++) { await attendre(.5); const avant=bars(); await clic(); await attendre(.15); if(bars()>avant) break; }
      await jusque(()=>bars()>=Number(bar)-.12, 12, "pression jamais atteinte");
      await clic();
    },
    // Une voie puis un refuge, quand le taxi est loin. Un bain ramène au trottoir, on recommence.
    async traverser(...q) {
      const p=q.map(Number);
      for(let essai=0;essai<5;essai++) {
        await jusque(()=>taxiLoin(p[0], p[1]), 40, "le taxi ne laisse jamais passer");
        for(let k=0;k<p.length;k+=2) { await clic(...projeter(p[k], p[k+1], .06)); await attendre(.43); }
        await attendre(.8);
        if(!dit("Splash|trempé")) return;
        await attendre(2.5);
      }
      refuser("cinq bains de suite");
    },
    // D'un refuge au suivant, quand la voie à couper est libre.
    async gagner(x, y, ux, uy) {
      for(let essai=0;essai<9;essai++) {
        await jusque(()=>taxiLoin(Number(ux), Number(uy)), 40, "le taxi ne laisse jamais passer");
        await clic(...projeter(Number(x), Number(y), .06)); await attendre(1.5);
        if(!dit("Splash|trempé")) return;
        await attendre(2);
      }
      refuser("neuf bains de suite");
    },
    // Un seul clic au loin, quand le taxi laisse le temps d'arriver. Un bain ramène au départ, on recommence.
    async envoyer(x, y, ux, uy, mot, s) {
      const t=temps;
      while(!dit(mot)) {
        if(temps-t>Number(s)) refuser("jamais arrivée");
        await attendre(PAS);
        if(!taxiLoin(Number(ux), Number(uy)) || dit("Splash|trempé")) continue;
        await clic(...projeter(Number(x), Number(y), .06)); await attendre(1.2);
      }
    }
  };
  let etapes=0;
  for(const brute of texte.split("\n")) {
    numero++; ligne=brute.split("#")[0].trim();
    if(!ligne) continue;
    const [verbe, ...a]=ligne.split(/\s+/).map(mot=>mot.replaceAll("_", " "));
    if(!Object.hasOwn(verbes, verbe)) refuser("verbe inconnu");
    await verbes[verbe](...a);
    etapes++;
  }
  return {etapes, temps, ...regle()};
}
