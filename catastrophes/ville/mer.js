/* La mer d'un théâtre de papier : des bandes bleues découpées en vagues glissent les unes derrière les autres,
   une lèvre d'écume en papier blanc collée sur les plus hautes crêtes, et des bateaux pliés.
   construire({ niveau, terre, bateaux }, contexte) → { objet, avancer(dt,t), collisions, pret,
     niveau(x,z) → hauteur de l'eau maintenant,
     houle(facteur) : 1 calme, 3 agitée ; lissé ici,
     creuser({z, largeur, profondeur}) ou null : l'eau descend dans une bande parallèle à x (profondeur < 0 : elle monte),
     bateaux : [{ p, retourne }], remettre(), vider() }
   L'eau s'arrête à la rive de la ville (`contexte.ville.terre`). `pret` : promesse tenue quand les bateaux sont chargés. */
import * as THREE from 'three';
import { GLTFLoader } from 'three/addons/loaders/GLTFLoader.js';
import { mergeGeometries } from 'three/addons/utils/BufferGeometryUtils.js';
import { COULEURS as C, hasard } from '../socle/commun.js';
import { commune, habiller, numero } from '../style/matiere.js';

const DEBUT = -25, PAS = 3.1, FIN = -285, FOND = 1.4, LARGE = 236, PROFOND = 3.5, TOUR = 1.8, JUPE = 7;   // mètres
const { sin, cos, abs, min, max, PI, hypot } = Math, doux = x => { x = min(1, max(0, x)); return x * x * (3 - 2 * x); };

/* ---------- Le découpage ---------- */
/** Où couper une vague, de −0,5 à 0,5 : la pointe (0) est toujours un point. Au loin, moins de points et de rangs. */
const FIN_PRES = { coupes: [-0.5, -0.4, -0.3, -0.2, -0.1, 0, 0.1, 0.2, 0.3, 0.4], rangs: [0, 0.25, 0.5, 0.75, 1] }, FIN_LOIN = { coupes: [-0.5, -0.3, -0.12, 0, 0.12, 0.3], rangs: [0, 0.6, 1] };
/** Une suite de vagues, chacune avec sa largeur et son élan. */
function profil(r, { large: [l0, l1], haut: [h0, h1], ecume: part, decoupe }) {
  const pts = []; let x = -LARGE / 2;
  while (x < LARGE / 2) {
    const l = r.entre(l0, l1), h = r.entre(h0, h1), penche = r.entre(0.8, 1.3), blanche = h > h0 + (h1 - h0) * (1 - part) * r.entre(0.8, 1.2);
    for (const u of decoupe.coupes) { const c = Math.pow(1 - abs(sin(PI * u)), 1.25); pts.push([x + (u + 0.5) * l + penche * c * h, 0.42 + h * c + r.entre(-0.025, 0.025), blanche ? c * h / h1 : 0]); }
    x += l;
  }
  return pts;
}
/** Le papier monte en s'arrondissant, jusqu'à pencher un peu vers nous. s : 0 au pied, 1 au bord découpé. */
const surface = (x, h, s, o, e = 0) => { const a = s * TOUR; o[0] = x; o[1] = h * (1 - cos(a)) / (1 - cos(TOUR)) + e * 0.3; o[2] = PROFOND * (1 - sin(a)) + e; return o; };
/** `ombrer`, facultatif, ajoute à la suite du même index les triangles du relevé d'ombre ; `userData` garde les deux plages. */
function geometrie(faire, ombrer) {
  const P = [], U = [], K = [], I = [], papier = numero('papier'), chant = numero('tranche-papier');
  const sommet = (p, u, v, c = papier) => (P.push(...p), U.push(u, v), K.push(c, 0), P.length / 3 - 1), carre = (a, b, c, d) => I.push(a, b, c, a, c, d);
  faire({ sommet, carre, chant });
  const g = new THREE.BufferGeometry(), vus = I.length; ombrer?.({ sommet, carre }); g.setIndex(I.slice(0, vus));
  g.setAttribute('position', new THREE.Float32BufferAttribute(P, 3)); g.setAttribute('uv', new THREE.Float32BufferAttribute(U, 2)); g.setAttribute('couche', new THREE.Float32BufferAttribute(K, 2));
  g.computeVertexNormals(); g.setIndex(I); g.setDrawRange(0, vus); g.userData = { vus, ombre: I.length - vus }; return g;
}
const bande = (pts, { rangs }) => geometrie(({ sommet, carre, chant }) => {
  const N = rangs.length - 1, v = [0, 0, 0]; let avant, bord;
  for (const [x, h] of pts) {
    const col = []; for (let k = 0; k <= N; k++) col.push(sommet(surface(x, h, rangs[k], v), x, rangs[k] * 4));
    surface(x, h, 1, v); const a = sommet(v, x, 0, chant), b = sommet([v[0], v[1] + 0.02, v[2] - 0.09], x, 1, chant);
    if (avant) { for (let k = 0; k < N; k++) carre(avant[k], col[k], col[k + 1], avant[k + 1]); carre(bord[0], a, b, bord[1]); }
    avant = col; bord = [a, b];
  }
  const x0 = pts[0][0], x1 = pts.at(-1)[0];   // sous le pied, la feuille descend : rien ne se voit dessous quand une vague la lève
  carre(sommet([x0, -JUPE, PROFOND], x0, -JUPE), sommet([x1, -JUPE, PROFOND], x1, -JUPE), sommet([x1, 0, PROFOND], x1, 0), sommet([x0, 0, PROFOND], x0, 0));
}, ({ sommet, carre }) => { // l'ombre : le même bord découpé, sur une seule feuille droite cachée derrière la bande
  const v = [0, 0, 0]; let avant;
  for (const [x, h] of pts) { surface(x, h, 1, v); const col = [sommet([x, -0.3, v[2] - 0.35], x, 0), sommet(v, x, 1)]; if (avant) carre(avant[0], col[0], col[1], avant[1]); avant = col; }
});
const ecume = (pts, r, loin) => geometrie(({ sommet, carre, chant }) => {
  const v = [0, 0, 0]; let avant;
  pts.forEach(([x, h, c], i) => {
    if (c < 0.07) { avant = null; return; }
    const bas = 1 - 0.05 - 0.34 * Math.pow(c, 0.7) * (i % 2 ? 1 : 0.72) * r.entre(0.85, 1.15), col = [bas, (bas + 1.03) / 2, 1.03].map((s, k) => sommet(surface(x, h + 0.05, s, v, 0.09), x, k * 0.4));
    surface(x, h + 0.05, bas, v, 0.09); const d = sommet(v, x, 1, chant), e = sommet([v[0], v[1], v[2] - 0.08], x, 0, chant);
    surface(x, h + 0.05, 1.03, v, 0.09); const f = sommet(v, x, 0, chant), g = sommet([v[0], v[1], v[2] - 0.1], x, 1, chant);
    if (avant) { const a = avant; carre(a[0], col[0], col[1], a[1]); carre(a[1], col[1], col[2], a[2]); carre(a[5], f, g, a[6]); if (!loin) carre(a[4], e, d, a[3]); }
    avant = [...col, d, e, f, g];
  });
});

/* ---------- La rive : le papier de la mer s'arrête où la terre commence ---------- */
function rive(terre) {
  const L = 256, H = 128, d = new Uint8Array(L * H), boite = [-125, -130, 250, 132];
  for (let j = 0, o = 0; j < H; j++) for (let i = 0; i < L; i++, o++) d[o] = max(0, min(255, 127.5 + 16 * terre(boite[0] + (i + 0.5) / L * boite[2], boite[1] + (j + 0.5) / H * boite[3])));
  const t = new THREE.DataTexture(d, L, H, THREE.RedFormat); t.minFilter = t.magFilter = THREE.LinearFilter; t.unpackAlignment = 1; t.needsUpdate = true;
  return { uRive: { value: t }, uBoite: { value: new THREE.Vector4(...boite) } };
}
function couper(s, uniformes) {
  Object.assign(s.uniforms, uniformes);
  s.vertexShader = s.vertexShader.replace('void main() {', 'varying vec2 vRive;\nvoid main() {').replace('#include <project_vertex>', '#include <project_vertex>\nvRive = (modelMatrix * instanceMatrix * vec4(transformed, 1.0)).xz;');
  s.fragmentShader = s.fragmentShader.replace('void main() {', `varying vec2 vRive; uniform sampler2D uRive; uniform vec4 uBoite;
void main() { vec2 ou = (vRive - uBoite.xy) / uBoite.zw; if (ou.x > 0.0 && ou.x < 1.0 && ou.y > 0.0 && ou.y < 1.0 && texture2D(uRive, ou).r > 0.505) discard;`);
}
function papierDeMer(uniformes) {
  const base = commune({ cote: THREE.DoubleSide }), m = base.clone(), o = new THREE.MeshDepthMaterial({ side: THREE.DoubleSide });
  m.defines = { ...base.defines }; m.onBeforeCompile = (s, r) => { base.onBeforeCompile(s, r); couper(s, uniformes); }; m.customProgramCacheKey = () => base.customProgramCacheKey() + 'mer';
  o.onBeforeCompile = s => couper(s, uniformes); o.customProgramCacheKey = () => 'ombre-mer';
  return { m, o };
}

/* ---------- Les bateaux ---------- */
const MODELES = { plie: {}, 'plie-jaune': {}, voilier: {}, cargo: { lourd: 1 } };
async function charger(nom) {
  const { scene } = await new GLTFLoader().loadAsync(new URL(`../formes/bateau-${nom}.glb`, import.meta.url).href), parts = []; scene.updateMatrixWorld(true);
  scene.traverse(o => {
    if (!o.isMesh) return;
    const [matiere, couleur] = o.material.name.split('_'), g = new THREE.BufferGeometry(), c = new THREE.Color(C[couleur] ?? C.blanc), src = o.geometry.clone().applyMatrix4(o.matrixWorld);
    g.setAttribute('position', src.index ? src.toNonIndexed().attributes.position : src.attributes.position); g.computeVertexNormals();
    habiller(g, { forme: 'boite', matiere }, { graine: parts.length + 1 });
    g.setAttribute('color', new THREE.Float32BufferAttribute(Float32Array.from({ length: g.attributes.position.count * 3 }, (_, i) => c.getComponent?.(i % 3) ?? [c.r, c.g, c.b][i % 3]), 3)); parts.push(g);
  });
  return mergeGeometries(parts);
}
/** [modèle, x, z, cap, échelle, vitesse] : au large, puis les mouillages que donne la ville. */
const LARGE_MER = [['plie', -13, -50, 0.25, 1.5], ['voilier', 9, -56, -0.2, 1.35], ['plie-jaune', 41, -55, 2.9, 1.35], ['cargo', -42, -86, 0, 1.15, 1.1], ['voilier', 40, -84, 0.3, 1.8], ['plie', -66, -62, 0.5, 1.8], ['plie-jaune', -8, -98, -0.3, 2.1]];
function flotte(r, mouillages, liste = LARGE_MER) {
  const petits = ['plie-jaune', 'voilier', 'plie'];
  return [...liste, ...(mouillages ?? []).map(([x, z, cap], i) => [petits[i % 3], x, z, cap, 0.95])].map(([modele, x, z, cap, e, file = 0]) =>
    ({ modele, x0: x, z0: z, cap, e, file, lourd: modele === 'cargo' ? 3 : 1, flot: modele === 'cargo' ? -0.35 : 0.34, long: (modele === 'cargo' ? 8 : 2.4) * e, phase: r() * 6, p: [x, 0, z], y: 0, vy: 0, roulis: 0, vr: 0, tangage: 0, vt: 0, dx: 0, dz: 0, vx: 0, vz: 0, eau: 0, retourne: false }));
}

export function construire(opts = {}, contexte = {}) {
  const ville = contexte.ville, niveauMoyen = opts.niveau ?? ville?.niveauMer ?? -1.4, terre = opts.terre ?? ville?.terre, r = hasard(opts.graine ?? 'mer'), objet = new THREE.Group(); objet.name = 'mer';
  const { m, o: ombre } = papierDeMer(rive(terre ?? (() => -9))), M = new THREE.Matrix4(), T = new THREE.Color();
  /* Les rangs : plus ils sont loin, plus ils sont grands et espacés. */
  const rangs = [], tons = [[C.mer, C.mer, 0], [C.mer, C.bleu, 0.5], [C.mer, C.ciel, 0.25], [C.bleu, C.bleuFonce, 0.15], [C.mer, C.turquoise, 0.35]];
  for (let z = DEBUT, i = 0; z > FIN; i++) { const e = 1 + max(0, -z - 60) / 75; rangs.push({ i, z, e, sorte: i % 2, loin: z < -74, sens: i % 2 ? 1 : -1, x: r.entre(-3, 3), phase: r() * 6.28, leve: 0, pente: 0, glisse: 0, haut: 1 }); z -= PAS * e; }
  // au loin, des vagues plus longues et moins d'écume : la mer s'apaise vers le fond
  const PRES = { large: [5.5, 10], haut: [0.55, 1.35], ecume: 0.6, decoupe: FIN_PRES }, LOIN = { large: [8, 15], haut: [0.45, 1.05], ecume: 0.3, decoupe: FIN_LOIN }, profils = [PRES, PRES, LOIN, LOIN].map(o => profil(r, o)), lots = [];
  for (const sorte of [0, 1]) for (const loin of [false, true]) {
    const l = rangs.filter(q => q.sorte === sorte && q.loin === loin), faire = (g, teinte, porte) => { const k = new THREE.InstancedMesh(g, m, l.length); k.frustumCulled = false; k.receiveShadow = true; k.userData.dessus = false; k.castShadow = porte; if (porte) { const { vus, ombre: n } = g.userData; k.customDepthMaterial = ombre; k.onBeforeShadow = () => g.setDrawRange(vus, n); k.onAfterShadow = () => g.setDrawRange(0, vus); } l.forEach((q, i) => k.setColorAt(i, teinte(q))); objet.add(k); return k; };
    const dessin = profils[sorte + (loin ? 2 : 0)]; let choix = -1;
    lots.push({ sorte, l, bleu: faire(bande(dessin, loin ? FIN_LOIN : FIN_PRES), () => { let n; do n = r.entier(0, tons.length - 1); while (n === choix); choix = n; return T.set(tons[n][0]).lerp(new THREE.Color(tons[n][1]), tons[n][2]); }, !loin),
      blanc: faire(ecume(dessin, r, loin), () => T.set(C.blanc), false) });
  }

  let houle = 1, veut = 1, phase = 0, creux = null, temps = 0;
  const bateaux = flotte(r, ville?.places?.bateaux, opts.bateaux), groupes = [];
  const rang = z => { let a = 0, b = rangs.length - 1; if (z >= rangs[0].z) return 0; if (z <= rangs[b].z) return b; while (b - a > 1) { const n = (a + b) >> 1; if (rangs[n].z >= z) a = n; else b = n; } return a + (rangs[a].z - z) / (rangs[a].z - rangs[b].z); };
  const hautDe = q => niveauMoyen + q.leve + 0.12 * q.e * q.haut;
  function niveau(x, z) { const f = rang(z), i = Math.floor(f), a = rangs[i], b = rangs[min(i + 1, rangs.length - 1)]; return hautDe(a) + (hautDe(b) - hautDe(a)) * (f - i); }

  function poserRangs() {
    for (const q of rangs) {
      const s = phase + q.i * 0.82, c = creux ? 1 - doux(abs(q.z - creux.z) / max(1, creux.largeur)) : 0;
      q.leve = 0.2 * q.e * Math.pow(houle, 1.5) * sin(s) - (creux ? creux.profondeur * c : 0);
      q.pente = 0.05 * houle * cos(s); q.glisse = q.x + q.sens * (1.5 + 0.5 * houle) * q.e * sin(phase * 0.55 + q.phase * 0.25); q.haut = 1 + 0.4 * (houle - 1);
    }
  }
  const mettre = q => { const cx = cos(q.pente), sx = sin(q.pente), e = q.e, h = e * q.haut, y = niveauMoyen + q.leve - 0.6 * e; M.set(e, 0, 0, q.glisse, 0, h * cx, -e * sx, y, 0, h * sx, e * cx, q.z, 0, 0, 0, 1); };
  function dessiner() {
    for (const { l, bleu, blanc } of lots) { for (let i = 0; i < l.length; i++) { mettre(l[i]); bleu.setMatrixAt(i, M); blanc.setMatrixAt(i, M); } bleu.instanceMatrix.needsUpdate = blanc.instanceMatrix.needsUpdate = true; }
  }

  const E = new THREE.Euler(0, 0, 0, 'YXZ'), Q = new THREE.Quaternion(), P = new THREE.Vector3(), Z = new THREE.Vector3(); E.order = 'YZX';   // cap, puis tangage, puis roulis
  function flotter(b, dt) {
    const bx = cos(b.cap), bz = -sin(b.cap), n = niveau(b.p[0], b.p[2]), l = b.long, tang = Math.atan2(niveau(b.p[0] + bx * l, b.p[2] + bz * l) - niveau(b.p[0] - bx * l, b.p[2] - bz * l), 2 * l);
    const w = 2 * b.e, roul = Math.atan2(niveau(b.p[0] + bz * w, b.p[2] - bx * w) - niveau(b.p[0] - bz * w, b.p[2] + bx * w), 2 * w), k = 9 / b.lourd;
    b.eau += ((b.retourne ? 0.35 * b.e : 0) - b.eau) * min(1, dt * 0.4);
    // Un bateau a deux repos : droit, ou la quille en l'air. Entre les deux, il bascule.
    b.vr += (k * sin(2 * (roul * 1.3 - b.roulis)) / 2 - b.vr * 0.9) * dt; b.roulis += b.vr * dt; b.vt += (k * 1.4 * (tang - b.tangage) - b.vt * 1.6) * dt; b.tangage += b.vt * dt;
    b.vy += (16 / b.lourd * (n - b.eau - b.y) - b.vy * 2.4) * dt; b.y += b.vy * dt;
    b.vx -= (b.vx * 0.9 + b.dx * 0.06) * dt; b.vz -= (b.vz * 0.9 + b.dz * 0.06) * dt; b.dx += b.vx * dt; b.dz += b.vz * dt;
    if (!b.retourne && cos(b.roulis) < -0.3) { b.retourne = true; contexte.bus?.dire('eau', { p: [b.p[0], n, b.p[2]], vitesse: 5 }); } else if (b.retourne && cos(b.roulis) > 0.3) b.retourne = false;
    if (b.file && !b.retourne) { b.x0 += b.file * dt; if (b.x0 > 128) b.x0 = -128; }
    b.p[0] = b.x0 + b.dx + (b.file ? 0 : 0.8 * sin(temps * 0.21 + b.phase)); b.p[1] = b.y; b.p[2] = b.z0 + b.dz;
  }
  function dessinerBateaux() {
    for (const { mesh, l } of groupes) { for (let i = 0; i < l.length; i++) { const b = l[i]; E.set(b.roulis + 0.03 * sin(temps * 1.1 + b.phase), b.cap + 0.05 * sin(temps * 0.17 + b.phase), b.tangage); mesh.setMatrixAt(i, M.compose(P.set(b.p[0], b.y + b.flot * b.e, b.p[2]), Q.setFromEuler(E), Z.setScalar(b.e))); } mesh.instanceMatrix.needsUpdate = true; }
  }
  function remettre() { for (const b of bateaux) { b.dx = b.dz = b.vx = b.vz = b.vy = b.vr = b.vt = b.roulis = b.tangage = b.eau = 0; b.retourne = false; b.p[0] = b.x0; b.p[2] = b.z0; b.y = niveau(b.x0, b.z0); } houle = veut = 1; creux = null; }
  /** Un choc pousse les bateaux proches, et les couche du côté opposé. */
  function choc({ p, rayon = 3, energie = 10 }) {
    const port = rayon * 2 + 4 + energie * 0.12;
    for (const b of bateaux) {
      const dx = b.p[0] - p[0], dz = b.p[2] - p[2], d = hypot(dx, dz, (b.y - p[1]) * 0.5) + 0.01; if (d > port) continue;
      const f = (1 - d / port) * (1.5 + energie * 0.13) / b.lourd, travers = (dx * sin(b.cap) + dz * cos(b.cap)) / d;
      b.vx += dx / d * f; b.vz += dz / d * f; b.vy += f * 0.8; b.vr += (travers >= 0 ? 1 : -1) * f * 1.5; b.vt += (r() - 0.5) * f * 0.5;
    }
    if (enMer(p)) contexte.bus?.dire('eau', { p: [p[0], niveau(p[0], p[2]), p[2]], vitesse: 4 + energie * 0.25 });
  }
  const enMer = p => p[2] < DEBUT && p[1] < niveauMoyen + 1.6 && (terre ? terre(p[0], p[2]) < 0 : true);
  const coupes = contexte.bus ? [contexte.bus.sur('impact', choc), contexte.bus.sur('remise', remettre), contexte.bus.sur('chute', d => { if (d.vitesse > 2.5 && enMer(d.p)) contexte.bus.dire('eau', { p: [d.p[0], niveau(d.p[0], d.p[2]), d.p[2]], vitesse: d.vitesse }); })] : [];

  function avancer(dt, t = temps + dt) {
    temps = t; houle += (veut - houle) * min(1, dt * 0.9); phase += dt * (0.75 + 0.15 * houle); poserRangs(); dessiner();
    const n = max(1, Math.ceil(dt * 40)); for (let k = 0; k < n; k++) for (const b of bateaux) flotter(b, dt / n);
    dessinerBateaux();
  }
  const pret = Promise.all(Object.keys(MODELES).map(async nom => {
    const l = bateaux.filter(b => b.modele === nom); if (!l.length) return;
    const mesh = new THREE.InstancedMesh(await charger(nom), commune({ sommets: true }), l.length); mesh.castShadow = mesh.receiveShadow = true; mesh.frustumCulled = false; mesh.userData.dessus = false; /* il bouge sans cesse : il relancerait la vue du dessus de toute la ville */ objet.add(mesh); groupes.push({ mesh, l }); dessinerBateaux();
  }));
  poserRangs(); remettre(); dessiner();
  return {
    objet, avancer, niveau, pret, bateaux, remettre, houle(f = 1) { veut = max(0, min(5, f)); }, creuser(c) { creux = c ?? null; },
    collisions: [{ boite: [300, 2, 260], p: [0, niveauMoyen - FOND - 1, DEBUT - 131], q: [0, 0, 0, 1], matiere: 'papier', donnee: { mer: true } }],
    vider() { for (const f of coupes) f(); objet.traverse(k => k.isInstancedMesh && (k.geometry.dispose(), k.dispose())); objet.removeFromParent(); },
  };
}
