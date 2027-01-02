// La page d'un lieu à pied : le temps, les mains, les textes. Rien ici n'est propre à un lieu.
import {ouvrir} from "./simulation.js";
import {preparer} from "./encre.js";
import {qualite} from "./qualite.js";
import {sonoriser} from "./son.js";

const $=id=>document.getElementById(id), toile=$("vue"), entrees=window.ricochetEntrees;
const options=new URLSearchParams(location.search), essai=options.has("essai");
const attente=$("attente");
const montrer=(e, oui)=>{ if(e.hidden===oui) e.hidden=!oui; };
const dire=ricochetLangue.dire;
const ecrire=(e, texte)=>{ texte=dire(texte); if(e.textContent!==texte) e.textContent=texte; };

const tactile=()=>matchMedia("(pointer:coarse)").matches && !matchMedia("(any-pointer:fine)").matches;
const lettresDeMarche=()=>entrees.lettres() ? [..."WASD"].map(c=>entrees.libelle("Key"+c)).join(" ") : dire("Z Q S D ou W A S D");

function echec(e) {
  console.error(e);
  attente.hidden=false; attente.classList.remove("fini");
  ecrire(attente.querySelector("strong"), "La visite n’a pas pu commencer");
  attente.querySelector("progress").hidden=true;
  for(const n of ["promesse", "mains"]) montrer($(n), false);
  // Une coupure du réseau n’a qu’un message du navigateur, en anglais.
  ecrire(attente.querySelector(".etat"), !(e instanceof TypeError) && e?.message || "Recharge la page.");
  const a=attente.querySelector("a");
  if(!location.pathname.startsWith("/ricochet/")) a.href="./sortie.html";
  a.hidden=false;
}

async function jouer() {
  const {lieux}=await fetch("./lieux.json").then(r=>r.json());
  const lieu=lieux.find(l=>l.id===options.get("lieu")) ?? lieux[0], id=lieu.id, chemin="./mondes/"+id+"/";
  attente.style.backgroundImage=`linear-gradient(#dfeaf055,#dfeaf055),url("${chemin}vignette.jpg")`;
  const barre=attente.querySelector("progress"), note=attente.querySelector(".etat");
  ecrire(note, "Le décor arrive…");
  // Le nom, le but et les touches se lisent pendant que le décor arrive.
  const annoncer=(fiche, but)=>{
    ecrire(attente.querySelector("strong"), fiche.nom);
    const b=$("promesse"), g=$("mains"); montrer(b, !!but); ecrire(b, but); montrer(g, true);
    g.textContent=(tactile() ? dire("À gauche pour marcher, à droite pour regarder, toucher pour agir") : lettresDeMarche()+dire(" ou flèches pour marcher · ")+dire("souris pour regarder · ")+entrees.libelle("KeyE")+dire(" ou clic pour agir")).replaceAll(" · ", "\u00a0· ");
  };
  const {m, fiche, style, buts}=await ouvrir(id, part=>{ barre.value=.9*part; if(part===1) ecrire(note, "Le dessin se prépare…"); }, annoncer);
  ecrire(attente.querySelector("strong"), fiche.nom);
  document.title=dire(fiche.nom)+" · Ricochet";
  toile.setAttribute("aria-label", dire(fiche.nom)+". "+dire("Échap pour les commandes."));
  const peintre=await preparer(toile, m, fiche, style, part=>{ barre.value=.9+.1*part; });
  const niveau=qualite(peintre.gl, options.has("qualite") ? Number(options.get("qualite")) : undefined);
  const mots=p=>dire(m.UTF8ToString(p));

  // MARK: état de la page
  const touches=new Set();
  let actif=!entrees.ouvert, fige=false, dernier=0, aide=0, conseil=null, avis="", finAvis=0, but="", silence=0;
  // Les touches et le premier but restent lisibles tant que le visiteur n’a pas fait ses premiers pas.
  let accueil=!options.has("maquette"), marche=0;
  // Dans un lieu qui le demande, la fin de l’histoire arrête la pluie en quelques secondes.
  // Une histoire finie le dit aussi, et se rejoue avec R ou le bouton du haut.
  let averse=1, finie=false;
  let prise=null, manche=null, pince=null, tenue=false, tient=false;
  const capture=()=>document.pointerLockElement===toile;
  const axe=(plus, moins)=>Number(plus.some(c=>touches.has(c)))-Number(moins.some(c=>touches.has(c)));
  const allonge=()=>innerWidth/innerHeight;
  // Midi au départ, minuit à la moitié du tour : le même tour que la lumière du dessin.
  const tour=style.palette?.air?.[2] ?? 0, heure=()=>tour>0 ? (12+24*m._heure()/tour)%24 : -1;
  const sons=await sonoriser(id, m, {heure, musique:lieu.musique}).catch(e=>{ console.warn("Le son n’est pas disponible :", e.message); return null; });

  function capturer() {
    if(tactile() || !toile.requestPointerLock || capture()) return;
    // Un navigateur peut refuser juste après Échap. Glisser reste alors possible.
    try { toile.requestPointerLock()?.catch?.(()=>{}); } catch {}
  }
  function relacher() {
    tenue=false;
    if(capture()) document.exitPointerLock();
  }
  function lacher() { touches.clear(); prise=null; pince=null; poserManche(null); dernier=0; }
  function conseiller(s=7) { aide=s; }
  /// Ce qu’il reste à faire se relit au retour de la pause.
  function rappeler() { if(but) { avis=but; finAvis=6; } }

  function finir() { finie=true; finAvis=0; montrer($("rejouer"), true); conseiller(30); }
  function rejouer() { if(finie) location.reload(); }

  // MARK: gestes, avec les mots de l'application
  function agir() { if(m._aPied()) m._agir(); }
  function revenir() {
    if(!m._aPied()) return;
    if(!m._annuler()) changerHauteur();
  }
  function changerHauteur() {
    if(m._aPied()) { m._remonter(); relacher(); } else m._descendre();
    conseiller(9);
  }
  function commandes({libelle, source, marche, zoom}) {
    const l=[], e=libelle("KeyE"), dit=(g, a)=>l.push([dire(g), dire(a)]), fleches=dire("Flèches ou")+" "+marche, valider=e+dire(", Entrée ou clic");
    if(but) dit("À faire", but);
    const regard=source==="souris" ? "Souris" : source==="pave" ? "Pavé tactile" : "Souris ou pavé tactile";
    if(!m._aPied()) {
      dit(fleches, "Tourner la maquette");
      dit("Glisser", "Tourner la maquette");
      dit(zoom+dire(", + ou −"), "Se rapprocher ou reculer");
      dit("Alt et glisser", "Déplacer la vue");
      dit(libelle("KeyC"), "Recentrer");
      dit("Entrée ou double clic", "Descendre à pied");
    } else if(m._page()) {
      const parole=!!m._parole();
      dit("← →", parole ? "Relire ou continuer" : "Tourner les pages");
      dit(valider, parole ? "Continuer, ou saluer à la fin" : "Feuilleter, ou fermer à la fin");
      dit("Retour arrière", parole ? "Terminer la conversation" : "Fermer le livre");
    } else if(m._enSelle()) {
      dit(fleches, "Pédaler, tourner et freiner");
      dit("↓ maintenue", "Reculer après l’arrêt");
      dit(regard, "Regarder autour de soi");
      dit(valider, "Freiner et descendre du vélo");
    } else {
      dit(fleches, "Marcher");
      dit("Maj maintenue", "Courir");
      dit(regard, "Regarder autour de soi");
      dit(valider, "Faire le geste proposé");
      if(m._velo()) dit(e+dire(" ou clic près du vélo"), "Monter en selle");
      dit("Retour arrière", "Se relever, ou remonter si déjà debout");
      dit("Tab", capture() ? "Libérer le pointeur" : "Reprendre le contrôle de la vue");
    }
    if(sons) dit(libelle("KeyM"), sons.actif ? "Couper le son" : "Activer le son");
    if(finie) dit(libelle("KeyR"), "Rejouer l’histoire, après Reprendre");
    dit(libelle("KeyH"), "Revoir le but et les touches");
    dit("Échap", "Reprendre");
    return l;
  }
  window.ricochetJeu={nom:dire(fiche.nom), commandes};
  entrees.profil();   // Une pause ouverte pendant le chargement reçoit la liste complète.

  // MARK: clavier. Les touches de marche gardent leur place, quelle que soit la langue.
  const MARCHE=new Set(["KeyW","KeyA","KeyS","KeyD","ArrowUp","ArrowDown","ArrowLeft","ArrowRight","ShiftLeft","ShiftRight"]);
  addEventListener("keydown", e=>{
    if(!actif || e.metaKey || e.ctrlKey || e.altKey) return;
    const c=e.code, lit=m._aPied() && m._page();
    if(lit && (c==="ArrowLeft" || c==="ArrowRight")) { e.preventDefault(); if(!e.repeat) m._feuilleter(c==="ArrowLeft"?-1:1); return; }
    if(MARCHE.has(c)) { e.preventDefault(); touches.add(c); return; }
    if(["Equal","NumpadAdd","Minus","NumpadSubtract"].includes(c) || e.key==="+" || e.key==="-") {
      touches.add(c==="Minus" || c==="NumpadSubtract" || e.key==="-" ? "moins" : "plus"); return;
    }
    if(e.target instanceof HTMLButtonElement && (c==="Space" || c==="Enter" || c==="Tab")) return;
    if(c==="Tab" && m._aPied()) { e.preventDefault(); if(!e.repeat) { if(capture()) relacher(); else capturer(); conseiller(); } return; }
    if(e.repeat) return;
    if(c==="KeyE") agir();
    else if(c==="Enter" || c==="NumpadEnter") { if(m._aPied()) agir(); else changerHauteur(); }
    else if(c==="Backspace") { e.preventDefault(); revenir(); }
    else if(c==="KeyC") m._recentrer();
    else if(c==="KeyM") basculerSon();
    else if(c==="KeyR") rejouer();
    else if(c==="F1" || c==="KeyH") { e.preventDefault(); conseiller(); rappeler(); }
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
    if(e.pointerType==="touch" && m._aPied() && !manche && prise?.id!==e.pointerId && e.clientX<innerWidth*.42 && e.clientY>innerHeight*.35 && !m._page()) {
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
    if(!prise.bouge && Math.hypot(e.clientX-prise.x0, e.clientY-prise.y0)<4) return;
    const x=(e.clientX-prise.x)/innerHeight, y=(e.clientY-prise.y)/innerHeight;
    prise.bouge=true; prise.x=e.clientX; prise.y=e.clientY;
    if(m._aPied()) { const k=prise.genre==="touch" ? 1.6 : 1; m._regarder(k*x, k*y); }
    else if(prise.decale) m._glisser(x, y);
    else m._tourner(5*x, 4.4*y);
  });
  function lever(e) {
    if(manche?.id===e.pointerId) { const bref=!manche.bouge && performance.now()-manche.debut<300; poserManche(null); if(bref) agir(); return; }
    if(pince?.id===e.pointerId) { pince=null; return; }
    if(prise?.id!==e.pointerId) return;
    const p=prise; prise=null; pince=null;
    if(e.type==="pointercancel" || p.bouge || p.decale || p.bouton!==0 || !m._aPied()) return;
    // Le premier clic donne la vue au pointeur. Sans cette prise, le clic agit directement.
    const peut=p.genre!=="touch" && toile.requestPointerLock && !m._page() && !tactile();
    if(peut && !tient) capturer(); else agir();
  }
  addEventListener("pointerup", lever);
  addEventListener("pointercancel", lever);
  toile.addEventListener("dblclick", e=>{
    if(!actif || m._aPied()) return;
    if(m._descendreIci(...part(e), allonge())) conseiller(9);
    else { avis="Choisis un endroit dégagé au sol"; finAvis=3; }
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
    // L'annonce arrive parfois en retard sur une machine lente : la prise peut aboutir après la remontée ou la pause.
    if(tient) { tenue=actif && !!m._aPied(); if(tenue) conseiller(5); else document.exitPointerLock(); return; }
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
    sons.basculer(actif);
    ecrire($("son"), sons.actif ? "Son actif" : "Son coupé");
    $("son").setAttribute("aria-pressed", sons.actif);
  }
  $("pause").onclick=()=>entrees.menu(true);
  $("hauteur").onclick=()=>{ changerHauteur(); toile.focus(); };
  $("rejouer").onclick=rejouer;
  $("son").onclick=()=>{ basculerSon(); toile.focus(); };
  $("geste").onclick=()=>{ agir(); toile.focus(); };
  $("livre").querySelector("button").onclick=()=>{ agir(); toile.focus(); };
  montrer($("son"), !!sons);
  if(document.fullscreenEnabled) {
    montrer($("plein"), true);
    $("plein").onclick=()=>{ if(document.fullscreenElement) document.exitFullscreen(); else document.documentElement.requestFullscreen().catch(()=>{}); toile.focus(); };
    document.addEventListener("fullscreenchange", ()=>ecrire($("plein"), document.fullscreenElement ? "Fenêtre" : "Plein écran"));
  }
  addEventListener("ricochet-menu", e=>{
    actif=!e.detail; tenue=false; lacher(); sons?.pause(!actif);
    if(actif) { if(m._aPied()) { capturer(); rappeler(); } toile.focus({preventScroll:true}); requestAnimationFrame(image); }
  });
  addEventListener("ricochet-clavier", lacher);
  addEventListener("blur", lacher);
  document.addEventListener("visibilitychange", ()=>{ if(document.hidden && actif && !essai) entrees.menu(true); });
  toile.addEventListener("webglcontextlost", e=>{ e.preventDefault(); actif=false; echec(Error("La carte graphique a été reprise par une autre application. Recharge la page pour revenir.")); });

  // MARK: textes de l'instant
  function textes(dt) {
    const pied=!!m._aPied(), page=pied ? m._page() : 0, e=entrees.libelle("KeyE");
    montrer($("livre"), page>0);
    if(page) {
      const parole=!!m._parole(), derniere=page===m._pages(), livre=$("livre");
      livre.className=parole ? "parole" : "page";
      ecrire(livre.querySelector("h2"), mots(m._titre()));
      ecrire(livre.querySelector("p"), mots(m._passage()));
      ecrire(livre.querySelector("footer span"), parole ? "" : page+dire(" sur ")+m._pages());
      ecrire(livre.querySelector("footer button"), (tactile() ? dire("Toucher") : e+dire(" ou clic"))+dire(parole ? derniere ? " pour saluer" : " pour continuer" : derniere ? " pour refermer" : " pour tourner la page"));
    }
    const verbe=pied && !page ? mots(m._verbe()) : "";
    montrer($("geste"), !!verbe);
    if(verbe) { ecrire($("geste").lastElementChild, verbe); ecrire($("geste").firstElementChild, tactile() ? "•" : e); }
    finAvis-=dt;
    const parle=m.UTF8ToString(m._dit());
    if(buts.has(parle)) { if(!finie && !buts.get(parle)) finir(); if(but!==parle) accueil&&=!but; but=buts.get(parle) ? parle : ""; }
    if(accueil) {
      if(axe(["KeyW","ArrowUp","KeyD","ArrowRight"],[]) || axe(["KeyS","ArrowDown","KeyA","ArrowLeft"],[]) || manche?.bouge) marche+=dt;
      if(!pied || page || marche>1.2) accueil=false;
      aide=Math.max(aide, 4); avis=but; finAvis=4;
    }
    // Sans rien faire d’utile pendant un moment, on relit le but.
    silence=parle || page || finAvis>0 || !pied ? 0 : silence+dt;
    if(silence>25) { silence=0; rappeler(); }
    const dit=finAvis>0 && !page ? avis : pied && !page ? dire(parle) : "";
    montrer($("dit"), !!dit); ecrire($("dit"), dit);
    aide-=dt;
    const voir=aide>0 && !page;
    if(voir) {
      const marche=lettresDeMarche();
      conseil=tactile()
        ? pied ? "À gauche pour marcher, à droite pour regarder, toucher pour agir" : "Glisse pour tourner · Descendre pour marcher"
        : pied ? marche+dire(" ou flèches pour marcher · ")+(capture() ? "" : dire("clique dans l’image pour regarder · "))+e+dire(" ou clic pour agir · Échap pour les commandes")
               : "Glisse pour tourner · Double clic ou Entrée pour descendre · Échap pour les commandes";
      if(finie && pied) conseil=dire("Fin de l’histoire · ")+(tactile() ? "" : entrees.libelle("KeyR")+dire(" pour la rejouer · "))+dire("tu peux rester te promener");
      ecrire($("aide"), dire(conseil).replaceAll(" · ", "\u00a0· "));
    }
    montrer($("aide"), voir);
    ecrire($("hauteur"), pied ? "Remonter" : "Descendre");
    toile.classList.toggle("sol", pied);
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
    const ratio=Math.min(devicePixelRatio || 1, 2), r=niveau.regler(innerWidth, innerHeight);
    const l=Math.round(innerWidth*Math.min(ratio, Math.max(1, r.densite))), h=Math.round(innerHeight*Math.min(ratio, Math.max(1, r.densite)));
    if(toile.width!==l || toile.height!==h) { toile.width=l; toile.height=h; }
    peintre.dessiner(r.l, r.h, r.densite, {...r, averse});
  }
  function image(t) {
    if(!actif || fige) return;
    const vrai=dernier ? (t-dernier)/1000 : 0, dt=Math.min(.12, Math.max(0, vrai));
    dernier=t;
    const n=Math.max(1, Math.ceil(dt*60-.25));
    if(dt) for(let i=0;i<n;i++) avancer(dt/n);
    if(finie && averse>0 && fiche.eclaircie>0) { averse=Math.max(0, averse-dt/fiche.eclaircie); sons?.pleuvoir(averse); }
    sons?.suivre(dt);
    m._oublierEvenements();
    peindre();
    // Une machine lente avance le lieu par petits pas. Les textes, eux, suivent la montre.
    textes(Math.min(1, vrai));
    if(vrai) niveau.suivre(vrai);
    requestAnimationFrame(image);
  }
  m._avancer(0, 0, 0, false);
  if(!options.has("maquette")) m._descendre();
  but=[...buts].find(([, reste])=>reste)?.[0] ?? "";
  conseiller(12);
  peindre(); textes(0);
  montrer($("barre"), true);
  attente.classList.add("fini");
  setTimeout(()=>{ attente.hidden=true; }, 600);
  toile.focus({preventScroll:true});
  if(essai) window.ricochetEssai={m, peintre, niveau, sons, peindre, textes, figer(oui) { fige=oui; if(!oui) { dernier=0; requestAnimationFrame(image); } }, conseiller};
  requestAnimationFrame(image);
}
jouer().catch(echec);
