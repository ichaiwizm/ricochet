// La partie : le temps, la caméra, ce qui s'affiche. La glisse, l'image et le son ont chacun leur fichier.
import * as T from "./vendor/three.module.js";
import {skieur, avancer, pilote, doigt, PAS} from "./glisse.js";
import {hauteur, normale, centre, portes, ARRIVEE, DEPART} from "./piste.js";
import {JOUR, defi, coder, decoder, lien, changer, copier} from "./jour.js";
import {SOLEIL, commun} from "./lumiere.js";
import {terrain, traces, gerbes, cristaux, filets} from "./neige.js";
import {ciel, montagnes, village, foret, allee, bords, retour, ombreDuSaut, arrivee, halos} from "./decor.js";
import {allumeur} from "./corps.js";
import {sons} from "./son.js";
const $=id=>document.getElementById(id), {dire, anglais}=window.ricochetLangue, essai=new URLSearchParams(location.search).has("essai"), borne=(x, a, b)=>Math.max(a, Math.min(b, x)), N=portes.length;
const chrono=t=>{ const c=Math.max(0, Math.round(t*100)); return `${c/6000|0}:${String((c/100|0)%60).padStart(2, "0")}${anglais ? "." : ","}${String(c%100).padStart(2, "0")}`; };
const ecart=(x, a="{t} s d’avance", r="{t} s de retard")=>dire(x<=0 ? a : r, {t:Math.abs(x).toFixed(1).replace(".", anglais ? "." : ",")});

const rendu=new T.WebGLRenderer({canvas:$("toile"), antialias:true, powerPreference:"high-performance"}); rendu.shadowMap.enabled=true; rendu.shadowMap.type=T.PCFShadowMap; rendu.info.autoReset=false;
const scene=new T.Scene(), cam=new T.PerspectiveCamera(62, 1, .12, 9000);
const ombre=(cote, taille, loin)=>{ const l=new T.DirectionalLight(0xffffff, 1), o=l.shadow; l.castShadow=true; o.mapSize.set(taille, taille); Object.assign(o.camera, {left:-cote, right:cote, top:cote*.62, bottom:-cote*.62, near:1, far:loin}); o.camera.updateProjectionMatrix(); scene.add(l, l.target); return Object.assign(l, {cote, loin}); };
const pres=ombre(34, 2048, 260), large=ombre(190, 2048, 700); pres.shadow.bias=-.0004; pres.shadow.normalBias=.03; large.shadow.bias=-.0012; large.shadow.normalBias=.2; large.shadow.autoUpdate=false;
const neige=terrain(), trace=traces(), gerbe=gerbes(), cristal=cristaux(), filet=filets(), bois=foret(), lanternes=allee(), but=arrivee(dire("ARRIVÉE")), haie=retour(), dessous=ombreDuSaut(), moi=allumeur(), lueurs=halos(10), vil=village();
scene.add(ciel(), montagnes(), vil, neige, trace, bois, lanternes, bords(), haie, dessous, but, moi.groupe, moi.echarpe, lueurs, gerbe, cristal, filet);
const pixels=[gerbe, cristal, lueurs, vil, lanternes.children.at(-1), but.children.at(-1), haie.children.at(-1)].map(o=>o.material.uniforms.pixels).filter(Boolean);

// Le fantôme du premier passage : un allumeur tranquille, joué d'avance.
function rejouer(soin) { const s=skieur(), l=[]; s.parti=true; for(let i=0;i<20000 && !s.fini;i++) { if(i%6===0) l.push(Math.round(s.x*100), Math.round(-s.z*100)); avancer(s, pilote(s, soin)); s.evenements.length=0; } return {temps:s.temps, trace:l}; }
// Chaque jour a sa piste : ses médailles se règlent sur ce qu’un bon passage y demande.
const MEDAILLES=JOUR ? (t=>[[1.075, "or"], [1.2, "argent"], [1.39, "bronze"]].map(([k, m])=>[Math.ceil(t*k*2)/2, m]))(rejouer(.7).temps) : [[68, "or"], [76, "argent"], [88, "bronze"]];
const CLE=JOUR ? "ricochet-lanternes-jour-1" : "ricochet-lanternes-1", BORNES={centre, depart:DEPART, arrivee:ARRIVEE}, jours=()=>{ const x=JSON.parse(localStorage.getItem(CLE)); return x && typeof x==="object" ? x : {}; };
const recu=JOUR && defi!==null ? decoder(defi, BORNES) : null;
let meilleur=null, rival=rejouer(.05); rival.premier=true; rival.lent=1.16; rival.temps*=rival.lent; rival.devant=1.6;       // un tour tranquille, à la portée d’une première descente
try { const x=JOUR ? decoder(jours()[JOUR], BORNES) : JSON.parse(localStorage.getItem(CLE)); if(x?.temps>20 && Array.isArray(x.trace)) { meilleur=x; rival=x; } } catch { /* Le navigateur peut refuser de garder une marque. */ }
if(recu) rival={...recu, defi:true};       // le passage reçu reste à battre jusqu’au bout, même après un meilleur tour
/// À quel moment le rival passait ici.
// La première lueur part juste devant, pour qu’on la voie, et cette avance fond jusqu’en bas.
const avance=()=>rival.devant ?? 0, versTrace=t=>t+avance()*(1-Math.min(1, t/rival.temps)), versTemps=t=>Math.max(0, (t-avance())/(1-avance()/rival.temps));
function tempsRival(d) { const l=rival.trace; let a=0, b=l.length/2-1; if(d<=l[1]/100) return 0; if(d>=l[2*b+1]/100) return rival.temps; while(b-a>1) { const m=a+b>>1; if(l[2*m+1]/100<=d) a=m; else b=m; } const u=l[2*a+1]/100, v=l[2*b+1]/100; return versTemps((a+(d-u)/Math.max(.01, v-u))*.05*(rival.lent ?? 1)); }
function lieuRival(t) { const l=rival.trace, k=Math.min(versTrace(t)/.05/(rival.lent ?? 1), l.length/2-1.001), i=Math.max(0, k|0), f=k-i; return [(l[2*i]*(1-f)+l[2*i+2]*f)/100, (l[2*i+1]*(1-f)+l[2*i+3]*f)/100]; }

let s=skieur(), etat="accueil", reste=0, avant={x:s.x, y:s.y, z:s.z}, parcours=[], rang=0, allumees=0, son=null, arret=false, secousse=0, roulis=0, finT=0, ratee=-9, souris=null, fov=62, dernierLarge=1e9;
const touches=new Set(), P=new T.Vector3(), oeil=new T.Vector3(), cible=new T.Vector3(), route=new T.Vector3(0, 0, -1), regard=new T.Vector3(0, 0, -1), tmp=new T.Vector3();
const TOUCHES={KeyA:"g", ArrowLeft:"g", KeyD:"d", ArrowRight:"d", KeyW:"z", ArrowUp:"z", KeyS:"s", ArrowDown:"s", Space:"saut"};
function remettre() { s=skieur(); avant={x:s.x, y:s.y, z:s.z}; reste=0; parcours=[]; rang=0; allumees=0; ratee=-9; lanternes.userData.vider(); trace.userData.vider(); moi.remettre(); son?.rejouer(); route.set(Math.sin(s.cap), 0, -1); cadrer(1, true); $("rangs").replaceChildren(...portes.map(()=>document.createElement("i"))); document.body.dataset.etat=etat; }
function partir(avecSouris) { if(etat==="jeu") return; if(etat==="fin" && finT<.7) return; if(etat==="fin") remettre(); ouvrirSon(); etat="jeu"; if(avecSouris) prendreSouris(); else souris=null; s.parti=true; s.v[2]=-2.5; son?.jouer("part"); document.body.dataset.etat=etat; $("consigne").textContent=""; }
function recommencer() { etat="accueil"; remettre(); finT=9; partir(souris!==null); }
function ouvrirSon() { if(son || essai && !window.ricochetEssai.avecSon) { son?.ouvrir(); return; } try { son=sons(); son.ouvrir(); } catch { son=null; } ecrireSon(); }
const appui=doigt();
function commande() {
  const m=navigator.getGamepads?.()?.find?.(x=>x?.connected), axe=m ? m.axes[0] : 0, clavier=(touches.has("d") ? 1 : 0)-(touches.has("g") ? 1 : 0);
  let t=appui(clavier, PAS); if(!t && Math.abs(axe)>.12) t=axe; if(!t && souris!==null) t=Math.sign(souris)*Math.max(0, Math.abs(souris)-.04)**.9;
  return {tourner:borne(t, -1, 1), elan:touches.has("z") || !!m?.buttons[7]?.pressed, frein:touches.has("s") || !!m?.buttons[6]?.pressed, saut:touches.has("saut") || !!m?.buttons[0]?.pressed};
}
addEventListener("keydown", e=>{ const k=TOUCHES[e.code]; if(e.ctrlKey || e.metaKey || e.altKey || arret) return; if(e.code==="Space" && etat!=="jeu" && e.target instanceof HTMLButtonElement) return; if(k) { e.preventDefault(); if(k==="g" || k==="d") souris=null; touches.add(k); if(!e.repeat && (etat==="accueil" || etat==="fin" && k==="saut")) { partir(false); if(k==="saut") touches.delete(k); } } else if(e.repeat) return; else if(e.code==="Enter" || e.code==="NumpadEnter") { if(!(document.activeElement instanceof HTMLButtonElement)) partir(false); } else if(e.code==="KeyR") recommencer(); else if(e.code==="KeyM") basculer(); });
addEventListener("keyup", e=>touches.delete(TOUCHES[e.code]));
// La souris ne tourne qu’une fois repassée par le milieu : le clic sur un bouton du bord ne fait jamais braquer.
let pointeur=0, attente=0; function prendreSouris() { souris=0; attente=Math.abs(pointeur)<.05 ? 0 : Math.sign(pointeur); }
const suivreSouris=e=>{ pointeur=e.clientX/innerWidth-.5; if(attente*pointeur<.05) attente=0; if(souris!==null && !attente) souris=borne(pointeur/.30, -1, 1); };
addEventListener("pointerdown", suivreSouris, true); addEventListener("pointermove", suivreSouris);
const lacher=()=>{ touches.clear(); if(souris!==null) prendreSouris(); }; addEventListener("blur", lacher); addEventListener("ricochet-clavier", lacher);
$("toile").addEventListener("pointerdown", e=>{ if(etat!=="jeu") partir(true); else if(souris===null) prendreSouris(); else touches.add(e.button===2 ? "s" : "z"); });
addEventListener("pointerup", ()=>{ if(souris!==null) { touches.delete("z"); touches.delete("s"); } });
$("toile").addEventListener("contextmenu", e=>e.preventDefault());
const basculer=()=>{ if(!son) ouvrirSon(); else son.couper(); ecrireSon(); }, ecrireSon=()=>{ $("son").textContent=dire(!son || son.coupe ? "Son coupé" : "Son actif"); };
$("son").onclick=()=>{ basculer(); $("son").blur(); }; $("pause").onclick=()=>window.ricochetEntrees.menu(true); $("partir").onclick=()=>partir(true); $("rejouer").onclick=()=>{ finT=9; partir(true); };
addEventListener("ricochet-pause", ()=>{ if(etat==="jeu") window.ricochetEntrees.menu(true); });
addEventListener("ricochet-menu", e=>{ arret=e.detail; lacher(); son?.pause(arret); dernier=0; });
document.addEventListener("visibilitychange", ()=>{ if(document.hidden && etat==="jeu" && !essai) window.ricochetEntrees.menu(true); });
window.ricochetJeu={nom:dire(JOUR ? "Le ricochet du jour" : "La descente aux lanternes"), commandes:o=>[
  [dire("{g} {d} ou ← →", {g:o.libelle("KeyA"), d:o.libelle("KeyD")}), dire("Tourner")], [dire("{z} ou ↑", {z:o.libelle("KeyW")}), dire("Se baisser pour aller plus vite")], [dire("{s} ou ↓", {s:o.libelle("KeyS")}), dire("Freiner en travers")],
  [dire("Espace, tenir puis lâcher"), dire("Sauter")], ["R", dire("Repartir du haut")], [o.libelle("KeyM")==="," ? dire("Virgule") : o.libelle("KeyM"), dire(!son || son.coupe ? "Activer le son" : "Couper le son")],
  [dire(o.source==="pave" ? "Glisser sur le pavé" : "Souris, après un clic"), dire("Tourner aussi")], [dire("Échap"), dire("Reprendre")]]};

function evenements() {
  for(const [quoi, x] of s.evenements) {
    son?.jouer(quoi, x);
    if(quoi==="porte") { lanternes.userData.vise[x]=1.5; rang=x+1; allumees++; $("rangs").children[x].className="oui"; }
    else if(quoi==="ratee") { lanternes.userData.vise[x]=.05; rang=x+1; ratee=commun.temps.value; $("rangs").children[x].className="non"; dire2(dire("Lanterne manquée · +2 s"), "non"); }
    else if(quoi==="touche") { const k=borne(x.force/6, .15, 1.2); secousse=Math.max(secousse, k*.5); if(x.air>.12) for(let i=0;i<60*k;i++) { const a=Math.random()*6.28, f=1.5+Math.random()*3.5*k; jeter(s.x+Math.cos(a)*.3, s.y+.05, s.z+Math.sin(a)*.3, s.v[0]*.55+Math.cos(a)*f, .8+Math.random()*2.4*k, s.v[2]*.55+Math.sin(a)*f, .7+Math.random()*.7, .10+.12*Math.random(), Math.random()<.25 ? 1 : 0, 2.2); } if(x.air>.75) dire2(dire("{t} s en l’air", {t:x.air.toFixed(1).replace(".", anglais ? "." : ",")}), "oui"); }
    else if(quoi==="chute") { secousse=1; for(let i=0;i<170;i++) { const a=Math.random()*6.28, f=Math.random()*4.5; jeter(s.x, s.y+.3*Math.random(), s.z, s.v[0]*.5*Math.random()+Math.cos(a)*f, 1+Math.random()*4.5, s.v[2]*.5*Math.random()+Math.sin(a)*f, 1+Math.random()*1.1, .16+.22*Math.random(), i%5===0 ? 1 : 0, 1.8); } }
    else if(quoi==="debout") trace.userData.poser(0, 0, 0, 0, 0, 0, 0, 0), trace.userData.poser(1, 0, 0, 0, 0, 0, 0, 0);
    else if(quoi==="arrive") arriver(x);
  }
  s.evenements.length=0;
}
let messageFin=0; function dire2(t, genre) { $("annonce").textContent=t; $("annonce").className=genre; messageFin=commun.temps.value+1.5; }
function arriver(t) {
  etat="fin"; finT=0; const m=MEDAILLES.find(([x])=>t<=x)?.[1] ?? "aucune", mieux=!meilleur || t<meilleur.temps, gagne=t<rival.temps;
  $("fin-titre").textContent=dire(rival.defi ? gagne ? "Défi gagné" : "Le défi tient encore" : gagne ? rival.premier ? "Tu es arrivé avant la lueur" : "Ton meilleur passage" : rival.premier ? "La lueur est arrivée avant toi" : "Ton meilleur passage tient encore");
  $("fin-temps").textContent=chrono(t); $("fin-ecart").textContent=ecart(t-rival.temps); $("fin-ecart").className=gagne ? "oui" : "non";
  $("fin-medaille").className=m; $("fin-medaille-mot").textContent=dire({or:"Lanterne d’or", argent:"Lanterne d’argent", bronze:"Lanterne de bronze", aucune:"Pas encore de médaille"}[m]);
  const suite=[...MEDAILLES].reverse().find(([x])=>t>x); $("fin-suite").textContent=suite ? dire({or:"L’or est à {t}", argent:"L’argent est à {t}", bronze:"Le bronze est à {t}"}[suite[1]], {t:chrono(suite[0])}) : dire("La plus haute récompense");
  $("fin-lanternes").textContent=dire("{a} lanternes sur {n}", {a:allumees, n:N}); document.body.dataset.etat=etat;
  passage={temps:t, trace:parcours.slice()}; $("defier-mot").textContent=""; $("defier-lien").hidden=true;
  if(mieux) { meilleur=passage; try { if(!essai) garder(); } catch { /* Sans marque gardée, le jeu continue. */ } if(!rival.defi) prochain=meilleur; }
}
let prochain=null, passage=null;
// Une marque par jour, et les sept derniers jours seulement.
function garder() { if(!JOUR) return localStorage.setItem(CLE, JSON.stringify(meilleur)); const l={...jours(), [JOUR]:coder(meilleur)}; localStorage.setItem(CLE, JSON.stringify(Object.fromEntries(Object.entries(l).sort(([a], [b])=>a<b ? 1 : -1).slice(0, 7)))); }
async function defier() { const u=lien(passage), t=chrono(passage.temps), z=$("defier-lien"), ok=await copier(u); $("defier-mot").textContent=dire(ok ? "Lien copié, avec ton passage de {t}" : "Copie ce lien, il porte ton passage de {t}", {t}); z.hidden=ok; z.value=u; if(!ok) { z.focus(); z.select(); } }
const jeter=gerbe.userData.jeter; let reserve=0;
/// La neige part du bord de la carre, du côté où l'on glisse.
function soulever(dt) {
  const v=s.vitesse; if(s.chute>0) { if(v>3) for(let i=0;i<3;i++) jeter(P.x+(Math.random()-.5)*.8, P.y+.2, P.z+(Math.random()-.5)*.8, s.v[0]*.4, 1+Math.random()*2, s.v[2]*.4, .9, .2, 0, 2); return; }
  if(!s.sol || v<2) return;
  const a=s.avant, n=s.n, b=[a[1]*n[2]-a[2]*n[1], a[2]*n[0]-a[0]*n[2], a[0]*n[1]-a[1]*n[0]], e=Math.abs(s.carre), c=-Math.sign(s.carre || 1), gl=s.derape, p=s.poudre;
  const debit=borne(v/16, 0, 1.3)*(26+420*e*borne(s.effort/9, .25, 1.3)+420*borne(gl/3, 0, 1.6)+620*p*borne(v/11, .15, 1.1)); reserve+=Math.min(debit*dt, 60);
  while(reserve>=1) { reserve--; const q=Math.random()<.5 ? -1 : 1, t=Math.random(), cote=p>.3 && Math.random()<p ? q : c, large=q*(.14+.03*e)+cote*.05, recul=-.85+1.25*t, k=(.6+3.1*e+.6*gl+1.5*p)*(.35+.9*Math.random()), haut=(.8+5.2*e*borne(v/18, 0, 1.2)+.45*gl+2.6*p)*(.25+Math.random()), garde=.30+.34*Math.random()+.12*p, boule=Math.random()<.5 ? 1 : 0;
    jeter(P.x+a[0]*recul+b[0]*large, P.y+.03+a[1]*recul+b[1]*large, P.z+a[2]*recul+b[2]*large, s.v[0]*garde+b[0]*cote*k, s.v[1]*garde+haut, s.v[2]*garde+b[2]*cote*k, (boule ? .5 : .8+.85*Math.random())*(1+.5*p), boule ? .010+.038*Math.random()**2 : .09+.12*Math.random()+.09*p, boule, boule ? .5 : 2.6); }
}
function tracer() {
  const ok=s.sol && s.chute<=0 && s.vitesse>.5, v=Math.hypot(s.v[0], s.v[2]) || 1, a=s.avant, h=Math.hypot(a[0], a[2]) || 1, tx=-s.v[2]/v, tz=s.v[0]/v, glisse=Math.abs(a[0]*tx+a[2]*tz)/h, bx=-a[2]/h, bz=a[0]/h;
  for(const q of [0, 1]) { const c=q ? 1 : -1, x=P.x+bx*c*.15+a[0]*-.3, z=P.z+bz*c*.15+a[2]*-.3; trace.userData.poser(q, x, z, tx, tz, .055+.62*glisse+.05*Math.abs(s.carre)+.07*s.poudre, Math.min(1, glisse*2+s.poudre*.8), ok ? 1 : 0); }
}
function cadrer(dt, net=false) {
  const k=x=>net ? 1 : 1-Math.exp(-dt*x), v=s.vitesse, d=-P.z, w=tmp.set(s.v[0], 0, s.v[2]); if(v>1.5) w.normalize(); else w.set(Math.sin(s.cap), 0, -Math.cos(s.cap));
  route.lerp(w, k(3.4)).normalize(); const pente=(hauteur(P.x+route.x*9, P.z+route.z*9)-hauteur(P.x-route.x*5, P.z-route.z*5))/14;
  const p=portes[rang], vx=p ? p.x : centre(d+30), vd=Math.max(p ? p.d : d+30, d+14); regard.lerp(tmp.set(vx-P.x, (hauteur(vx, -vd)-P.y)*.8, -(vd-d)).normalize(), k(5)).normalize();
  if(etat==="accueil") { const t=commun.temps.value*.07; const l=Math.max(0, Math.min(1, (cam.aspect-1)*1.2)); cible.set(P.x-1.25*l, P.y+1.02, P.z-.9); oeil.set(P.x+1.5+Math.sin(t)*.35, 0, P.z+4.1); oeil.y=Math.max(P.y+.95, hauteur(oeil.x, oeil.z)+.75); cam.up.set(0, 1, 0); fov=46; }
  else if(etat==="fin") { const l=cam.aspect>1.1 ? 1 : 0, a=.06+.02*Math.min(finT, 9); tmp.set(P.x+Math.sin(a)*6.4+.6*l, 0, P.z+Math.cos(a)*6.4); tmp.y=Math.max(P.y+1.7, hauteur(tmp.x, tmp.z)+1.1); oeil.lerp(tmp, k(2.2)); cible.lerp(tmp.set(P.x+1.9*l, P.y+1.35, P.z-2), k(3)); fov+=(56-fov)*k(2); }
  else {
    const recul=3.35+.020*v, haut=1.85-.25*s.recherche+.012*v; tmp.set(P.x-route.x*recul, 0, P.z-route.z*recul); tmp.y=Math.max(P.y-pente*recul*.86+haut, hauteur(tmp.x, tmp.z)+.75);
    // En l’air, l’œil reste plus près de la neige : on voit le corps monter.
    const vol=s.sol ? 0 : borne(P.y-hauteur(P.x, P.z), 0, 3.2); tmp.y-=.38*vol; const bas=k(s.sol ? 13 : 7); oeil.x+=(tmp.x-oeil.x)*k(16); oeil.z+=(tmp.z-oeil.z)*k(16); oeil.y+=(tmp.y-oeil.y)*bas; cible.set(P.x+route.x*8+regard.x*2.5, P.y+.80-.42*vol+pente*8*.92, P.z+route.z*8+regard.z*2.5); fov+=(57+17*borne((v-6)/20, 0, 1)**1.2+3*s.recherche-fov)*k(3);
  }
  roulis+=((etat==="jeu" ? s.carre*borne(v/20, 0, 1)*.085 : 0)-roulis)*k(6); secousse*=Math.exp(-dt*6);
  const t=commun.temps.value, q=secousse*.10+(s.sol && etat==="jeu" ? .0035*borne((v-12)/12, 0, 1) : 0); cam.position.copy(oeil); cam.position.y+=Math.sin(t*47)*q; cam.position.x+=Math.sin(t*39+1)*q*.6; cam.up.set(0, 1, 0); cam.lookAt(cible); cam.rotateZ(-roulis); if(Math.abs(cam.fov-fov)>.01) { cam.fov=fov; cam.updateProjectionMatrix(); }
}
const ax=new T.Vector3(), ay=new T.Vector3();
function viser(l, x, y, z) {
  // L'ombre avance par pixels entiers : son bord ne tremble pas.
  ax.set(0, 1, 0).cross(SOLEIL).normalize(); ay.crossVectors(SOLEIL, ax); const p=tmp.set(x, y, z), u=2*l.cote/l.shadow.mapSize.x, i=p.dot(ax), j=p.dot(ay); p.addScaledVector(ax, Math.round(i/u)*u-i).addScaledVector(ay, Math.round(j/u)*u-j);
  l.target.position.copy(p); l.position.copy(p).addScaledVector(SOLEIL, l.loin*.62); l.target.updateMatrixWorld(); l.updateMatrixWorld();
}
function afficher() {
  const t=commun.temps.value; if(etat==="jeu") { $("temps").textContent=chrono(s.temps); $("vitesse").textContent=Math.round(s.vitesse*3.6); const e=s.temps-tempsRival(-s.z); $("ecart").textContent=s.temps>2 ? ecart(e, "{t} s devant la lueur", "{t} s derrière la lueur") : ""; $("ecart").className=e<=0 ? "oui" : "non"; $("compte").textContent=`${allumees}/${N}`; }
  $("annonce").style.opacity=t<messageFin ? 1 : 0;
  // Sorti de la piste ou de travers, une petite lanterne au bord de l’image dit où est la prochaine guirlande.
  const p=etat==="jeu" ? portes[rang] : null, r=$("repere"); let perdu=false;
  if(p) { const d=p.d+P.z; tmp.set(p.x, p.y+4.2, -p.d).project(cam); const derriere=tmp.z>1, x=derriere ? -Math.sign(tmp.x||1)*2 : tmp.x; perdu=s.poudre>.75 || Math.abs(x)>.92; if(perdu) { const u=borne(x, -.86, .86), y=derriere ? .1 : borne(tmp.y+.06, -.45, .62); r.style.transform=`translate(${(u*.5+.5)*innerWidth}px,${(.5-y*.5)*innerHeight}px) translate(-50%,-100%)`; r.lastElementChild.textContent=`${Math.max(0, Math.round(Math.hypot(p.x-P.x, d)))} m`; r.className=x>.92 ? "droite" : x<-.92 ? "gauche" : ""; } }
  r.style.opacity=perdu ? 1 : 0;
}
let dernier=0, niveau=Math.min(devicePixelRatio || 1, 2), lents=0, vues=0, cumul=0;
function tailler() { const l=innerWidth, h=innerHeight, plafond=Math.sqrt(2560*1600/(l*h)); rendu.setPixelRatio(Math.min(niveau, plafond)); rendu.setSize(l, h, false); cam.aspect=l/h; cam.updateProjectionMatrix(); for(const p of pixels) p.value=rendu.domElement.height*.8; }
addEventListener("resize", tailler);
function image(dt) {
  commun.temps.value+=dt; if(etat==="fin") finT+=dt;
  if(s.parti) { reste+=dt; while(reste>=PAS) { reste-=PAS; avant.x=s.x; avant.y=s.y; avant.z=s.z; if(!s.fini && parcours.length/2<=s.temps/.05-.0001) parcours.push(Math.round(s.x*100), Math.round(-s.z*100)); avancer(s, robot ? typeof robot==="function" ? robot(s) : pilote(s, robot) : etat==="jeu" ? commande() : {}); } }
  const f=reste/PAS, saute=Math.hypot(s.x-avant.x, s.z-avant.z)>1; P.set(saute ? s.x : avant.x+(s.x-avant.x)*f, saute ? s.y : avant.y+(s.y-avant.y)*f, saute ? s.z : avant.z+(s.z-avant.z)*f);
  evenements(); gerbe.material.uniforms.pente.value.set(...s.n); filet.material.uniforms.allure.value.set(...s.v).multiplyScalar(-1); soulever(dt); tracer(); cadrer(dt); moi.animer(s, P, dt, regard);
  dessous.userData.poser(P.x, P.z, s.sol || s.chute>0 ? 0 : P.y-hauteur(P.x, P.z), normale(P.x, P.z, 1)); lanternes.userData.animer(dt, commun.temps.value, rang); haie.userData.animer(commun.temps.value, etat==="fin" ? finT : 0, oeil);
  const L=commun.lampes.value, fl=moi.etat.flamme, u=lanternes.userData; L[0].set(fl.x, fl.y, fl.z, .55); lueurs.userData.mettre(0, fl.x, fl.y, fl.z, .20, 1.6);
  let k=1; for(const q of [rang-1, rang]) for(const c of [0, 1]) { const l=u.lanternes[2*q+c]; if(l) L[k].set(l[0], l[1]-.3, l[2], u.etat[q]*2.6); else L[k].w=0; k++; }
  const t=s.parti ? s.temps-Math.max(0, -ratee)*0 : 0, rv=etat==="jeu" ? lieuRival(t) : null; if(rv && t<rival.temps+1.5) { const [x, d]=rv, y=hauteur(x, -d)+.75+.10*Math.sin(t*4), proche=borne(Math.hypot(x-P.x, d+P.z)/3, .25, 1); lueurs.userData.mettre(1, x, y, -d, 1.15*proche, 2.1); for(let i=1;i<6;i++) { const [a, b]=lieuRival(Math.max(0, t-i*.07)); lueurs.userData.mettre(1+i, a, hauteur(a, -b)+.75+.10*Math.sin((t-i*.07)*4), -b, .55*proche*(1-i/6), 1.2-.12*i); } L[5].set(x, y, -d, .5*proche); } else { for(let i=1;i<7;i++) lueurs.userData.mettre(i, 0, -999, 0, 0, 0); L[5].w=0; }
  viser(pres, P.x+route.x*16, P.y-2, P.z+route.z*16); if(Math.abs(P.z-dernierLarge)>14) { dernierLarge=P.z; viser(large, P.x, P.y-25, P.z-110); large.shadow.needsUpdate=true; }
  afficher(); rendu.info.reset(); rendu.render(scene, cam);
}
let robot=0;
function boucle(t) {
  requestAnimationFrame(boucle); const brut=dernier ? (t-dernier)/1000 : 1/60; dernier=t; if(arret || essai && window.ricochetEssai.manuel) return;
  // Trop lent deux secondes de suite : un peu moins de finesse. La partie garde toujours son allure. Avant le dessin : changer la taille l’efface.
  if(brut<.25) { vues++; cumul+=brut; if(cumul>2) { const m=cumul/vues; lents=m>1/50 ? lents+1 : 0; if(lents>1 && niveau>.65) { niveau=Math.max(.65, niveau*.8); lents=0; tailler(); } vues=cumul=0; } }
  image(Math.min(brut, .05));
}
if(essai) window.ricochetEssai={manuel:false, get s() { return s; }, get etat() { return etat; }, get niveau() { return niveau; }, get son() { return son; }, rendu, cam, rival, MEDAILLES, get passage() { return passage; }, get lien() { return lien(passage); }, conseil:()=>pilote(s, 1), partir, recommencer, piloter:x=>{ robot=x; }, passer(t, pas=1/60) { for(;t>0;t-=pas) image(pas); }, finesse(x) { niveau=x; tailler(); } };
const replacer=()=>{ if(prochain && etat!=="fin") { rival=prochain; prochain=null; } requestAnimationFrame(replacer); }; replacer();
P.set(s.x, s.y, s.z); tailler(); remettre(); ecrireSon();
// L’accueil dit quel parcours s’ouvre, et mène à l’autre.
document.title=dire("La descente aux lanternes");
$("autre").textContent=dire(JOUR ? "Le grand parcours" : "Le ricochet du jour"); $("autre").onclick=changer; $("defier").onclick=defier; addEventListener("hashchange", ()=>location.reload());
if(JOUR) {
  for(const i of ["titre", "but"]) delete $(i).dataset.mot;       // les mots de la page arrivent après ce fichier et les remplaceraient
  document.body.classList.add("jour"); document.title=$("titre").textContent=dire("Le ricochet du jour");
  $("date").textContent=new Date(JOUR+"T12:00:00").toLocaleDateString(anglais ? "en-US" : "fr-FR", {weekday:"long", day:"numeric", month:"long"});
  $("but").textContent=recu ? dire("Un ami est descendu en {t}. Sa lueur part avec toi : arrive avant elle.", {t:chrono(recu.temps)}) : dire(defi===null ? "Une piste courte, la même pour tout le monde, et une autre demain. Allume les lanternes et devance la lueur." : "Ce lien est abîmé, le passage de ton ami n’a pas pu s’ouvrir. Voici quand même la piste de ce jour-là.");
}
const touche=(id, c)=>{ $(id).textContent=window.ricochetEntrees?.libelle(c) || c.slice(3); }, legendes=()=>{ touche("k-g", "KeyA"); touche("k-d", "KeyD"); touche("k-z", "KeyW"); touche("k-s", "KeyS"); }; legendes(); setInterval(legendes, 1500);
document.body.classList.add("pret"); requestAnimationFrame(boucle);
