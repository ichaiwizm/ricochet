/* Confettis et lambeaux : des morceaux de la pièce qui vient de rompre, jamais d'une autre couleur.
   Sans rupture, aucun confetti : un choc ne fait que soulever ceux qui sont là.
   L'air freine bien plus une feuille à plat que de chant : c'est ce qui la fait planer, basculer et glisser.
   Posés, ils restent, et retombent si leur support s'en va. Trois appels de dessin, trois pour les ombres.
   effets(contexte) → { avancer(dt,t), vider(), objet, etat() } */
import * as THREE from 'three';
import { COULEURS, GRAVITE, hasard } from '../socle/commun.js';
import { relief } from './relief.js';
import { commune, numero } from '../style/matiere.js';

const PAR_IMAGE = 70, ATTENTES = 48, SOUFFLES = 8, SONDES = 14, CALME = [0, 0, 0];
const SORTES = [{ nom: 'confettis', nombre: 1100 }, { nom: 'lambeaux', nombre: 300 }, { nom: 'rubans', nombre: 200 }];

/** Une vitesse arrive en nombre ou en vecteur, selon qui parle. */
const allure = v => Array.isArray(v) ? Math.hypot(v[0], v[1], v[2]) : +v || 0;
/** Une feuille mince : deux faces et un chant. `bord` : contour fermé ; `galbe(x,y)` : sa courbe ; `arrache` : largeur de la déchirure. */
function feuille(bord, galbe, { arrache = 0, dos = 'papier', e = 0.025 } = {}) {
  const P = [], U = [], C = [], n = bord.length, rangs = arrache ? [0, 0.55, 1] : [0, 1];
  const point = (k, i, cote) => { const b = bord[(i + n) % n], x = b[0] * rangs[k], y = b[1] * rangs[k]; return { x, y, z: galbe(x, y) + cote * e / 2, d: arrache && k === rangs.length - 1 ? 1 : 0 }; };
  const tri = (a, b, c, sorte) => { for (const q of [a, b, c]) { P.push(q.x, q.y, q.z); U.push(q.x, q.y); C.push(sorte, q.d); } };
  for (const cote of [1, -1]) for (let i = 0; i < n; i++) for (let k = 0; k < rangs.length - 1; k++) {
    const a = point(k, i, cote), b = point(k + 1, i, cote), c = point(k + 1, i + 1, cote), d = point(k, i + 1, cote), s = numero(cote > 0 ? 'papier' : dos);
    if (cote > 0) { tri(a, b, c, s); if (k) tri(a, c, d, s); } else { tri(a, c, b, s); if (k) tri(a, d, c, s); }
  }
  const chant = numero(arrache ? 'dechiree' : 'tranche-papier'), K = rangs.length - 1;
  for (let i = 0; i < n; i++) { const a = point(K, i, 1), b = point(K, i, -1), c = point(K, i + 1, -1), d = point(K, i + 1, 1); tri(a, b, c, chant); tri(a, c, d, chant); }
  const g = new THREE.BufferGeometry();
  g.setAttribute('position', new THREE.Float32BufferAttribute(P, 3)); g.setAttribute('uv', new THREE.Float32BufferAttribute(U, 2)); g.setAttribute('couche', new THREE.Float32BufferAttribute(C, 2)); g.computeVertexNormals();
  return g;
}
function formes() {
  const r = hasard('lambeaux'), dechire = (n, l, h) => Array.from({ length: n }, (_, i) => { const a = i / n * Math.PI * 2, c = Math.cos(a), s = Math.sin(a), k = 1 / Math.max(Math.abs(c), Math.abs(s)) ** 0.7 * r.entre(0.72, 1.1); return [c * k * l / 2, s * k * h / 2]; });
  return [
    feuille([[-0.5, -0.31], [0.47, -0.34], [0.5, 0.3], [-0.46, 0.33]], (x, y) => 0.12 * x * x + 0.05 * y),
    feuille(dechire(15, 1, 0.8), (x, y) => 0.42 * x * x - 0.2 * y * y + 0.1 * x * y, { arrache: 1, dos: 'kraft' }),
    feuille(dechire(17, 1.5, 0.3), (x, y) => 0.13 * Math.sin(x * 4.2) + 0.25 * x * y, { arrache: 1, dos: 'kraft' }),
  ];
}

export function effets(contexte) {
  const { scene, bus, monde, ville } = contexte, r = hasard('confettis'), sol = relief(ville);
  const objet = new THREE.Group(); objet.name = 'confettis'; scene.add(objet);
  const G = formes(), total = SORTES.reduce((n, s) => n + s.nombre, 0), blanc = new THREE.Color(COULEURS.blanc), teinte = new THREE.Color(), M = new THREE.Matrix4();
  const maille = SORTES.map((s, i) => {
    const m = new THREE.InstancedMesh(G[i], commune(), s.nombre); m.name = s.nom; m.frustumCulled = false; m.castShadow = m.receiveShadow = true; m.instanceMatrix.setUsage(THREE.DynamicDrawUsage);
    for (let k = 0; k < s.nombre; k++) { m.setMatrixAt(k, M.makeScale(0, 0, 0)); m.setColorAt(k, blanc); } m.count = 0; objet.add(m); return m;
  });

  /* ---------- État : 0 absent, 1 en l'air, 2 se couche, 3 posé ---------- */
  const etat = new Uint8Array(total), p = new Float32Array(total * 3), v = new Float32Array(total * 3), q = new Float32Array(total * 4), w = new Float32Array(total * 4), taille = new Float32Array(total), base = new Float32Array(total), plat = new Float32Array(total);
  const debut = []; SORTES.reduce((n, s, i) => (debut[i] = n, n + s.nombre), 0); const suivant = SORTES.map(() => 0), sorteDe = new Uint8Array(total); SORTES.forEach((s, i) => sorteDe.fill(i, debut[i], debut[i] + s.nombre));
  const Q = new THREE.Quaternion(), D = new THREE.Quaternion(), N = new THREE.Vector3(), Y = new THREE.Vector3(0, 1, 0), X = new THREE.Vector3(), E = new THREE.Vector3(), P3 = [0, 0, 0], V3 = [0, 0, 0], S3 = [0, 0, 0], sale = [false, false, false];
  const S = Array.from({ length: SOUFFLES }, () => ({ x: 0, y: 0, z: 0, portee: 0, force: 0, age: 9 }));
  const A = Array.from({ length: ATTENTES }, () => ({ n: 0, grands: 0, x: 0, y: 0, z: 0, nx: 0, ny: 0, nz: 0, v: 0, etendue: 0, couleur: '' }));

  function naitre(a, sorte) {
    // Le plus ancien posé laisse sa place ; une feuille en plein vol, jamais.
    for (let n = 0; n < 12 && etat[debut[sorte] + suivant[sorte]] === 1; n++) suivant[sorte] = (suivant[sorte] + 1) % SORTES[sorte].nombre;
    const k = debut[sorte] + suivant[sorte], i3 = k * 3, i4 = k * 4; suivant[sorte] = (suivant[sorte] + 1) % SORTES[sorte].nombre;
    if (etat[k] === 1) return;
    maille[sorte].count = Math.max(maille[sorte].count, k - debut[sorte] + 1);
    nes++; etat[k] = 1; const e = a.etendue, l = 0.85, el = a.v * r.entre(0.25, 1.1) * (sorte ? 0.7 : 1);
    p[i3] = a.x + r.entre(-e, e) * (1 - Math.abs(a.nx)); p[i3 + 1] = a.y + r.entre(-e, e) * (1 - Math.abs(a.ny)); p[i3 + 2] = a.z + r.entre(-e, e) * (1 - Math.abs(a.nz));
    v[i3] = (a.nx + r.entre(-l, l)) * el; v[i3 + 1] = (a.ny + r.entre(-0.3, 1)) * el + 1; v[i3 + 2] = (a.nz + r.entre(-l, l)) * el;
    Q.set(r() - 0.5, r() - 0.5, r() - 0.5, r() - 0.5).normalize(); Q.toArray(q, i4);
    N.set(r() - 0.5, (r() - 0.5) * 0.4, r() - 0.5).normalize(); w[i4] = N.x; w[i4 + 1] = N.y; w[i4 + 2] = N.z; w[i4 + 3] = r.entre(5, 16) * (r() < 0.5 ? -1 : 1);
    const u = r(); taille[k] = sorte === 0 ? 0.27 + 0.3 * u : sorte === 1 ? 0.45 + 0.85 * u * u : 0.55 + 0.7 * u * u;
    base[k] = sol(p[i3], p[i3 + 2]); plat[k] = 0;
    teinte.set(a.couleur || COULEURS.kraft); if (r() < 0.14) teinte.lerp(blanc, 0.35); maille[sorte].setColorAt(k - debut[sorte], teinte); maille[sorte].instanceColor.needsUpdate = true;
  }

  const palette = new Array(10); let rang = 0, repit = 0, nes = 0;
  const quitter = [
    bus.sur('rupture', ({ p: o, n = [0, 1, 0], aire = 1, vitesse = 3, couleur }) => {
      const vit = Math.min(allure(vitesse), 14), dose = Math.min(16, 0.6 + aire * (1 + vit * 0.3)); palette[rang++ % palette.length] = couleur;
      let c = null, vide = null;
      for (const a of A) { if (a.n + a.grands <= 0) { vide ??= a; continue; } if (a.couleur === couleur && (a.x - o[0]) ** 2 + (a.y - o[1]) ** 2 + (a.z - o[2]) ** 2 < 1.5) { c = a; break; } }
      if (!c) { if (!vide) return; c = vide; c.n = c.grands = 0; c.x = o[0]; c.y = o[1]; c.z = o[2]; c.nx = n[0]; c.ny = n[1]; c.nz = n[2]; c.v = 0; c.etendue = 0; c.couleur = couleur; }
      c.v = Math.max(c.v, 5 + vit * 0.8); c.etendue = Math.max(c.etendue, 0.35 * Math.sqrt(Math.min(aire, 12))); c.n = Math.min(26, c.n + dose * 0.75); c.grands = Math.min(8, c.grands + dose * 0.2);
    }),
    bus.sur('impact', ({ p: o, energie = 10 }) => souffler(o, 2.5 + Math.sqrt(energie) * 1.1, 4 + Math.sqrt(energie) * 2.2)),
    // Ce qui s'écrase lâche encore quelques papiers, aux couleurs qui viennent de rompre, et souffle ceux qui étaient posés.
    bus.sur('chute', ({ p: o, masse = 1, vitesse = 0, energie }) => {
      const e = energie ?? 0.5 * masse * allure(vitesse) ** 2; if (e < 120 || !rang) return;
      const c = A.find(a => a.n + a.grands <= 0); if (c) { const k = Math.cbrt(e); c.x = o[0]; c.y = o[1] + 0.3; c.z = o[2]; c.nx = c.nz = 0; c.ny = 0.9; c.v = 3 + Math.min(7, k * 0.5); c.etendue = 0.5; c.couleur = r.parmi(palette) ?? palette[0]; c.n = Math.min(9, k * 0.45); c.grands = Math.min(2, k * 0.1); }
      if (e > 400 && repit <= 0) { repit = 0.25; souffler(o, 2 + Math.cbrt(e) * 0.28, 2 + Math.cbrt(e) * 0.45); }
    }),
    bus.sur('remise', () => vider()),
  ];
  function souffler(o, portee, force) {
    let a = S[0]; for (const b of S) if (b.age > a.age) a = b;
    a.x = o[0]; a.y = o[1]; a.z = o[2]; a.portee = portee; a.force = force; a.age = 0;
    for (let k = 0; k < total; k++) if (etat[k] >= 2) { const i = k * 3; if ((p[i] - a.x) ** 2 + (p[i + 1] - a.y) ** 2 + (p[i + 2] - a.z) ** 2 < portee * portee * 0.8) { etat[k] = 1; v[i + 1] += 0.5; } }
  }

  /* ---------- Support : le terrain, ou ce que la physique a de fixe ou d'endormi à cet endroit ---------- */
  let rayon = null, sonde = 0;
  function support(k) {
    const i = k * 3; let y = sol(p[i], p[i + 2]);
    if (monde?.w && monde.RAPIER) {
      rayon ??= new monde.RAPIER.Ray({ x: 0, y: 0, z: 0 }, { x: 0, y: -1, z: 0 }); rayon.origin.x = p[i]; rayon.origin.y = p[i + 1] + 0.25; rayon.origin.z = p[i + 2];
      const t = monde.w.castRay(rayon, 40, true); if (t) { const c = t.collider.parent(); if (!c || c.isFixed() || c.isSleeping()) y = Math.max(y, p[i + 1] + 0.25 - t.timeOfImpact); }
    }
    return y;
  }
  function sonder() {
    for (let n = 0, vus = 0; n < SONDES && vus < 260; vus++) {
      sonde = (sonde + 1) % total; const e = etat[sonde]; if (!e) continue;
      n++; const b = support(sonde); if (e >= 2 && b < base[sonde] - 0.12) etat[sonde] = 1; if (e === 1 || b < base[sonde]) base[sonde] = b;
    }
  }

  function voler(k, dt) {
    const i = k * 3, j = k * 4, s = sorteDe[k], W = monde?.vent ?? CALME;
    Q.fromArray(q, j);
    if (etat[k] === 2) {   // se couche à plat, puis ne bouge plus
      N.set(0, 0, 1).applyQuaternion(Q); D.setFromUnitVectors(N, E.copy(Y).multiplyScalar(N.y < 0 ? -1 : 1)); D.multiply(Q); plat[k] += dt; Q.slerp(D, Math.min(1, dt * 9)); Q.toArray(q, j); p[i + 1] += (base[k] + 0.03 + (k % 7) * 0.006 - p[i + 1]) * Math.min(1, dt * 12); if (plat[k] > 0.6) etat[k] = 3; return;
    }
    let ax = W[0], ay = W[1], az = W[2];
    for (const a of S) if (a.age < 0.7) { const x = p[i] - a.x, y = p[i + 1] - a.y, z = p[i + 2] - a.z, d = Math.hypot(x, y, z) + 0.2; if (d < a.portee) { const f = a.force * (1 - d / a.portee) * Math.exp(-a.age * 5) / d; ax += x * f; ay += y * f + 0.35 * f * d; az += z * f; } }
    // Vitesse face à l'air, séparée en travers de la feuille (très freinée) et le long (elle glisse).
    N.set(0, 0, 1).applyQuaternion(Q); let vx = v[i] - ax, vy = v[i + 1] - ay, vz = v[i + 2] - az; const vn = vx * N.x + vy * N.y + vz * N.z, a1 = Math.exp(-(s ? 3.6 : 4.6) * dt), a2 = Math.exp(-0.9 * dt), fn = vn * (a1 - a2);
    vx = vx * a2 + N.x * fn; vy = vy * a2 + N.y * fn; vz = vz * a2 + N.z * fn;
    v[i] = vx + ax; v[i + 1] = vy + ay - GRAVITE * dt; v[i + 2] = vz + az;
    if (monde?.air) { P3[0] = p[i]; P3[1] = p[i + 1]; P3[2] = p[i + 2]; V3[0] = v[i]; V3[1] = v[i + 1]; V3[2] = v[i + 2]; S3[0] = S3[1] = S3[2] = 0; monde.air(P3, V3, S3); v[i] += S3[0] * dt; v[i + 1] += S3[1] * dt; v[i + 2] += S3[2] * dt; }
    // La culbute suit la vitesse de l'air sur la feuille ; l'axe se couche peu à peu en travers du vent relatif.
    const vit = Math.hypot(vx, vy, vz), sens = Math.sign(w[j + 3]) || 1; w[j + 3] += (sens * (1.2 + vit * (s === 1 ? 0.9 : 1.7)) - w[j + 3]) * Math.min(1, dt * 1.6);
    X.set(w[j], w[j + 1], w[j + 2]); D.setFromAxisAngle(X, w[j + 3] * dt); Q.premultiply(D).normalize(); Q.toArray(q, j);
    w[j] += -vz * dt * 0.06; w[j + 2] += vx * dt * 0.06; const l = Math.hypot(w[j], w[j + 1], w[j + 2]) || 1; w[j] /= l; w[j + 1] /= l; w[j + 2] /= l;
    p[i] += v[i] * dt; p[i + 1] += v[i + 1] * dt; p[i + 2] += v[i + 2] * dt;
    const t = sol(p[i], p[i + 2]); if (base[k] < t) base[k] = t;
    if (p[i + 1] < base[k] + 0.04) { p[i + 1] = base[k] + 0.04; const fort = Math.hypot(v[i], v[i + 2]); v[i] *= 0.6; v[i + 2] *= 0.6; v[i + 1] = fort > 5 ? fort * 0.15 : 0; if (fort < 2.5) { etat[k] = 2; plat[k] = 0; v[i] = v[i + 1] = v[i + 2] = 0; } }
  }
  const C = new THREE.Vector3(), T = new THREE.Vector3();
  function avancer(dt) {
    let reste = PAR_IMAGE; repit -= dt;
    for (const a of S) a.age += dt;
    for (const a of A) { while (reste > 0 && a.n >= 1) { naitre(a, 0); a.n--; reste--; } while (reste > 0 && a.grands >= 1) { naitre(a, r() < 0.6 ? 1 : 2); a.grands--; reste--; } if (a.n < 1 && a.grands < 1) { if (r() < a.n) naitre(a, 0); if (r() < a.grands) naitre(a, 1); a.n = a.grands = 0; } }
    sonder();
    for (let k = 0; k < total; k++) {
      if (etat[k] !== 1 && etat[k] !== 2) continue;
      voler(k, dt); const s = sorteDe[k], i = k * 3; M.compose(C.set(p[i], p[i + 1], p[i + 2]), Q, T.setScalar(taille[k])); maille[s].setMatrixAt(k - debut[s], M); sale[s] = true;
    }
    for (let s = 0; s < 3; s++) if (sale[s]) { maille[s].instanceMatrix.needsUpdate = true; sale[s] = false; }
  }
  function vider() { etat.fill(0); for (const a of A) a.n = a.grands = 0; for (const a of S) a.age = 9; suivant.fill(0); palette.fill(undefined); rang = 0; for (const m of maille) m.count = 0; }
  return { avancer, vider, objet, etat() { let vol = 0, poses = 0; for (const e of etat) { if (e === 3) poses++; else if (e) vol++; } return { vol, poses, nes }; },
    liberer() { quitter.forEach(f => f()); scene.remove(objet); for (const m of maille) m.dispose(); for (const g of G) g.dispose(); } };
}
