// La page d'un petit monde : le temps, les mains, la consigne. Rien ici n'est propre à un monde.
import {ouvrir} from "./simulation.js";
import {preparer} from "./encre.js";
import {qualite} from "./qualite.js";
import {sonoriser} from "./son.js";
import {reperes} from "./reperes.js";

const $=id=>document.getElementById(id), toile=$("vue"), calque=$("reperes"), entrees=window.ricochetEntrees, {dire, anglais}=window.ricochetLangue;
const options=new URLSearchParams(location.search), essai=options.has("essai");
const attente=$("attente");
const montrer=(e, oui)=>{ if(e.hidden===oui) e.hidden=!oui; };
const ecrire=(e, texte)=>{ if(e.textContent!==texte) e.textContent=texte; };

function echec(e) {
  console.error(e);
  attente.hidden=false; attente.classList.remove("fini");
  ecrire(attente.querySelector("strong"), dire("Le jeu n’a pas pu s’ouvrir"));
  attente.querySelector("progress").hidden=true;
  ecrire(attente.querySelector("p"), e?.message ? dire(e.message) : dire("Recharge la page."));
  const a=attente.querySelector("a");
  if(!location.pathname.startsWith("/ricochet/")) a.href="./sortie.html"+location.search;
  a.hidden=false;
}

async function jouer() {
  const {mondes}=await fetch("./mondes.json").then(r=>r.json());
  const page=location.pathname.split("/").pop().replace(/\.html$/, "");
  const {id, noms, large=.95}=mondes.find(l=>l.id===(options.get("monde")??page)) ?? mondes[0], nom=noms[anglais ? 1 : 0];
  attente.style.backgroundImage=`linear-gradient(#dfeaf033,#dfeaf033),url("./mondes/${id}/vignette.jpg")`;
  ecrire(attente.querySelector("strong"), nom);
  document.title=nom+" · Ricochet";
  toile.setAttribute("aria-label", nom+". "+dire("Échap pour les commandes."));
  const barre=attente.querySelector("progress"), note=attente.querySelector("p");
  ecrire(note, dire("Le décor arrive…"));
  const {m, fiche, style}=await ouvrir(id, part=>{ barre.value=.9*part; if(part===1) ecrire(note, dire("Le dessin se prépare…")); });
  const peintre=await preparer(toile, m, fiche, style, part=>{ barre.value=.9+.1*part; });
  const niveau=qualite(peintre.gl, options.has("qualite") ? Number(options.get("qualite")) : undefined);
  const mots=p=>auDoigt(m.UTF8ToString(p)), dessus=calque.getContext("2d");

  // MARK: état de la page
  const touches=new Set();
  let actif=!entrees.ouvert, fige=false, dernier=0, avis="", finAvis=0;
  let prise=null, manche=null, pince=null, tenue=false, tient=false, souris=null;
  const tactile=()=>matchMedia("(pointer:coarse)").matches && !matchMedia("(any-pointer:fine)").matches;
  // Les consignes parlent de clic. Au doigt, on touche.
  const auDoigt=t=>!tactile() ? t : anglais ? t.replace(/\bClick/g, "Tap").replace(/\bclick/g, "tap") : t.replace(/\b([Cc])lique( sur| dans)?\b/g, (_, c)=>c==="C" ? "Touche" : "touche");
  const capture=()=>document.pointerLockElement===toile;
  const axe=(plus, moins)=>Number(plus.some(c=>touches.has(c)))-Number(moins.some(c=>touches.has(c)));
  const allonge=()=>innerWidth/innerHeight;
  const sons=await sonoriser(id, m).catch(e=>{ console.warn("Le son n’est pas disponible :", e.message); return null; });

  function capturer() {
    if(tactile() || !toile.requestPointerLock || capture()) return;
    // Un navigateur peut refuser juste après Échap. Glisser reste alors possible.
    try { toile.requestPointerLock()?.catch?.(()=>{}); } catch {}
  }
  function relacher() { tenue=false; if(capture()) document.exitPointerLock(); }
  function lacher() { touches.clear(); prise=null; pince=null; poserManche(null); dernier=0; }
  /// Le texte se relit à chaque image : il nomme les mêmes touches que la pause, même si le clavier change entre-temps.
  function prevenir(texte, s) { avis=texte; finAvis=s; }

  const lireAvis=()=>{ if(finAvis>0) ecrire($("avis"), typeof avis==="function" ? avis() : avis); };

  // MARK: gestes. À pied, le centre de l'image vise. De haut, le clic touche ce qu'il désigne.
  const agir=(x=.5, y=.5)=>!!m._agir(x, y, allonge());
  function changerHauteur() {
    if(m._aPied()) { m._remonter(); relacher(); return; }
    m._descendre();
    prevenir(()=>tactile() ? dire("À gauche pour marcher, à droite pour regarder, toucher pour agir")
      : dire("{m} ou flèches pour marcher, {e} pour agir, Échap pour les commandes", {m:lettres(), e:entrees.libelle("KeyE")}), 8);
  }
  const lettres=()=>entrees.lettres() ? [..."WASD"].map(c=>entrees.libelle("Key"+c)).join(" ") : dire("Z Q S D ou W A S D");
  function commandes({libelle, source, marche, zoom}) {
    const l=[], e=libelle("KeyE"), dit=(g, a, v)=>l.push([dire(g, v), dire(a)]);
    if(tactile()) {
      if(!m._aPied()) {
        dit("Toucher un repère ou un objet", "Jouer");
        dit("Glisser", "Tourner autour du monde");
        dit("Écarter deux doigts", "Se rapprocher ou reculer");
        dit("Descendre", "Descendre à pied");
      } else {
        dit("Glisser à gauche", "Marcher");
        dit("Glisser à droite", "Regarder autour de soi");
        dit("Toucher", "Agir sur ce que tu regardes");
        dit("Remonter", "Revoir le monde de haut");
      }
      return l;
    }
    if(!m._aPied()) {
      dit("Clic sur un repère ou un objet", "Jouer");
      dit("Glisser", "Tourner autour du monde");
      dit("Flèches ou {m}", "Tourner autour du monde", {m:marche});
      dit("{z}, + ou −", "Se rapprocher ou reculer", {z:zoom});
      dit("Alt et glisser", "Déplacer la vue");
      l.push([libelle("KeyC"), dire("Recentrer")]);
      dit("Entrée ou double clic", "Descendre à pied");
    } else {
      dit("{e}, Entrée ou clic", "Agir sur ce que tu regardes", {e});
      dit("Flèches ou {m}", "Marcher", {m:marche});
      dit("Maj maintenue", "Courir");
      dit(source==="souris" ? "Souris" : source==="pave" ? "Pavé tactile" : "Souris ou pavé tactile", "Regarder autour de soi");
      dit("Retour arrière", "Revoir le monde de haut");
      dit("Tab", capture() ? "Libérer le pointeur" : "Reprendre le contrôle de la vue");
    }
    if(sons) l.push([libelle("KeyM"), dire(sons.actif ? "Couper le son" : "Activer le son")]);
    dit("Échap", "Reprendre");
    return l;
  }
  window.ricochetJeu={nom, commandes};

  // MARK: clavier. Les touches de marche gardent leur place, quelle que soit la langue.
  const MARCHE=new Set(["KeyW","KeyA","KeyS","KeyD","ArrowUp","ArrowDown","ArrowLeft","ArrowRight","ShiftLeft","ShiftRight"]);
  addEventListener("keydown", e=>{
    if(!actif || e.metaKey || e.ctrlKey || e.altKey) return;
    const c=e.code;
    if(MARCHE.has(c)) { e.preventDefault(); touches.add(c); return; }
    if(["Equal","NumpadAdd","Minus","NumpadSubtract"].includes(c) || e.key==="+" || e.key==="-") {
      touches.add(c==="Minus" || c==="NumpadSubtract" || e.key==="-" ? "moins" : "plus"); return;
    }
    if(e.target instanceof HTMLButtonElement && (c==="Space" || c==="Enter" || c==="Tab")) return;
    if(c==="Tab" && m._aPied()) { e.preventDefault(); if(!e.repeat) { if(capture()) relacher(); else capturer(); } return; }
    if(e.repeat) return;
    if(c==="KeyE") { if(m._aPied()) agir(); }
    else if(c==="Enter" || c==="NumpadEnter") { if(m._aPied()) agir(); else changerHauteur(); }
    else if(c==="Backspace") { e.preventDefault(); if(m._aPied()) changerHauteur(); }
    else if(c==="KeyC") m._recentrer();
    else if(c==="KeyM") basculerSon();
  });
  addEventListener("keyup", e=>{
    touches.delete(e.code);
    if(/^(Equal|Minus|Numpad(Add|Subtract))$/.test(e.code) || e.key==="+" || e.key==="-") { touches.delete("plus"); touches.delete("moins"); }
  });

  // MARK: pointeur. Capturé il regarde, libre il glisse. Un clic suffit toujours.
  const part=e=>[e.clientX/innerWidth, e.clientY/innerHeight];
  function poserManche(p) {
    if(!p) { manche?.el.remove(); manche=null; return; }
    const el=document.createElement("div");
    el.id="manche"; el.append(document.createElement("i"));
    el.style.left=p.x+"px"; el.style.top=p.y+"px";
    document.body.append(el);
    manche={...p, el, avant:0, cote:0};
  }
  toile.addEventListener("contextmenu", e=>e.preventDefault());
  toile.addEventListener("pointerdown", e=>{
    if(!actif) return;
    toile.focus({preventScroll:true});
    if(capture()) { if(e.button===0) agir(); return; }
    toile.setPointerCapture?.(e.pointerId);
    if(e.pointerType==="touch" && m._aPied() && !manche && prise?.id!==e.pointerId && e.clientX<innerWidth*.42 && e.clientY>innerHeight*.35) {
      poserManche({id:e.pointerId, x:e.clientX, y:e.clientY, debut:performance.now()}); return;
    }
    if(prise) {
      if(e.pointerType==="touch" && !m._aPied() && !pince) pince={id:e.pointerId, x:e.clientX, y:e.clientY, d:Math.hypot(e.clientX-prise.x, e.clientY-prise.y)};
      return;
    }
    prise={id:e.pointerId, x:e.clientX, y:e.clientY, x0:e.clientX, y0:e.clientY, decale:e.button===2 || e.altKey, bouge:false, genre:e.pointerType, bouton:e.button};
  });
  addEventListener("pointermove", e=>{
    if(!actif) return;
    souris=e.pointerType==="touch" || capture() ? null : part(e);
    // Certains navigateurs annoncent un bond en prenant le pointeur. Il ne vient pas de la main.
    if(capture()) { if(Math.hypot(e.movementX, e.movementY)<innerHeight*.45) m._regarder(e.movementX/innerHeight, e.movementY/innerHeight); return; }
    if(manche?.id===e.pointerId) {
      let x=(e.clientX-manche.x)/52, y=(e.clientY-manche.y)/52; const r=Math.max(1, Math.hypot(x, y));
      x/=r; y/=r; manche.cote=x; manche.avant=-y; manche.bouge||=Math.hypot(x,y)>.15;
      manche.el.firstChild.style.transform=`translate(${33*x}px,${33*y}px)`; return;
    }
    if(pince && (e.pointerId===pince.id || e.pointerId===prise?.id)) {
      const q=e.pointerId===pince.id ? pince : prise; q.x=e.clientX; q.y=e.clientY;
      const d=Math.hypot(pince.x-prise.x, pince.y-prise.y);
      if(d>10) m._zoomer(pince.d/d, (pince.x+prise.x)/2/innerWidth, (pince.y+prise.y)/2/innerHeight, allonge());
      pince.d=d; prise.bouge=true; return;
    }
    if(prise?.id!==e.pointerId) return;
    if(!prise.bouge && Math.hypot(e.clientX-prise.x0, e.clientY-prise.y0)<(prise.genre==="touch" ? 9 : 5)) return;
    const x=(e.clientX-prise.x)/innerHeight, y=(e.clientY-prise.y)/innerHeight;
    prise.bouge=true; prise.x=e.clientX; prise.y=e.clientY;
    if(m._aPied()) { const k=prise.genre==="touch" ? 1.6 : 1; m._regarder(k*x, k*y); }
    else if(prise.decale) m._glisser(x, y);
    else m._tourner(5*x, 4.4*y);
  });
  function lever(e) {
    if(manche?.id===e.pointerId) { const bref=!manche.bouge && performance.now()-manche.debut<300; poserManche(null); if(bref) agir(...part(e)); return; }
    if(pince?.id===e.pointerId) { pince=null; return; }
    if(prise?.id!==e.pointerId) return;
    const p=prise; prise=null; pince=null;
    if(e.type==="pointercancel" || p.bouge || p.decale || p.bouton!==0) return;
    if(agir(...part(e)) || !m._aPied()) return;
    // À pied, un clic dans le vide donne la vue au pointeur. Sans cette prise, il vise au centre.
    if(p.genre!=="touch" && toile.requestPointerLock && !tactile() && !tient) capturer(); else agir();
  }
  addEventListener("pointerup", lever);
  addEventListener("pointercancel", lever);
  toile.addEventListener("dblclick", e=>{
    if(!actif || m._aPied() || m._survol(...part(e), allonge())) return;
    if(!m._descendreIci(...part(e), allonge())) prevenir(dire("Choisis un endroit dégagé au sol"), 3);
  });
  toile.addEventListener("wheel", e=>{
    if(!actif) return;
    e.preventDefault();
    const d=e.deltaY*(e.deltaMode===1 ? 18 : 1), x=e.deltaX*(e.deltaMode===1 ? 18 : 1);
    if(m._aPied()) { if(!entrees.molette(e) && !e.ctrlKey) m._regarder(-x/innerHeight*.9, -d/innerHeight*.9); }
    else m._zoomer(Math.exp(Math.max(-.3, Math.min(.3, d*(e.ctrlKey ? .012 : .0022)))), ...part(e), allonge());
  }, {passive:false});
  document.addEventListener("pointerlockchange", ()=>{
    tient=capture();
    // L'annonce arrive parfois en retard, sur une machine lente : la prise demandée à pied peut aboutir après la remontée ou la pause.
    if(tient) { tenue=actif && !!m._aPied(); if(!tenue) document.exitPointerLock(); return; }
    touches.clear();
    const perdue=tenue;
    tenue=false;
    if(!perdue || entrees.ouvert || !document.hasFocus()) return;
    // Le navigateur garde Échap pour lui quand il rend le pointeur : c'est une demande de pause.
    setTimeout(()=>{ if(!entrees.ouvert && m._aPied()) entrees.menu(true); }, 60);
  });
  // Une prise refusée laisse glisser et cliquer : la page n'insiste pas.
  document.addEventListener("pointerlockerror", ()=>{ if(!capture()) { tient=true; setTimeout(()=>{ tient=capture(); }, 1600); } });

  // MARK: boutons
  function basculerSon() {
    if(!sons) return;
    sons.basculer();
    ecrire($("son"), dire(sons.actif ? "Son actif" : "Son coupé"));
    $("son").setAttribute("aria-pressed", sons.actif);
  }
  $("pause").onclick=()=>entrees.menu(true);
  $("hauteur").onclick=()=>{ changerHauteur(); toile.focus(); };
  $("son").onclick=()=>{ basculerSon(); toile.focus(); };
  montrer($("son"), !!sons);
  if(document.fullscreenEnabled) {
    montrer($("plein"), true);
    $("plein").onclick=()=>{ if(document.fullscreenElement) document.exitFullscreen(); else document.documentElement.requestFullscreen().catch(()=>{}); toile.focus(); };
    document.addEventListener("fullscreenchange", ()=>ecrire($("plein"), dire(document.fullscreenElement ? "Fenêtre" : "Plein écran")));
  }
  addEventListener("ricochet-menu", e=>{
    actif=!e.detail; tenue=false; lacher(); sons?.pause(!actif);
    if(actif) { if(m._aPied()) capturer(); toile.focus({preventScroll:true}); requestAnimationFrame(image); }
  });
  addEventListener("ricochet-clavier", ()=>{ lacher(); lireAvis(); });
  addEventListener("blur", lacher);
  document.addEventListener("visibilitychange", ()=>{ if(document.hidden && actif && !essai) entrees.menu(true); });
  toile.addEventListener("webglcontextlost", e=>{ e.preventDefault(); actif=false; echec(Error("La carte graphique a été reprise par une autre application. Recharge la page.")); });

  // MARK: consigne et repères
  function textes(dt) {
    m._regle(allonge(), anglais);
    const titre=mots(m._titre()), phrase=mots(m._phrase()), c=$("consigne"), pied=!!m._aPied();
    montrer(c, !!titre || !!phrase);
    ecrire(c.firstElementChild, titre); ecrire(c.lastElementChild, phrase);
    c.classList.toggle("haut", !!m._enHaut());
    finAvis-=dt;
    montrer($("avis"), finAvis>0); lireAvis();
    ecrire($("hauteur"), dire(pied ? "Remonter" : "Descendre"));
    toile.classList.toggle("sol", pied);
    toile.classList.toggle("objet", !!souris && !prise && !!m._survol(...souris, allonge()));
    const r=Math.min(devicePixelRatio || 1, 2), l=Math.round(innerWidth*r), h=Math.round(innerHeight*r);
    if(calque.width!==l || calque.height!==h) { calque.width=l; calque.height=h; }
    dessus.setTransform(r, 0, 0, r, 0, 0); dessus.clearRect(0, 0, innerWidth, innerHeight);
    const n=m._nombreReperes(), ou=m._reperes()/4;
    const viseur=pied && !!m._pose();
    calque.style.visibility=n || viseur ? "" : "hidden";
    if(n) reperes(dessus, m.HEAPF32.subarray(ou, ou+5*n), innerWidth, innerHeight);
    if(viseur) { dessus.beginPath(); dessus.arc(innerWidth/2, innerHeight/2, 3, 0, 7); dessus.fillStyle="#fffffee6"; dessus.strokeStyle="#141d27ac"; dessus.lineWidth=1.5; dessus.fill(); dessus.stroke(); }
  }

  // MARK: le temps
  function avancer(dt) {
    const avant=axe(["KeyW","ArrowUp"],["KeyS","ArrowDown"]), cote=axe(["KeyD","ArrowRight"],["KeyA","ArrowLeft"]);
    if(m._aPied()) m._avancer(dt, manche?.avant || avant, manche?.cote || cote, touches.has("ShiftLeft") || touches.has("ShiftRight") || Math.hypot(manche?.avant??0, manche?.cote??0)>.97);
    else {
      if(avant || cote) m._tourner(cote*dt, avant*dt);
      const z=axe(["plus"],["moins"]);
      if(z) m._zoomer(Math.exp(-1.2*z*dt), .5, .5, allonge());
      m._avancer(dt, 0, 0, false);
    }
  }
  function peindre() {
    m._cadrer(allonge(), large);
    const ratio=Math.min(devicePixelRatio || 1, 2), r=niveau.regler(innerWidth, innerHeight);
    const l=Math.round(innerWidth*Math.min(ratio, Math.max(1, r.densite))), h=Math.round(innerHeight*Math.min(ratio, Math.max(1, r.densite)));
    if(toile.width!==l || toile.height!==h) { toile.width=l; toile.height=h; }
    peintre.dessiner(r.l, r.h, r.densite, r);
  }
  function passer(dt) {
    const n=Math.max(1, Math.ceil(dt*60-.25));
    if(dt) for(let i=0;i<n;i++) avancer(dt/n);
    sons?.suivre(dt);
    m._oublierBruits();
    retenir();
  }
  function image(t) {
    if(!actif || fige) return;
    const vrai=dernier ? (t-dernier)/1000 : 0, dt=Math.min(.12, Math.max(0, vrai));
    dernier=t;
    passer(dt);
    peindre();
    textes(dt);
    if(vrai) niveau.suivre(vrai);
    requestAnimationFrame(image);
  }
  // MARK: les meilleurs résultats, gardés par ce navigateur
  const CLE="ricochet-records", combien=m._nombreSouvenirs();
  let garde="";
  const lireRecords=()=>{ try { const r=JSON.parse(localStorage.getItem(CLE)); return r && typeof r==="object" ? r : {}; } catch { return {}; } };
  const relever=()=>JSON.stringify(Array.from({length:combien}, (_, i)=>m._souvenir(i)));
  function retenir() {
    const ici=relever();
    if(ici===garde) return;
    garde=ici;
    // Un navigateur peut refuser sa mémoire : la partie continue sans elle.
    try { localStorage.setItem(CLE, JSON.stringify({...lireRecords(), [id]:JSON.parse(ici)})); } catch {}
  }
  const connus=lireRecords()[id];
  if(Array.isArray(connus)) connus.slice(0, combien).forEach((n, i)=>{ if(Number.isInteger(n)) m._rappeler(i, n); });
  garde=relever();
  m._avancer(0, 0, 0, false);
  peindre(); textes(0);
  montrer($("barre"), true);
  attente.classList.add("fini");
  setTimeout(()=>{ attente.hidden=true; }, 600);
  toile.focus({preventScroll:true});
  if(essai) window.ricochetEssai={m, peintre, niveau, sons, passer, peindre, textes, figer(oui) { fige=oui; if(!oui) { dernier=0; requestAnimationFrame(image); } }};
  requestAnimationFrame(image);
}
jouer().catch(echec);
