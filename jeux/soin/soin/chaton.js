// Le chaton roux : un petit pain de pâte qui dort au bout du comptoir. Forme fondue d'un seul bloc, calculée au départ.
import * as T from 'three';
import { mergeGeometries } from 'three/addons/utils/BufferGeometryUtils.js';
import { pate } from './matiere.js';
import { boudin, galet, mets } from './formes.js';

const { min, max, sqrt, abs, sin, exp } = Math, borne = (x, a, b) => min(b, max(a, x)), doux = (a, b, x) => { const t = borne((x - a) / (b - a), 0, 1); return t * t * (3 - 2 * t); };
const ROUX = new T.Color('#ee8a2c'), CLAIR = new T.Color('#f7ab55'), VENTRE = new T.Color('#fbd9a8'), OREILLE = new T.Color('#de5f3a'), RAYE = new T.Color('#d96a1c'), BRUN = '#3a1a14';

// --- distances : boule écrasée, boudin qui s'amincit, soudure ronde
const boule = (x, y, z, cx, cy, cz, a, b, c) => { const X = x - cx, Y = y - cy, Z = z - cz, k = sqrt((X / a) ** 2 + (Y / b) ** 2 + (Z / c) ** 2); if (k < 1e-4) return -min(a, b, c); return k * (k - 1) / sqrt((X / a / a) ** 2 + (Y / b / b) ** 2 + (Z / c / c) ** 2); };
const brin = (x, y, z, A, B, r, s) => { const bx = B[0] - A[0], by = B[1] - A[1], bz = B[2] - A[2], h = borne(((x - A[0]) * bx + (y - A[1]) * by + (z - A[2]) * bz) / (bx * bx + by * by + bz * bz), 0, 1); return Math.hypot(x - A[0] - bx * h, y - A[1] - by * h, z - A[2] - bz * h) - r - (s - r) * h; };
const souder = (a, b, k) => { const h = max(k - abs(a - b), 0) / k; return min(a, b) - h * h * k * .25; };
const creuser = (a, b, k) => -souder(-a, b, k);

const QUEUE = [[.44, .13, -.12], [.6, .09, .06], [.55, .07, .27], [.38, .062, .38], [.2, .066, .4]];
function corps(x, y, z) {
  let d = souder(boule(x, y, z, .2, .26, -.03, .34, .27, .27), boule(x, y, z, -.12, .2, .03, .22, .2, .2), .16);
  d = souder(d, boule(x, y, z, .29, .19, .13, .2, .19, .155), .035);                                   // cuisse
  d = souder(d, brin(x, y, z, [.2, .07, .2], [.0, .066, .285], .072, .07), .03);                         // patte arrière
  d = souder(d, brin(x, y, z, [-.1, .09, .12], [-.145, .073, .385], .082, .078), .03);                  // pattes de devant
  d = souder(d, brin(x, y, z, [-.33, .09, .1], [-.335, .073, .37], .082, .078), .03);
  let q = 9; for (let i = 0; i < 4; i++) q = min(q, brin(x, y, z, QUEUE[i], QUEUE[i + 1], .066 - i * .003, .063 - i * .003)); d = souder(d, q, .028);
  return max(d, -y);
}
function tete(x, y, z) {
  const a = abs(x);
  let d = souder(boule(x, y, z, 0, 0, 0, .275, .222, .215), boule(a, y, z, .115, -.065, .05, .165, .135, .16), .09);
  const o = brin(a, y, z * 1.25, [.165, .12, -.01], [.21, .278, -.005], .1, .034); d = souder(d, o, .06);
  d = creuser(d, boule(a, y, z, .186, .2, .085, .042, .08, .062), .03);
  return souder(d, boule(a, y, z, .036, -.068, .192, .05, .038, .042), .025);
}

// Peau d'un volume : un sommet par case traversée, posé sur la surface, normale lue dans la distance.
function mouler(f, A, B, pas, teinte) {
  const n = [0, 1, 2].map(i => Math.ceil((B[i] - A[i]) / pas) + 1), [nx, ny, nz] = n, nxy = nx * ny, D = new Float32Array(nxy * nz), C = new Int32Array(nxy * nz).fill(-1), P = [], N = [], K = [], I = [], c = new T.Color(), e = .004;
  const L = 4, loin = pas * L * 1.9;                                                               // par paquets : loin de la peau, une seule mesure suffit
  for (let k = 0; k < nz; k += L) for (let j = 0; j < ny; j += L) for (let l = 0; l < nx; l += L) { const m = f(A[0] + (l + 1.5) * pas, A[1] + (j + 1.5) * pas, A[2] + (k + 1.5) * pas), vide = abs(m) > loin; for (let kk = k; kk < min(nz, k + L); kk++) for (let jj = j; jj < min(ny, j + L); jj++) for (let ll = l; ll < min(nx, l + L); ll++) D[ll + nx * jj + nxy * kk] = vide ? m : f(A[0] + ll * pas, A[1] + jj * pas, A[2] + kk * pas); }
  const grad = (x, y, z, g) => { g[0] = f(x + e, y, z) - f(x - e, y, z); g[1] = f(x, y + e, z) - f(x, y - e, z); g[2] = f(x, y, z + e) - f(x, y, z - e); const l = Math.hypot(g[0], g[1], g[2]) || 1; g[3] = l / 2 / e; g[0] /= l; g[1] /= l; g[2] /= l; }, g = [0, 0, 0, 0];
  for (let k = 0; k < nz - 1; k++) for (let j = 0; j < ny - 1; j++) for (let l = 0; l < nx - 1; l++) {
    const i = l + nx * j + nxy * k; let sx = 0, sy = 0, sz = 0, m = 0;
    for (let u = 0; u < 8; u++) for (let ax = 0; ax < 3; ax++) { if (u >> ax & 1) continue; const v = u | 1 << ax, a = D[i + (u & 1) + nx * (u >> 1 & 1) + nxy * (u >> 2)], b = D[i + (v & 1) + nx * (v >> 1 & 1) + nxy * (v >> 2)]; if (a < 0 === b < 0) continue; const t = a / (a - b); sx += (u & 1) + (ax === 0 ? t : 0); sy += (u >> 1 & 1) + (ax === 1 ? t : 0); sz += (u >> 2) + (ax === 2 ? t : 0); m++; }
    if (!m) continue; let x = A[0] + (l + sx / m) * pas, y = A[1] + (j + sy / m) * pas, z = A[2] + (k + sz / m) * pas;
    { grad(x, y, z, g); const h = borne(f(x, y, z) / max(g[3], .4), -pas * .5, pas * .5); x -= g[0] * h; y -= g[1] * h; z -= g[2] * h; }
    grad(x, y, z, g); C[i] = P.length / 3; P.push(x, y, z); N.push(g[0], g[1], g[2]); teinte(c, x, y, z); K.push(c.r, c.g, c.b);
  }
  const pasDe = [1, nx, nxy];
  for (let k = 1; k < nz - 1; k++) for (let j = 1; j < ny - 1; j++) for (let l = 1; l < nx - 1; l++) { const i = l + nx * j + nxy * k; for (let ax = 0; ax < 3; ax++) { const a = D[i], b = D[i + pasDe[ax]]; if (a < 0 === b < 0) continue; const u = pasDe[(ax + 1) % 3], v = pasDe[(ax + 2) % 3], q = [C[i], C[i - u], C[i - u - v], C[i - v]]; if (a < 0) I.push(q[0], q[1], q[2], q[0], q[2], q[3]); else I.push(q[0], q[2], q[1], q[0], q[3], q[2]); } }
  const G = new T.BufferGeometry(); G.setAttribute('position', new T.Float32BufferAttribute(P, 3)); G.setAttribute('normal', new T.Float32BufferAttribute(N, 3)); G.setAttribute('color', new T.Float32BufferAttribute(K, 3)); G.setIndex(I); return G;
}
// Une forme de plus dans la même peau : les sommets se déplacent selon `f`.
function plier(G, ...fs) { const p = G.attributes.position; G.morphTargetsRelative = true; G.morphAttributes.position = fs.map(f => { const d = new Float32Array(p.count * 3), v = [0, 0, 0]; for (let i = 0; i < p.count; i++) { f(p.getX(i), p.getY(i), p.getZ(i), v); d.set(v, i * 3); } return new T.Float32BufferAttribute(d, 3); }); return G; }
const teint = (g, c) => { g.deleteAttribute('uv'); const k = new T.Color(c), a = new Float32Array(g.attributes.position.count * 3); for (let i = 0; i < a.length; i += 3) { a[i] = k.r; a[i + 1] = k.g; a[i + 2] = k.b; } g.setAttribute('color', new T.BufferAttribute(a, 3)); return g; };
const pose = (g, x, y, z) => g.translate(x, y, z);

export function creerChaton(ctx) {
  const g = new T.Group(), boite = new T.Group(), cou = new T.Group(); g.add(boite); g.name = 'chaton';
  g.position.set(2.53, -1.8, 1.4); g.rotation.y = -.12; g.scale.setScalar(.82); ctx.scene.add(g);
  const poil = pate('#ffffff', { vertexColors: true, roughness: .66, sheen: .5, sheenColor: new T.Color('#ffb46a') });
  const gc = plier(mouler(corps, [-.46, -.03, -.36], [.72, .58, .52], .0175, (c, x, y, z) => {
    c.copy(ROUX).lerp(CLAIR, .55 * doux(.3, .06, y)); const r = doux(.62, .9, sin(x * 21 + .9 * sin(z * 6))) * doux(.3, .42, y) * doux(-.05, .1, x); c.lerp(RAYE, r * .55);
    const bout = Math.hypot(x - .2, y - .066, z - .4); c.lerp(VENTRE, .85 * doux(.13, .09, bout));
  }), (x, y, z, v) => { const w = z > .3 && x > .13 ? doux(.42, .18, x) * doux(.3, .35, z) : 0; v[0] = -.02 * w; v[1] = .1 * w; v[2] = .02 * w; });
  const oreille = s => (x, y, z, v) => { const w = x * s > .06 ? doux(.13, .27, y) : 0; v[0] = s * .075 * w; v[1] = -.045 * w; v[2] = -.05 * w; };
  const gt = plier(mouler(tete, [-.34, -.28, -.27], [.34, .36, .3], .0135, (c, x, y, z) => {
    const a = abs(x); c.copy(ROUX).lerp(CLAIR, .5 * doux(.06, -.16, y)); c.lerp(OREILLE, .85 * doux(1.35, .8, sqrt(((a - .186) / .04) ** 2 + ((y - .2) / .072) ** 2)) * doux(.0, .03, z));
    c.lerp(VENTRE, .9 * doux(1.3, .85, sqrt((a / .085) ** 2 + ((y + .075) / .052) ** 2)) * doux(.12, .18, z));
    const r = max(exp(-((x / .013) ** 2)), exp(-(((a - .05) / .012) ** 2)) * doux(.2, .15, y)) * doux(.1, .135, y) * doux(.0, .06, z); c.lerp(RAYE, .6 * r);
  }), oreille(-1), oreille(1));
  const mc = mets(gc, poil), mt = mets(gt, poil); boite.add(mc, cou); cou.add(mt); cou.position.set(-.235, .325, .19);
  const devant = (x, y, d = 0) => { let z = .4; for (let i = 0; i < 40; i++) { const q = tete(x, y, z); if (q < 5e-4) break; z -= q * .8; } return [x, y, z + d]; };
  // museau, moustaches et paupières : une seule pièce
  const fil = (pts, r) => boudin(pts, t => r * (.55 + .55 * sin(Math.PI * t)), { n: 22, m: 9, dehors: () => Z }), Z = new T.Vector3(0, 0, 1), arc = (f, r) => { const p = []; for (let i = 0; i <= 8; i++) p.push(devant(...f(i / 4 - 1))); return fil(p, r); };
  const traits = [teint(pose(galet(.026, .019, .018, 2, 18), ...devant(0, -.043, .004)), '#7a2b2a')];
  for (const s of [-1, 1]) { traits.push(teint(arc(t => [s * (.026 + .026 * t), -.083 - .016 * (1 - t * t), .003], .0085), BRUN)); for (const [y, h] of [[-.05, .018], [-.083, -.012]]) { const a = devant(s * .13, y, -.005); traits.push(teint(fil([a, [s * .24, y + h * .4 + .006, a[2] + .035], [s * .36, y + h, a[2] + .01]], .0052), '#ffe9cf')); } }
  const visage = mets(mergeGeometries(traits), pate('#ffffff', { vertexColors: true, roughness: .4, clearcoat: .4, grain: .2 }), false); cou.add(visage);
  const mb = pate(BRUN, { roughness: .4, clearcoat: .4, grain: .2 }), mo = new T.MeshPhysicalMaterial({ vertexColors: true, roughness: .12, clearcoat: 1 }), yeux = [-1, 1].map(s => {
    const clos = mets(arc(t => [s * .112 + t * .043, .022 - .02 * (1 - t * t), .003], .0125), mb, false), p = devant(s * .112, .02, -.004);
    const o = mets(mergeGeometries([teint(galet(.031, .037, .02, 2, 24), '#1d0f10'), teint(pose(galet(.0095, .0105, .006, 2, 12), -.01, .014, .017), '#fff6ea'), teint(pose(galet(.005, .005, .004, 2, 10), .011, -.012, .017), '#fff6ea')]), mo, false); o.position.set(...p); o.rotation.y = s * .3; o.visible = false; cou.add(clos, o); return { clos, o, v: 0, but: 0 };
  });

  // --- ce qu'il fait : il dort, l'oreille bouge, un œil suit la bulle qui passe
  const S = new T.Vector3(), B = new T.Vector3(); let ecrase = 0, elan = 0, ronron = 0, coup = 0, oreilleG = 0, oreilleD = 0, prochain = 2.5, cote = 1, veille = 0, dernier = 0, tourY = 0, tourX = 0, butY = 0, butX = 0, quiet = 0, queue = 0;
  const chaton = {
    g,
    // la bulle la plus proche, donnée chaque image par l'ambiance
    regarder(x, y, z) { cou.getWorldPosition(S); const dx = x - S.x, dy = y - S.y; if (dx * dx + dy * dy > .95 || quiet > 0) return false; if (veille <= 0) { prochain = 0; } veille = .7; butY = borne(dx * .55, -.4, .4); butX = borne(-dy * .4, -.3, .1); return true; },
    toucher(rayon) {
      const r = rayon.ray ?? rayon; g.updateWorldMatrix(true, true); const a = r.distanceSqToPoint(cou.getWorldPosition(S)), b = r.distanceSqToPoint(B.set(.2, .24, 0).applyMatrix4(boite.matrixWorld));
      if (a > .075 && b > .085) return false; ronron = 2.6; coup = 0; elan -= 1.5; veille = 0; prochain = .15; ctx.son?.jouer?.('ronron', { x: .7, force: .6 }); return true;
    },
    temps(t, dt) {
      dt = min(dt, .05); veille -= dt; quiet -= dt; ronron -= dt;
      if (ronron > 0) { coup -= dt; if (coup <= 0) { coup = .46; elan -= .5 * min(1, ronron); } if (ronron < dt * 1.5) quiet = 1.2; }
      for (let i = 0; i < 2; i++) { const h = dt / 2; elan += (-190 * ecrase - 8 * elan) * h; ecrase += elan * h; } ecrase = borne(ecrase, -.16, .16);
      const souffle = .014 * sin(t * 1.7), fremit = ronron > 0 ? .003 * sin(t * 88) * min(1, ronron) : 0, y = 1 + ecrase + souffle * .6 + fremit; boite.scale.set(1 - ecrase * .45, y, 1 - ecrase * .45 + souffle);
      prochain -= dt; if (prochain <= 0) { dernier = t; cote = Math.random() < .5 ? -1 : 1; prochain = 2.6 + Math.random() * 4.5; }
      const a = t - dernier, frappe = a < .55 ? max(0, sin(a * 23)) * (1 - a / .55) : 0, k = min(1, dt * 26), bas = ronron > 0 ? .55 : 0; oreilleG += (max(bas, cote < 0 ? frappe : 0) - oreilleG) * k; oreilleD += (max(bas, cote > 0 ? frappe : 0) - oreilleD) * k;
      mt.morphTargetInfluences[0] = oreilleG; mt.morphTargetInfluences[1] = oreilleD;
      queue += ((ronron > 0 ? .5 + .5 * sin(t * 5) : .16 + .16 * sin(t * .8)) - queue) * min(1, dt * 6); mc.morphTargetInfluences[0] = queue;
      const eveil = veille > 0; if (!eveil) { butY = ronron > 0 ? .1 * sin(t * 4.2) : 0; butX = 0; } const l = min(1, dt * 3.5); tourY += (butY - tourY) * l; tourX += (butX - tourX) * l;
      cou.rotation.set(.1 + tourX + souffle * 1.2, .12 + tourY, .1 - (eveil ? .05 : 0) + (ronron > 0 ? .06 * sin(t * 4.2) : 0)); cou.position.y = .325 + ecrase * .12 + (eveil ? .012 : 0);
      for (let i = 0; i < 2; i++) { const o = yeux[i]; o.but = eveil && i === 1 ? 1 : 0; o.v += (o.but - o.v) * min(1, dt * (o.but ? 7 : 11)); o.o.visible = o.v > .16; o.clos.visible = !o.o.visible; o.o.scale.y = o.v; }
    },
  };
  return chaton;
}
