/* Catastrophes : réunit les briques et fait tourner le jeu. Seul fichier à toutes les connaître, sans règle ni forme à lui.

   Se voir sans jouer (outils/carton/photo.mjs), à pas fixe et sans boucle :
     ?scene=meteore|tornade|seisme|foudre|vague|ville  fléau lancé à l'instant 0
     &t=2            secondes simulées          &p=12,16,2   point visé         &force=0.9
     &oeil=x,y,z&cible=x,y,z                    à défaut, la vue du toit        &champ=46 (à défaut, celui du joueur)
     &vues=t:ox,oy,oz,cx,cy,cz[,champ];…        plusieurs images dans la photo, chacune à son instant ; « t: » seul, vue du toit
                     « i0.5: » compte depuis le premier impact
     &refaire=6      la ville se remonte à cet instant
     &ecran=1        garde l'affichage du jeu par-dessus
   ?jouer=premier-caillou commence ce défi dès que la ville est prête ; ?defi, &ville et &score viennent d'un ami (jeu/defi-partage.js).
   Toujours : ?graine=1, ?sans=son,vie pour retirer des briques, ?chiffres=1 pour la cadence. */
import * as THREE from 'three';
import { cadence, finesse } from './jeu/cadence.js';
import { bus as nouveauBus, hasard } from './socle/commun.js';
import DEFIS from './jeu/defis.js';
import { lire as lireDefi } from './jeu/defi-partage.js';
import { GROS, apporter, avance } from './arrivee.js';

const Q = new URLSearchParams(location.search), SANS = new Set((Q.get('sans') ?? '').split(',')), PHOTO = Q.has('scene');
const trois = (texte, defaut) => texte ? texte.split(',').map(Number) : defaut, $ = id => document.getElementById(id);
const IDS = DEFIS.map(d => d.id), recu = lireDefi(location.search, IDS);
const PAS = 1 / 60, graine = recu?.ville ?? +(Q.get('graine') ?? 1), toile = $('toile');

/* ---------- Le montage, étape par étape ---------- */
const texte = window.ricochetLangue.t;
const jauge = document.querySelector('#jauge b'), etape = $('etape');
let rendre = performance.now();
/** Laisse la page peindre et bouger entre deux morceaux de travail. */
const souffler = () => new Promise(f => setTimeout(f, 0));
async function souffle() { if (performance.now() - rendre > 24) { await souffler(); rendre = performance.now(); } }
/** La barre : six dixièmes pour ce qui arrive du réseau, le reste pour le montage. Elle ne recule jamais. */
const RESEAU = 0.6; let monte = 0, large = 0;
function remplir() { const x = RESEAU * avance() + (1 - RESEAU) * monte; if (x > large) jauge.style.transform = `scaleX(${large = Math.min(1, x)})`; }
for (const nom of GROS) apporter(nom).catch(() => {});   // l'échec se dit au moment du montage
const suivi = setInterval(remplir, 80);
async function annoncer(part, dit) { monte = part; if (part >= 1) { clearInterval(suivi); jauge.style.transform = 'scaleX(1)'; } else remplir(); if (PHOTO && dit && dit !== etape.textContent) console.info(`${(performance.now() / 1000).toFixed(1)} s`, dit); if (dit) etape.textContent = dit; await souffler(); }

/** Une brique qui orne peut manquer sans arrêter le jeu. Une brique qui porte la ville, non. */
const manques = [];
async function brique(chemin, orne = false) {
  const nom = chemin.split('/').at(-1).replace('.js', '');
  if (SANS.has(nom)) return null;
  try { return await import(chemin); } catch (e) { if (!orne) throw e; manques.push(nom); console.error(`brique absente : ${nom}`, e); return null; }
}

/** Monter une brique qui orne : si elle échoue, elle manque et la ville reste debout. */
async function orner(chemin, faire) {
  const m = await brique(chemin, true); if (!m) return null;
  try { return await faire(m); } catch (e) { manques.push(chemin); console.error(`brique en panne : ${chemin}`, e); return null; }
}
/** Tous les fichiers partent ensemble, pendant que le montage commence. */
const FLEAUX = ['meteores', 'tornade', 'seisme', 'foudre', 'vague'], EFFETS = ['ouate', 'confettis', 'onde', 'feu'];
for (const c of ['ville/mer', 'ville/pont', 'ville/vie', ...FLEAUX.map(n => `fleaux/${n}`), ...EFFETS.map(n => `effets/${n}`), ...['camera', 'visee', 'regles', 'affichage', 'depliage', 'defis'].map(n => `jeu/${n}`), ...(PHOTO ? [] : ['son/son'])]) if (!SANS.has(c.split('/')[1])) import(`./${c}.js`).catch(() => {});   // l'échec se dit au moment du montage

/* ---------- Les tours de boucle : une brique qui orne et qui casse se tait, les autres continuent ---------- */
const tours = [], chronometrer = PHOTO || Q.has('chiffres');
/** `reel` : suit la montre, pas le temps du jeu. C'est le cas de ce qui bouge aussi pendant la pause. */
function chaque(nom, f, { orne = false, pause = false, reel = pause } = {}) { if (f) tours.push({ nom, f, orne, pause, reel, fautes: 0, ms: 0 }); }
let T = 0, arret = false;
/** `jeu` : temps du jeu, plus court que `dt` quand la machine ne suit plus. Tout ralentit alors ensemble. */
function avancer(dt, jeu = dt) {
  if (!arret) T += jeu;
  for (const b of tours) {
    if ((arret && !b.pause) || b.fautes > 2) continue;
    const debut = chronometrer ? performance.now() : 0;
    try { b.f(b.reel ? dt : jeu, T); } catch (e) { b.fautes++; console.error(`${b.nom} :`, e); if (b.fautes > 2 && !b.orne) throw e; }
    if (chronometrer) b.ms += (performance.now() - debut - b.ms) * 0.05;
  }
}

/** La casse se répète une fois derrière l'attente : sans cela le premier coup d'une partie fige l'image. Le bus se tait pendant ce temps, personne n'en sait rien,
    et la structure se remet à neuf. En photo, seulement avec `repete=1`. */
async function repeter({ bus, monde, structure }, b) {
  if (!b || (PHOTO && !Q.has('repete'))) return;
  const dire = bus.dire; bus.dire = () => {};
  try {
    structure.frapper({ p: [b.p[0], b.p[1] + b.hauteur * 0.55, b.p[2] + 2.5], dir: [0.3, -0.5, -0.8], rayon: 5, energie: 80 });
    for (let k = 0; k < 90; k++) { monde.avancer(PAS); structure.avancer(PAS); await souffle(); }
  } finally { structure.vider(); bus.dire = dire; }
}

/** La foule des corps en mouvement suit elle aussi la machine : par paliers, de 1 200 à 700. Le monde n'endort que ce qui est posé. */
function foule(monde) {
  const PALIERS = [1200, 1050, 900, 800, 700]; let k = 0, lisse = 0, lent = 0, calme = 0;
  monde.reveilles = PALIERS[0];
  return dt => {
    lisse += (monde.mesure.ms - lisse) * Math.min(1, dt * 3);
    lent = lisse > 8 ? lent + dt : 0; calme = lisse < 4.5 ? calme + dt : 0;
    if (lent > 1.5 && k < PALIERS.length - 1) { monde.reveilles = PALIERS[++k]; lent = 0; } else if (calme > 12 && k) { monde.reveilles = PALIERS[--k]; calme = 0; }
  };
}

async function monter() {
  await annoncer(0.04, texte('montage.ciseaux'));
  const rendu = new THREE.WebGLRenderer({ canvas: toile, antialias: !PHOTO || Q.has('lisse'), powerPreference: 'high-performance', preserveDrawingBuffer: PHOTO });
  toile.addEventListener('webglcontextlost', e => { e.preventDefault(); window.__pret = null; panne(texte('panne.carte')); });
  const scene = new THREE.Scene(), camera = new THREE.PerspectiveCamera(46, innerWidth / innerHeight, 0.15, 900), bus = nouveauBus();
  const net = PHOTO ? null : finesse(rendu);
  const cadrer = () => { rendu.setSize(innerWidth, innerHeight, false); camera.aspect = innerWidth / innerHeight; camera.updateProjectionMatrix(); };
  cadrer(); addEventListener('resize', cadrer);

  const [mCiel, mAssemblage, mMonde, mStructure, mPlan, mImmeubles, mToit, mSol] = await Promise.all(['./style/ciel.js', './style/assemblage.js', './physique/monde.js', './physique/structure.js', './ville/plan.js', './immeubles/index.js', './immeubles/toit-joueur.js', './ville/sol.js'].map(c => brique(c)));
  await annoncer(0.1, texte('montage.papier')); (await brique('./style/matiere.js')).preparer();   // le grain du carton se calcule ici, jamais à la première image
  await annoncer(0.14, texte('montage.ciel'));
  const ciel = mCiel.ciel(scene, rendu, PHOTO ? { cote: +(Q.get('ombre') ?? 2048) } : {});
  const ville = mPlan.plan(graine), assemblage = mAssemblage.assemblage(scene), monde = await mMonde.monde(bus);
  const structure = mStructure.structure(monde, assemblage, bus);
  ville.niveauMer ??= mPlan.NIVEAU_MER;
  const contexte = { THREE, scene, camera, rendu, bus, monde, structure, assemblage, ville, hasard };
  const entrer = b => { if (b?.objet && !b.objet.parent) scene.add(b.objet); for (const c of b?.collisions ?? []) monde.statique(c); return b; };

  /* La ville : le sol, l'eau, le pont, les immeubles un par un, le toit du joueur, puis ce qui roule. */
  await annoncer(0.22, texte('montage.rues'));
  const sol = entrer(await mSol.construire({ graine }, contexte)); ville.sol = sol;
  await annoncer(0.3, texte('montage.mer'));
  const mer = await orner('./ville/mer.js', async m => entrer(await m.construire({ niveau: mPlan.NIVEAU_MER }, contexte))); ville.mer = mer;
  const pont = await orner('./ville/pont.js', async m => entrer(await m.construire({}, contexte)));
  const Y = new THREE.Vector3(0, 1, 0), tourne = new THREE.Quaternion(), pose = (p, cap = 0) => ({ p, q: tourne.setFromAxisAngle(Y, cap).toArray() });
  const batiments = [], montes = [];
  const elever = (plan, ou) => { const im = structure.poser(plan, ou); montes.push({ plan, pose: ou, poignee: im.poignee }); return im; };
  for (const [i, im] of ville.immeubles.entries()) {
    const plan = mImmeubles.construireImmeuble(im.genre, im.options); plan.id = `${im.nom ?? plan.id ?? im.genre}-${i}`;
    const immeuble = elever(plan, pose(im.p, im.cap)), hauteur = Math.max(...plan.pieces.map(q => q.p[1]));
    batiments.push({ ...im, id: plan.id, immeuble, hauteur, tenu: () => structure.etat(immeuble).tenu });
    if (i % 4 === 0) await annoncer(0.36 + 0.34 * i / ville.immeubles.length, texte('montage.immeubles')); else await souffle();
  }
  for (const b of [sol, mer, pont]) for (const q of b?.plans ?? []) { const im = elever(q.plan, pose(q.p, q.cap)); if (b === pont) pont.suivre?.(im); }
  await repeter(contexte, batiments.find(b => b.nom === 'tour') ?? batiments[0]);
  const t = ville.toit, dalle = t.taille ?? [9, 7];
  const toit = assemblage.ajouter(mToit.construire({ graine, hauteur: t.p[1] - (t.sol ?? 0) }), pose(t.p));
  monde.statique({ boite: [dalle[0], t.p[1] - (t.sol ?? 0), dalle[1]], p: [t.p[0], (t.p[1] + (t.sol ?? 0)) / 2, t.p[2]], q: [0, 0, 0, 1], matiere: 'carton', donnee: { toit: true } });
  await annoncer(0.72, texte('montage.voitures'));
  const vie = await orner('./ville/vie.js', async m => entrer(await m.construire({ graine }, contexte)));

  /* Les fléaux et ce qu'ils soulèvent. L'ordre est celui des touches 1 à 5. */
  await annoncer(0.8, texte('montage.meteores'));
  const fleaux = [];
  for (const nom of FLEAUX) { const f = await orner(`./fleaux/${nom}.js`, m => m.fleau(contexte)); if (f) fleaux.push(f); await souffle(); }
  const effets = [];
  for (const nom of EFFETS) { const f = await orner(`./effets/${nom}.js`, m => m.effets(contexte)); if (f) effets.push([nom, f]); await souffle(); }
  const son = PHOTO ? null : await orner('./son/son.js', m => m.son(bus));
  if (son) { const reveil = () => son.demarrer?.(); reveil(); for (const n of ['pointerdown', 'keydown']) addEventListener(n, reveil, { once: true }); }

  /* Le jeu. */
  await annoncer(0.86, texte('montage.toit'));
  const [mCamera, mVisee, mRegles, mAffichage, mDepliage, mDefis] = await Promise.all(['camera', 'visee', 'regles', 'affichage', 'depliage', 'defis'].map(n => brique(`./jeu/${n}.js`)));
  const pli = mDepliage.depliage(assemblage), occupe = () => fleaux.some(f => f.actif);
  /** Un coup pendant que la ville se déplie : elle finit de se dresser tout de suite, pour que l'image suive la physique. */
  const dresser = () => { if (!pli.actif) return; pli.lancer([]); for (const m of montes) assemblage.remettre(m.poignee); };
  function reconstruire() {
    for (const f of fleaux) f.arreter?.();
    structure.vider(); bus.dire('remise'); ciel.ambiance('jour', 1.2); pli.lancer(montes);
  }
  const regles = mRegles.regles({ bus, defis: mDefis.default.map(d => ({ ...d, nom: texte(`defis.${d.id}.nom`), dit: texte(`defis.${d.id}.dit`) })), batiments, actifs: occupe, reconstruire });
  const regard = mCamera.camera({ camera, dom: toile, bus, ville, monde });
  const visee = mVisee.visee({ scene, camera, bus, monde, ville, dom: toile, fleaux, regles, regard });
  const affichage = PHOTO && !Q.has('ecran') ? null : mAffichage.affichage({ ville: graine, bus, regles, visee, camera: regard, fleaux, son, surPause: x => { arret = x; } });
  if (PHOTO && !affichage) visee.actif(false);

  /* Le ciel répond au fléau. Un météore seul tombe en plein jour ; la pluie de météores change la lumière. */
  const CIELS = { tornade: 'tornade', seisme: 'seisme', foudre: 'orage', vague: 'vague' }; let pluie = 0, reste = 0;
  bus.sur('fleau', ({ id, phase, pluie: averse }) => {
    if (phase === 'debut') { dresser(); if (id === 'meteore') pluie += averse ? 3 : 1; const a = CIELS[id] ?? (pluie > 2 ? 'meteores' : null); if (a) { ciel.ambiance(a); reste = 4; } } else if (phase === 'fin') reste = Math.min(reste || 2, 2.5);
  });
  bus.sur('impact', dresser);
  const temps = dt => { pluie = Math.max(0, pluie - dt / 5); if (reste > 0 && !occupe() && (reste -= dt) <= 0) ciel.ambiance('jour', 3.5); };

  /* Le sol tremble : son dessin, le toit du joueur et son œil suivent la même secousse que la physique. Vu du ciel, l'œil ne bouge pas. */
  const S = monde.secousse.p, DROIT = [0, 0]; let pieds = 1, bougeait = false;
  const trembler = dt => {
    const bouge = S[0] !== 0 || S[1] !== 0 || S[2] !== 0; if (!bouge && !bougeait) return; bougeait = bouge;
    sol.objet.position.set(S[0], S[1], S[2]); assemblage.pencher(toit, S, DROIT, 1);
    pieds += ((regard.surLeToit ? 1 : 0) - pieds) * Math.min(1, dt * 4); if (!PHOTO) { camera.position.x += S[0] * pieds; camera.position.y += S[1] * pieds; camera.position.z += S[2] * pieds; camera.updateMatrixWorld(); }
  };

  /* L'ordre d'une image : le regard, la cause, la physique, la casse, ce qui suit la casse, le dessin. */
  const avant = new THREE.Vector3(), ici = [0, 0, 0], vers = [0, 0, 0];
  if (!PHOTO) chaque('caméra', regard.avancer, { pause: true });
  chaque('visée', visee.avancer, { reel: true });
  for (const f of fleaux) chaque(f.id, f.avancer, { orne: true });
  chaque('monde', dt => monde.avancer(dt));
  if (!PHOTO) chaque('foule', foule(monde), { orne: true, reel: true });
  chaque('secousse', trembler);
  chaque('structure', dt => structure.avancer(dt));
  chaque('dépliage', dt => pli.avancer(dt));
  for (const [nom, b] of [['sol', sol], ['mer', mer], ['pont', pont], ['vie', vie], ...effets]) chaque(nom, b?.avancer && ((dt, t) => b.avancer(dt, t)), { orne: true });
  chaque('assemblage', () => assemblage.avancer(), { pause: true });
  chaque('ciel', (dt, t) => { temps(dt); ciel.avancer(dt, t); });
  if (son) chaque('son', dt => { camera.getWorldDirection(avant); son.ecoute?.(camera.position.toArray(ici), avant.toArray(vers)); for (const f of fleaux) if (f.actif && f.position) son.suivre?.(f.id, f.position); son.avancer?.(dt); }, { orne: true, pause: true });
  chaque('règles', dt => regles.avancer(dt));
  if (affichage) chaque('affichage', dt => affichage.avancer(dt), { pause: true });

  /* Première image complète derrière l'attente : tous les programmes sont prêts avant le premier coup. */
  await annoncer(0.93, texte('montage.lumiere'));
  const jeu = { contexte, fleaux, effets, batiments, regles, visee, regard, ciel, son, reconstruire, avancer, tours, manques, pli, montes, mer, pont, vie, sol };
  window.__jeu = jeu;
  await mer?.pret;
  /** Dans une autre ville, un défi peut manquer de ce qu'il demande. */
  const impossible = id => !!mRegles.verifier(regles.defis.find(d => d.id === id), ville.immeubles, [...fleaux.map(f => f.id), 'averse']).length;
  return { ...jeu, scene, camera, rendu, net, affichage, impossible };
}

/* ---------- Photo : le temps avance à pas fixe, puis une ou plusieurs vues ---------- */
function photographier({ vie, scene, camera, rendu, regard, fleaux, batiments, contexte, reconstruire, regles, pli, affichage }) {
  const nom = Q.get('scene'), tour = batiments.find(b => b.nom === 'tour'), p = trois(Q.get('p'), tour ? [tour.p[0], tour.p[1] + tour.hauteur * 0.62, tour.p[2] + 2] : [12, 16, 2]);
  const fleau = fleaux.find(f => f.id === nom || f.id + 's' === nom), refaire = +(Q.get('refaire') ?? Infinity);
  if (affichage && Q.get('ecran') !== 'accueil') regles.libre();
  if (nom === 'partie') return enchainer({ vie, scene, camera, rendu, fleaux, batiments, contexte, reconstruire, regles, pli });
  if (nom !== 'ville' && !fleau) return panne(texte('panne.fleau'), nom);
  do avancer(PAS); while (pli.actif);
  const debut = T, pas = jusque => { while (T - debut < jusque - 1e-6) { if (T - debut >= refaire && !pas.fait) { pas.fait = true; reconstruire(); } avancer(PAS); } };
  const vise = trois(Q.get('oeil')), cible = trois(Q.get('cible'), [12, 11, 2]), champ = +(Q.get('champ') ?? camera.fov);
  const vues = (Q.get('vues') ?? '').split(';').filter(Boolean).map(v => { const [a, b] = v.includes(':') ? v.split(':') : [Q.get('t') ?? 0, v]; return { t: +a.replace('i', ''), choc: a.startsWith('i'), v: trois(b, null) }; });
  if (!vues.length) vues.push({ t: +(Q.get('t') ?? 0), v: vise ? [...vise, ...cible, champ] : null });
  const n = vues.length === 1 ? 1 : vues.length <= 4 ? 2 : 3, lignes = Math.ceil(vues.length / n), a = innerWidth / n, b = innerHeight / lignes, releves = [], toit = camera.position.clone(), droit = camera.quaternion.clone();
  let impact = null; contexte.bus.sur('impact', () => { impact ??= T - debut; });
  rendu.setScissorTest(vues.length > 1); fleau?.lancer({ p, force: +(Q.get('force') ?? 1), pluie: Q.has('averse') });
  vues.forEach(({ t, choc, v }, i) => {
    const depart = performance.now(), avant = T;
    if (choc) { for (let k = 0; k < 900 && impact === null; k++) pas(T - debut + PAS); t += impact ?? 0; }
    pas(t); camera.aspect = a / b; camera.up.set(0, 1, 0);
    if (v) { camera.position.set(v[0], v[1], v[2]); camera.lookAt(v[3], v[4], v[5]); } else { const o = contexte.monde.secousse.p; camera.position.set(toit.x + o[0], toit.y + o[1], toit.z + o[2]); camera.quaternion.copy(droit); }
    camera.fov = v?.[6] ?? champ; camera.updateProjectionMatrix(); camera.updateMatrixWorld();
    const x = (i % n) * a, y = innerHeight - (Math.floor(i / n) + 1) * b; rendu.setViewport(x, y, a, b); rendu.setScissor(x, y, a, b);
    for (const [, e] of window.__jeu.effets) e.trier?.(camera); vie?.trier?.(camera);
    for (let k = 0; k < 4000 && contexte.assemblage.etat().attente; k++) contexte.assemblage.avancer();   // le serveur est lent, l'image montre ce que verrait le Mac
    const d = performance.now(); console.info(`simulation : ${((d - depart) / 1000).toFixed(1)} s pour ${(T - avant).toFixed(2)} s de jeu`); rendu.render(scene, camera); const gl = rendu.getContext(); gl.readPixels(0, 0, 1, 1, gl.RGBA, gl.UNSIGNED_BYTE, new Uint8Array(4));   // attend que l'image soit vraiment faite
    console.info(`${(performance.now() / 1000).toFixed(1)} s, image ${i + 1} à t = ${t.toFixed(2)} (${((performance.now() - d) / 1000).toFixed(1)} s de dessin)`);
    releves.push({ t, appels: rendu.info.render.calls, triangles: rendu.info.render.triangles, tour: tour && +contexte.structure.etat(tour.immeuble).tenu.toFixed(2), ...contexte.monde.mesure });
  });
  return releves;
}

/** Une partie entière dans la même page : chaque fléau sur ce que le précédent a laissé, puis la ville remontée, comparée à celle du départ.
    `partie=fleau:x,y,z:force:instant de l'image;…` L'instant se compte depuis le lancer. */
function enchainer({ vie, scene, camera, rendu, fleaux, batiments, contexte, reconstruire, regles, pli }) {
  const { monde, structure, assemblage } = contexte, coups = (Q.get('partie') ?? 'meteore:12.4,13,2.8:1:9;seisme:4,0,8:1:5;tornade:-3,0,-6:0.5:8;foudre:-18.6,20,-6.2:1:2.6').split(';').map(c => { const [id, p, force, t] = c.split(':'); return { id, p: trois(p), force: +force, t: +t }; });
  const n = 2, total = coups.length + 2, a = innerWidth / n, b = innerHeight / Math.ceil(total / n), releves = []; let erreurs = 0, place = 0, pire = 0;
  const dire = console.error; console.error = (...x) => { erreurs++; dire(...x); };
  const pas = s => { for (let fin = T + s; T < fin - 1e-6;) { avancer(PAS); pire = Math.max(pire, monde.mesure.ms); } };
  const vider = () => { for (let k = 0; k < 4000 && assemblage.etat().attente; k++) assemblage.avancer(); };
  const etat = () => ({ corps: monde.mesure.corps, reveilles: monde.mesure.reveilles, solides: monde.w.bodies.len(), formes: monde.w.colliders.len(), groupes: structure.groupes.size, attente: structure.attente, intacts: batiments.filter(x => x.immeuble.intact).length, tombes: batiments.filter(x => x.tenu() < 0.6).length, vie: vie?.etat() });
  function image(quoi) {
    vider(); camera.aspect = a / b; camera.updateProjectionMatrix(); for (const [, e] of window.__jeu.effets) e.trier?.(camera); vie?.trier?.(camera);
    const x = (place % n) * a, y = innerHeight - (Math.floor(place / n) + 1) * b; place++; rendu.setScissorTest(true); rendu.setViewport(x, y, a, b); rendu.setScissor(x, y, a, b); rendu.render(scene, camera);
    releves.push({ quoi, t: +T.toFixed(1), triangles: rendu.info.render.triangles, appels: rendu.info.render.calls, erreurs, pireMs: Math.round(pire), fautes: tours.filter(f => f.fautes).map(f => f.nom), ...etat() }); pire = 0; console.info(`${(performance.now() / 1000).toFixed(0)} s`, JSON.stringify(releves.at(-1)));
  }
  /** La ville seule, carton et sol, sans rien de ce qui vit : deux villes pareilles donnent les mêmes points. */
  function portrait() {
    const cache = scene.children.flatMap(o => o.name === 'ciel' ? o.children : [o]).filter(o => o.visible && !o.isLight && !o.isCamera && o.name !== 'carton' && o.name !== 'sol' && !o.children.some(x => x.isLight)), cible = new THREE.WebGLRenderTarget(960, 600), P = new Uint8Array(960 * 600 * 4);
    vider(); for (const o of cache) o.visible = false; camera.aspect = 1.6; camera.updateProjectionMatrix(); rendu.setScissorTest(false); rendu.setRenderTarget(cible); rendu.clear(); rendu.render(scene, camera); rendu.readRenderTargetPixels(cible, 0, 0, 960, 600, P); rendu.setRenderTarget(null);
    for (const o of cache) o.visible = true; cible.dispose(); return P;
  }
  const ecart = (A, B) => { let d = 0, fort = 0, x0 = 960, x1 = 0, y0 = 600, y1 = 0; for (let i = 0; i < A.length; i += 4) { const e = Math.max(Math.abs(A[i] - B[i]), Math.abs(A[i + 1] - B[i + 1]), Math.abs(A[i + 2] - B[i + 2])); if (e > 2) d++; if (e > 24) { fort++; const k = i / 4, x = k % 960, y = 599 - Math.floor(k / 960); x0 = Math.min(x0, x); x1 = Math.max(x1, x); y0 = Math.min(y0, y); y1 = Math.max(y1, y); } } return { points: A.length / 4, differents: d, nets: fort, ou: fort ? [x0, y0, x1, y1] : null }; };
  regles.libre(); pas(1); image('départ'); const neuve = portrait(); pas(1); const temoin = ecart(neuve, portrait());
  for (const c of coups) {
    const f = fleaux.find(x => x.id === c.id); if (!f) { dire('fléau absent', c.id); continue; }
    const debut = T; f.lancer({ p: c.p, force: c.force }); pas(c.t); image(c.id); while (f.actif && T - debut < 30) pas(0.25); pas(1.5);
    if (f.actif) dire(`${c.id} court encore après 30 s`); console.info('après', c.id, JSON.stringify({ duree: +(T - debut).toFixed(1), score: regles.score, ...etat() }));
  }
  reconstruire(); do avancer(PAS); while (pli.actif); pas(8); image('ville remontée');
  console.error = dire; return [...releves, { comparaison: ecart(neuve, portrait()), temoin }];
}

/** Ce que pèse chaque brique posée dans la scène, en milliers de triangles, ombres non comptées. */
function peser(scene) {
  const l = new Map();
  scene.traverseVisible(o => {
    if (!o.isMesh) return; let q = o; while (q.parent && q.parent !== scene) q = q.parent;
    const g = o.geometry, n = Math.min(g.index?.count ?? g.attributes.position?.count ?? 0, g.drawRange.count) / 3 * (o.isInstancedMesh ? o.count : g.isInstancedBufferGeometry ? g.instanceCount : 1), nom = q.name || o.name || q.type;
    if (Number.isFinite(n)) l.set(nom, (l.get(nom) ?? 0) + n / 1000);
  });
  return Object.fromEntries([...l].sort((a, b) => b[1] - a[1]).slice(0, 10).map(([n, k]) => [n, Math.round(k)]));
}

/* ---------- La boucle ---------- */
function tourner(j) {
  const { rendu, scene, camera, net } = j, chiffres = Q.has('chiffres') ? document.body.appendChild(Object.assign(document.createElement('pre'), { style: 'position:fixed;right:8px;top:8px;margin:0;font:12px ui-monospace,monospace;z-index:40' })) : null;
  // Sous les panneaux internes, finir le mouvement et les éclats déjà engagés.
  // Une vue immobile reste dans la fenêtre jusqu’au prochain changement.
  const vue = new THREE.Matrix4(), projection = new THREE.Matrix4();
  let avant = 0, compte = 0, calcul = 0, enPause = false;
  const relever = window.ricochetCadence === true
    ? cadence(detail => dispatchEvent(new CustomEvent('ricochet-cadence', {detail}))) : null;
  const interrompre = () => { avant = 0; enPause = false; relever?.(0, false); };
  addEventListener('resize', () => { enPause = false; });
  addEventListener('visibilitychange', interrompre);
  addEventListener('ricochet-menu', interrompre);
  rendu.setAnimationLoop(t => {
    if (document.hidden || window.ricochetEntrees?.ouvert) { interrompre(); return; }
    const ms = avant ? t - avant : 16.7; avant = t;
    try {
      const eclats = arret && j.contexte.assemblage.enAttente;
      const dt = Math.min(0.05, ms / 1000), debut = performance.now(), dernier = calcul;
      avancer(dt, j.contexte.monde.permis(dt)); calcul = performance.now() - debut;
      // Un changement de définition vide la toile. La redessiner dans la même image.
      if (!arret) net.mesurer(ms, dernier);
      if (!arret || !enPause || eclats || !vue.equals(camera.matrixWorld) || !projection.equals(camera.projectionMatrix)) {
        rendu.render(scene, camera);
        if (arret) { vue.copy(camera.matrixWorld); projection.copy(camera.projectionMatrix); }
      }
      enPause = arret;
    } catch (e) { rendu.setAnimationLoop(null); panne(texte('panne.coincee'), e); return; }
    relever?.(t, !arret && j.regles.mode !== 'accueil', net.valeur, rendu.domElement);
    if (chiffres && ++compte % 30 === 0) chiffres.textContent = `${ms.toFixed(1)} ms  finesse ${net.valeur.toFixed(2)}\n${rendu.info.render.calls} dessins  ${(rendu.info.render.triangles / 1000).toFixed(0)} k\n${j.contexte.monde.mesure.reveilles} réveillés\n` + tours.filter(b => b.ms > 0.3).map(b => `${b.nom} ${b.ms.toFixed(1)}`).join('\n');
  });
}

try {
  const debut = performance.now(), j = await monter(), monte = performance.now() - debut;
  if (PHOTO) {
    const releves = photographier(j); $('attente').hidden = true;
    if (!window.__erreur) window.__pret = { montage: Math.round(monte), manques, releves, poids: peser(j.scene), fautes: tours.filter(b => b.fautes).map(b => b.nom), lents: Object.fromEntries(tours.filter(b => b.ms > 1).map(b => [b.nom, +b.ms.toFixed(1)])) };
  } else {
    avancer(PAS); await j.rendu.compileAsync(j.scene, j.camera); j.rendu.render(j.scene, j.camera);
    await annoncer(1); $('attente').classList.add('finie'); setTimeout(() => { $('attente').hidden = true; }, 800);
    tourner(j); window.__pret = { montage: Math.round(monte), manques };
    // Un défi reçu se présente d'abord. Le bouton de la galerie, lui, lance le sien tout de suite.
    if (recu) j.affichage?.accueillir(recu.refus || j.impossible(recu.id) ? { refus: true } : recu); else if (IDS.includes(Q.get('jouer'))) j.regles.defi(Q.get('jouer'));
  }
} catch (e) { panne(texte('panne.piece'), e); }
