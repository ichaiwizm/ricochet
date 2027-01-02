// La page de la ruelle : on dirige Sayo, la caméra la suit. Le temps, les mains, les textes.
import {ouvrir} from "./simulation.js";
import {preparer} from "./peintre.js";
import {qualite} from "./qualite.js";
import {sonoriser} from "./son.js";

const {t}=window.ricochetLangue;
const $=id=>document.getElementById(id), toile=$("vue"), entrees=window.ricochetEntrees;
const options=new URLSearchParams(location.search), essai=options.has("essai");
const attente=$("attente");
const montrer=(e, oui)=>{ if(e.hidden===oui) e.hidden=!oui; };
const ecrire=(e, texte)=>{ if(e.textContent!==texte) e.textContent=texte; };

function echec(e) {
  console.error(e);
  attente.hidden=false; attente.classList.remove("fini");
  ecrire(attente.querySelector("strong"), t("ouverture.panne"));
  attente.querySelector("progress").hidden=true;
  ecrire(attente.querySelector("p"), e?.message || t("ouverture.recharger"));
  const a=attente.querySelector("a");
  if(!location.pathname.startsWith("/ricochet/")) a.href="./sortie.html"+location.search;
  a.hidden=false;
}

async function jouer() {
  attente.style.backgroundImage=`linear-gradient(#dfeaf055,#dfeaf055),url("./monde/vignette.jpg")`;
  const barre=attente.querySelector("progress"), note=attente.querySelector("p");
  ecrire(attente.querySelector("strong"), t("nom"));
  ecrire(note, t("ouverture.decor"));
  const {m, fiche, tables}=await ouvrir(part=>{ barre.value=.6*part; if(part>=1) ecrire(note, t("ouverture.peintures")); });
  if(options.has("cote")) tables.cote=Number(options.get("cote"));
  const peintre=await preparer(toile, m, fiche, tables, part=>{ barre.value=.6+.4*part; });
  const niveau=qualite(peintre.gl, options.has("qualite") ? Number(options.get("qualite")) : undefined);
  const sons=await sonoriser(m).catch(e=>{ console.warn("Le son n’est pas disponible :", e.message); return null; });

  // MARK: état de la page
  const touches=new Set();
  let actif=!entrees.ouvert, fige=false, dernier=0, aide=0, accueil=true, marche=0, prise=null, manche=null, tenue=false;
  const tactile=()=>matchMedia("(pointer:coarse)").matches && !matchMedia("(any-pointer:fine)").matches;
  const capture=()=>document.pointerLockElement===toile;
  const axe=(plus, moins)=>Number(plus.some(c=>touches.has(c)))-Number(moins.some(c=>touches.has(c)));
  function capturer() {
    if(tactile() || !toile.requestPointerLock || capture()) return;
    // Un navigateur peut refuser juste après Échap. Glisser reste alors possible.
    try { toile.requestPointerLock()?.catch?.(()=>{}); } catch {}
  }
  function relacher() { tenue=false; if(capture()) document.exitPointerLock(); }
  function lacher() { touches.clear(); prise=null; poserManche(null); dernier=0; }
  function conseiller(s=7) { aide=s; }

  window.ricochetJeu={nom:t("nom"), commandes({libelle, source, marche}) {
    const l=[[t("pause.faire"), t("but")], [t("pause.fleches", {touches:marche}), t("pause.diriger")], [t("pause.maj"), t("pause.presser")],
      [t(source==="souris" ? "pause.souris" : source==="pave" ? "pause.pave" : "pause.sourisOuPave"), t("pause.tourner")],
      ["Tab", t(capture() ? "pause.liberer" : "pause.reprendreVue")]];
    if(sons) l.push([libelle("KeyM"), t(sons.actif ? "pause.couper" : "pause.activer")]);
    l.push([libelle("KeyH"), t("pause.rappeler")]);
    return [...l, [t("pause.echap"), t("pause.reprendre")]];
  }};
  entrees.profil();   // Une pause ouverte pendant le chargement reçoit la liste complète.

  // MARK: clavier. Les touches de marche gardent leur place, quelle que soit la langue.
  const MARCHE=new Set(["KeyW","KeyA","KeyS","KeyD","ArrowUp","ArrowDown","ArrowLeft","ArrowRight","ShiftLeft","ShiftRight"]);
  addEventListener("keydown", e=>{
    if(!actif || e.metaKey || e.ctrlKey || e.altKey) return;
    const c=e.code;
    if(MARCHE.has(c)) { e.preventDefault(); touches.add(c); return; }
    if(e.target instanceof HTMLButtonElement && (c==="Space" || c==="Enter" || c==="Tab")) return;
    if(c==="Tab") { e.preventDefault(); if(!e.repeat) { if(capture()) relacher(); else capturer(); conseiller(); } return; }
    if(e.repeat) return;
    if(c==="KeyM") basculerSon();
    else if(c==="F1" || c==="KeyH") { e.preventDefault(); conseiller(); }
  });
  addEventListener("keyup", e=>touches.delete(e.code));

  // MARK: pointeur. Capturé il regarde, libre il glisse.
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
    if(capture()) return;
    toile.setPointerCapture?.(e.pointerId);
    if(e.pointerType==="touch" && !manche && prise?.id!==e.pointerId && e.clientX<innerWidth*.45) { poserManche({id:e.pointerId, x:e.clientX, y:e.clientY}); return; }
    prise??={id:e.pointerId, x:e.clientX, y:e.clientY, genre:e.pointerType, bouge:false};
  });
  addEventListener("pointermove", e=>{
    if(!actif) return;
    // Certains navigateurs annoncent un bond en prenant le pointeur. Il ne vient pas de la main.
    if(capture()) { if(Math.hypot(e.movementX, e.movementY)<innerHeight*.45) m._regarder(e.movementX/innerHeight, e.movementY/innerHeight); return; }
    if(manche?.id===e.pointerId) {
      let x=(e.clientX-manche.x)/52, y=(e.clientY-manche.y)/52; const r=Math.max(1, Math.hypot(x, y));
      x/=r; y/=r; manche.cote=x; manche.avant=-y; manche.el.firstChild.style.transform=`translate(${33*x}px,${33*y}px)`; return;
    }
    if(prise?.id!==e.pointerId) return;
    if(!prise.bouge && Math.hypot(e.clientX-prise.x, e.clientY-prise.y)<4) return;
    const k=prise.genre==="touch" ? 1.6 : 1;
    m._regarder(k*(e.clientX-prise.x)/innerHeight, k*(e.clientY-prise.y)/innerHeight);
    prise.bouge=true; prise.x=e.clientX; prise.y=e.clientY;
  });
  function lever(e) {
    if(manche?.id===e.pointerId) { poserManche(null); return; }
    if(prise?.id!==e.pointerId) return;
    const p=prise; prise=null;
    if(e.type!=="pointercancel" && !p.bouge && p.genre!=="touch") capturer();
  }
  addEventListener("pointerup", lever);
  addEventListener("pointercancel", lever);
  toile.addEventListener("wheel", e=>{
    if(!actif) return;
    e.preventDefault();
    const k=e.deltaMode===1 ? 18 : 1;
    if(!entrees.molette(e) && !e.ctrlKey) m._regarder(-k*e.deltaX/innerHeight*.9, -k*e.deltaY/innerHeight*.9);
  }, {passive:false});
  document.addEventListener("pointerlockchange", ()=>{
    // L'annonce arrive parfois en retard sur une machine lente : la prise peut aboutir après la pause.
    if(capture()) { tenue=actif; if(!tenue) document.exitPointerLock(); return; }
    touches.clear();
    const perdue=tenue;
    tenue=false;
    if(!perdue || entrees.ouvert || !document.hasFocus()) return;
    // Le navigateur garde Échap pour lui quand il rend le pointeur : c'est une demande de pause.
    setTimeout(()=>{ if(!entrees.ouvert) entrees.menu(true); }, 60);
  });

  // MARK: boutons
  function basculerSon() {
    if(!sons) return;
    sons.basculer();
    ecrire($("son"), t(sons.actif ? "barre.sonActif" : "barre.sonCoupe"));
    $("son").setAttribute("aria-pressed", sons.actif);
  }
  $("pause").onclick=()=>entrees.menu(true);
  $("son").onclick=()=>{ basculerSon(); toile.focus(); };
  montrer($("son"), !!sons);
  if(document.fullscreenEnabled) {
    montrer($("plein"), true);
    $("plein").onclick=()=>{ if(document.fullscreenElement) document.exitFullscreen(); else document.documentElement.requestFullscreen().catch(()=>{}); toile.focus(); };
    document.addEventListener("fullscreenchange", ()=>ecrire($("plein"), t(document.fullscreenElement ? "barre.fenetre" : "barre.plein")));
  }
  addEventListener("ricochet-menu", e=>{
    actif=!e.detail; tenue=false; lacher(); sons?.pause(!actif);
    if(actif) { toile.focus({preventScroll:true}); requestAnimationFrame(image); }
  });
  addEventListener("ricochet-clavier", lacher);
  addEventListener("blur", lacher);
  document.addEventListener("visibilitychange", ()=>{ if(document.hidden && actif && !essai) entrees.menu(true); });
  toile.addEventListener("webglcontextlost", e=>{ e.preventDefault(); actif=false; echec(Error(t("panne.reprise"))); });

  function textes(dt) {
    aide-=dt;
    // Les touches et le but restent lisibles tant que Sayo n’a pas fait ses premiers pas.
    if(accueil) {
      if([...touches].some(c=>!c.startsWith("Shift")) || Math.hypot(manche?.avant??0, manche?.cote??0)>.15) marche+=dt;
      if(marche>1.2) accueil=false;
      aide=Math.max(aide, 4);
    }
    if(aide>0) {
      const marche=entrees.lettres() ? [..."WASD"].map(c=>entrees.libelle("Key"+c)).join("\u00a0") : t("pause.ou");
      ecrire($("aide"), t(tactile() ? "aide.doigts" : capture() ? "aide.tenue" : "aide.libre", {touches:marche}).replaceAll(" · ", "\u00a0· "));
    }
    ecrire($("dit"), t("but"));
    montrer($("dit"), aide>0);
    montrer($("aide"), aide>0);
  }

  // MARK: le temps
  function avancer(dt) {
    const avant=axe(["KeyW","ArrowUp"],["KeyS","ArrowDown"]), cote=axe(["KeyD","ArrowRight"],["KeyA","ArrowLeft"]);
    m._avancer(dt, manche?.avant || avant, manche?.cote || cote, touches.has("ShiftLeft") || touches.has("ShiftRight") || Math.hypot(manche?.avant??0, manche?.cote??0)>.97);
  }
  function peindre() {
    const r=niveau.regler(innerWidth, innerHeight), d=Math.min(Math.min(devicePixelRatio || 1, 2), Math.max(1, r.densite));
    const l=Math.round(innerWidth*d), h=Math.round(innerHeight*d);
    if(toile.width!==l || toile.height!==h) { toile.width=l; toile.height=h; }
    peintre.dessiner(r.l, r.h, r.densite/d, r);
  }
  function image(t) {
    if(!actif || fige) return;
    const vrai=dernier ? (t-dernier)/1000 : 0, dt=Math.min(.12, Math.max(0, vrai));
    dernier=t;
    const n=Math.max(1, Math.ceil(dt*60-.25));
    if(dt) for(let i=0;i<n;i++) avancer(dt/n);
    sons?.suivre(dt);
    peindre();
    // Une machine lente avance la ruelle par petits pas. Les textes, eux, suivent la montre.
    textes(Math.min(1, vrai));
    if(vrai) niveau.suivre(vrai);
    requestAnimationFrame(image);
  }
  m._avancer(0, 0, 0, false);
  conseiller(12);
  peindre(); textes(0);
  montrer($("barre"), true);
  attente.classList.add("fini");
  setTimeout(()=>{ attente.hidden=true; }, 600);
  toile.focus({preventScroll:true});
  if(essai) window.ricochetEssai={m, peintre, niveau, sons, peindre, avancer, textes, touches, figer(oui) { fige=oui; if(!oui) { dernier=0; requestAnimationFrame(image); } }};
  requestAnimationFrame(image);
}
jouer().catch(echec);
