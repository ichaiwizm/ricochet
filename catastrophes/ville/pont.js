/* Le pont à haubans de la rade : tablier bleu et blanc en tronçons, deux pylônes fins à deux jambes, fils tendus.
   construire({ z, demi }, contexte) → { objet (fils et rives), plans: [{ plan, p, cap }], avancer(dt,t), suivre(immeuble), lisserFils(oui), remettre(), vider() }
   `plans[0].plan` se pose comme tout immeuble. Donner ensuite l'immeuble à `suivre` : chaque fil va alors de son mât à son
   tronçon, là où ils sont vraiment, et fouette puis pend quand son lien lâche.
   Un hauban est un lien du Plan : { …, genre: 'languette', hauban: true, haut, bas }. Il tire le long du fil et ne soude rien.
   L'immeuble répond à pose(idPiece, sortie) → { p, q } ou null, et à tient(indiceLien) → booléen. */
import * as THREE from 'three';
import { COULEURS as C, hasard } from '../socle/commun.js';
import { matiere, tranche } from '../style/matiere.js';

const T = 6, MAT = 24, HAUT = 31, PIED = -2.8, DEMI = 90, N = 8;   // tronçon, abscisse des mâts, sommet, fond de l'eau, demi-longueur, haubans par nappe
const COUDE = 20, ECART = 5.4, R2 = Math.SQRT1_2;
const haut = x => 8.6 + 1.9 * (1 - (x / DEMI) ** 2), pente = x => -3.8 * x / (DEMI * DEMI), jambe = y => 0.55 + (ECART - 0.55) * (COUDE - y) / (COUDE - PIED);
const tourneX = a => [Math.sin(a / 2), 0, 0, Math.cos(a / 2)], tourneZ = a => [0, 0, Math.sin(a / 2), Math.cos(a / 2)];
const fois = ([a, b, c, d], [x, y, z, w]) => [d * x + a * w + b * z - c * y, d * y - a * z + b * w + c * x, d * z + a * y - b * x + c * w, d * w - a * x - b * y - c * z];
const rect = (l, h, x = 0, y = 0) => [[x - l / 2, y - h / 2], [x + l / 2, y - h / 2], [x + l / 2, y + h / 2], [x - l / 2, y + h / 2]];

export function plan() {
  const pieces = [], liens = [], ancres = [], ajoute = (id, forme, taille, p, couleur, mat = 'carton', q, plus) => { pieces.push({ id, forme, taille, p, couleur, matiere: mat, ...(q && { q }), ...plus }); return id; };
  const lie = (a, b, p, force, genre = 'colle', plus) => liens.push({ a, b, p, force, genre, ...plus });
  /* Le tablier : un caisson bleu, une feuille blanche qui déborde, la chaussée collée dessus. */
  const n = Math.round(2 * DEMI / T);
  for (let i = 0; i < n; i++) {
    const x = -DEMI + (i + 0.5) * T, y = haut(x), q = tourneZ(Math.atan(pente(x)));
    ajoute(`c${i}`, 'boite', [T - 0.03, 0.8, 3.5], [x, y - 0.55, 0], C.bleu, 'carton', q, { porteur: true });
    ajoute(`d${i}`, 'plaque', [T - 0.02, 4.5, 0.26], [x, y, 0], C.blanc, 'ondule', fois(q, [-R2, 0, 0, R2]),
      { decor: [{ contour: rect(T - 0.02, 3.3), couleur: C.bitume, face: 1 }, { contour: rect(2.6, 0.16), couleur: C.jaune, face: 1 }] });
    lie(`c${i}`, `d${i}`, [x - 1.8, y - 0.14, 0], 5000); lie(`c${i}`, `d${i}`, [x + 1.8, y - 0.14, 0], 5000);
    if (i) { const X = x - T / 2, Y = haut(X); lie(`c${i - 1}`, `c${i}`, [X, Y - 0.55, 0], 22000, 'languette'); lie(`d${i - 1}`, `d${i}`, [X, Y, 0], 4000, 'pli'); }
  }
  const sous = x => Math.min(n - 1, Math.max(0, Math.floor((x + DEMI) / T)));
  /* Les pylônes : deux jambes effilées qui se rejoignent, puis un seul mât. De la ville, une fine colonne. */
  for (const s of [-1, 1]) {
    const k = s < 0 ? 'o' : 'e', X = s * MAT, a = Math.atan((ECART - 0.55) / (COUDE - PIED)), large = y => 2.1 - 1.15 * (y - PIED) / (HAUT - PIED);
    const trapeze = (y0, y1) => { const h = y1 - y0, b = large(y0) / 2, t = large(y1) / 2; return [[-b, -h / 2], [b, -h / 2], [t, h / 2], [-t, h / 2]]; };
    ajoute(`socle-${k}`, 'boite', [4.4, 2.5, 13.4], [X, PIED + 1.25, 0], C.bleu, 'carton', undefined, { porteur: true }); ancres.push(`socle-${k}`);
    const y0 = PIED + 2.5, Y = [y0, 7.6, 13.8, COUDE];
    for (const c of [-1, 1]) {
      for (let j = 0; j < 3; j++) {
        const ym = (Y[j] + Y[j + 1]) / 2, l = (Y[j + 1] - Y[j]) / Math.cos(a), t = trapeze(Y[j], Y[j + 1]).map(([x, y]) => [x, y / Math.cos(a)]);
        ajoute(`j${k}${c}${j}`, 'plaque', [large(Y[j]), l, 0.85], [X, ym, c * jambe(ym)], C.blanc, 'carton', tourneX(-c * a), { contour: t, porteur: true });
        if (j) lie(`j${k}${c}${j - 1}`, `j${k}${c}${j}`, [X, Y[j], c * jambe(Y[j])], 30000);
      }
      lie(`socle-${k}`, `j${k}${c}0`, [X, y0, c * jambe(y0)], 45000);
    }
    const yt = haut(X) - 1.55; // l'entretoise qui porte le tablier
    ajoute(`e${k}`, 'boite', [1.5, 1.15, 2 * jambe(yt) - 0.7], [X, yt, 0], C.bleu, 'carton', undefined, { porteur: true });
    for (const c of [-1, 1]) lie(`e${k}`, `j${k}${c}1`, [X, yt, c * (jambe(yt) - 0.4)], 30000);
    const i = sous(X - 0.1); lie(`e${k}`, `c${i}`, [X - 0.3, yt + 0.6, 0], 26000); lie(`e${k}`, `c${i + 1}`, [X + 0.3, yt + 0.6, 0], 26000);
    for (const [j, y1, y2] of [[0, COUDE, 25.5], [1, 25.5, HAUT]]) ajoute(`m${k}${j}`, 'plaque', [large(y1), y2 - y1, j ? 1.35 : 1.85], [X, (y1 + y2) / 2, 0], C.blanc, 'carton', undefined, { contour: trapeze(y1, y2), porteur: true });
    ajoute(`t${k}`, 'boite', [1.5, 0.3, 1.9], [X, HAUT + 0.15, 0], C.bleu, 'ondule');
    for (const c of [-1, 1]) lie(`j${k}${c}2`, `m${k}0`, [X, COUDE, c * 0.5], 24000);
    lie(`m${k}0`, `m${k}1`, [X, 25.5, 0], 26000); lie(`m${k}1`, `t${k}`, [X, HAUT, 0], 1500);
    /* Les haubans, en éventail serré : deux nappes de chaque côté du mât. */
    for (const cote of [-1, 1]) for (let h = 0; h < N; h++) for (const c of [-1, 1]) {
      const bx = X + cote * (4.4 + h * 2.7), hy = 21.6 + h * 1.12, i = sous(bx), mat = hy < 25.5 ? `m${k}0` : `m${k}1`, bas = [bx, haut(bx) + 0.1, c * 2.1], au = [X + cote * large(hy) * 0.4, hy, c * 0.5];
      lie(mat, `d${i}`, bas, 2600 + 260 * h, 'languette', { hauban: true, haut: au, bas });
    }
  }
  /* Les piles des rampes et les culées. */
  for (const s of [-1, 1]) {
    for (const [j, x] of [54, 66, 78].entries()) {
      const X = s * x, h = haut(X) - 0.95 - PIED, id = `p${s < 0 ? 'o' : 'e'}${j}`, i = sous(X - 0.1);
      ajoute(id, 'plaque', [1.3, h, 2.4], [X, PIED + h / 2, 0], C.blanc, 'carton', undefined, { contour: [[-0.65, -h / 2], [0.65, -h / 2], [0.42, h / 2], [-0.42, h / 2]], porteur: true }); ancres.push(id);
      lie(id, `c${i}`, [X - 0.2, PIED + h, 0], 15000); lie(id, `c${i + 1}`, [X + 0.2, PIED + h, 0], 15000);
    }
    const X = s * (DEMI - 1.2), h = haut(X) - 0.97 - PIED, id = `culee-${s < 0 ? 'o' : 'e'}`;
    ajoute(id, 'boite', [2.4, h, 5.4], [X, PIED + h / 2, 0], C.kraft, 'ondule', undefined, { porteur: true }); ancres.push(id); lie(id, `c${s < 0 ? 0 : n - 1}`, [X, PIED + h, 0], 30000);
  }
  return { id: 'pont', pieces, liens, ancres };
}

/* ---------- Les rives : deux caps en feuilles empilées, comme des courbes de niveau ---------- */
function cap(r, teintes) {
  const g = new THREE.Group(), a = Array.from({ length: 4 }, () => r() * 6.28);
  teintes.forEach((c, k) => {
    const s = new THREE.Shape(), q = 1 - k / (teintes.length + 0.6), n = 46; for (let i = 0; i <= n; i++) { const t = i / n * 2 * Math.PI, d = 1 + 0.12 * Math.sin(2 * t + a[0]) + 0.08 * Math.sin(3 * t + a[1] + k * 0.3) + 0.03 * Math.sin(7 * t + a[2] + k), x = Math.cos(t) * 24 * q * d + 5 * k, y = Math.sin(t) * 17 * q * d + 1.1 * k; i ? s.lineTo(x, y) : s.moveTo(x, y); }
    const m = new THREE.Mesh(new THREE.ExtrudeGeometry(s, { depth: 2.05, bevelEnabled: false }).rotateX(-Math.PI / 2), [matiere('papier', c), tranche('ondule')]);
    const uv = m.geometry.attributes.uv, p = m.geometry.attributes.position, no = m.geometry.attributes.normal; for (let i = 0; i < uv.count; i++) if (Math.abs(no.getY(i)) < 0.5) uv.setXY(i, Math.hypot(p.getX(i), p.getZ(i)) + Math.atan2(p.getZ(i), p.getX(i)) * 8, (p.getY(i) % 0.41) / 0.41);
    m.position.y = -3.3 + 2.05 * k; m.castShadow = m.receiveShadow = true; g.add(m);
  });
  return g;
}

/* ---------- Les fils ---------- */
const SEG = 7, COTES = 3, RAYON = 0.055, INCLINAISON = 1.2;

/** Le volume garde sa taille pour la physique et les ombres. Sur une toile
 * sans anticrénelage matériel, élargir son empreinte et pondérer chaque
 * pixel selon la largeur réellement couverte par le fil. */
function lisserTraces(mesh) {
  const origine = mesh.material, avant = mesh.onBeforeRender, taille = new THREE.Vector2();
  const papier = origine.clone(), preparer = papier.onBeforeCompile;
  const mesurer = rendu => rendu.getDrawingBufferSize(taille);
  papier.transparent = true; papier.depthWrite = false;
  papier.customProgramCacheKey = () => origine.customProgramCacheKey() + '-fil';
  papier.onBeforeCompile = s => {
    preparer(s);
    s.uniforms.uToile = { value: taille };
    const commun = `#include <common>
uniform vec2 uToile;
varying vec3 vCentreFil;
varying vec2 vFil;`;
    s.vertexShader = s.vertexShader.replace('#include <common>', commun).replace('#include <project_vertex>', `#include <project_vertex>
      // Les trois arêtes du fil ont des normales inclinées vers le ciel.
      vec3 radial = normal - vec3(0., ${INCLINAISON}, 0.);
      vec4 centre = projectionMatrix * modelViewMatrix * vec4(position - ${RAYON} * radial, 1.);
      float echelle = .5 * uToile.y * projectionMatrix[1][1] / max(centre.w, .001);
      // Largeur moyenne de la section triangulaire projetée, périmètre sur pi.
      float largeur = 1.65 * ${RAYON} * echelle;
      float dose = 1. - smoothstep(1.2, 2.4, largeur);
      vFil = vec2(largeur, dose);
      vCentreFil = centre.xyw;
      gl_Position += projectionMatrix * modelViewMatrix * vec4(radial * (1.2 * dose / max(echelle, .001)), 0.);`);
    s.fragmentShader = s.fragmentShader.replace('#include <common>', commun).replace('#include <opaque_fragment>', `
      vec2 axe = (vCentreFil.xy / max(vCentreFil.z, .001) + 1.) * (.5 * uToile);
      vec2 x = dFdx(axe), y = dFdy(axe);
      vec2 t = dot(x,x) > dot(y,y) ? x : y;
      float ecart = abs(dot(gl_FragCoord.xy - axe, vec2(t.y, -t.x))) * inversesqrt(max(dot(t,t), 1e-8));
      float part = clamp(.5 * (vFil.x + 1.) - ecart, 0., min(vFil.x, 1.));
      diffuseColor.a *= mix(1., part, vFil.y);
      #include <opaque_fragment>`);
  };
  return {
    choisir(oui) {
      mesh.material = oui ? papier : origine;
      mesh.onBeforeRender = oui ? mesurer : avant;
    },
    vider() { papier.dispose(); }
  };
}

function fils(haubans) {
  const nb = haubans.length, P = new Float32Array(nb * (SEG + 1) * COTES * 3), No = new Float32Array(P.length), I = [];
  for (let f = 0; f < nb; f++) for (let s = 0; s < SEG; s++) for (let c = 0; c < COTES; c++) { const o = f * (SEG + 1) * COTES, a = o + s * COTES + c, b = o + s * COTES + (c + 1) % COTES; I.push(a, a + COTES, b, b, a + COTES, b + COTES); }
  const g = new THREE.BufferGeometry(); g.setIndex(I); g.setAttribute('position', new THREE.BufferAttribute(P, 3).setUsage(THREE.DynamicDrawUsage)); g.setAttribute('normal', new THREE.BufferAttribute(No, 3).setUsage(THREE.DynamicDrawUsage)); g.setAttribute('uv', new THREE.BufferAttribute(new Float32Array(P.length / 3 * 2), 2));
  const m = new THREE.Mesh(g, matiere('papier', C.blanc)); m.frustumCulled = false; m.castShadow = true;
  /** Écrit le fil f d'après ses SEG + 1 points, tous dans le repère de l'objet. Ses normales penchent vers le ciel : un fil si fin doit rester clair. */
  function ecrire(f, X) {
    let o = f * (SEG + 1) * COTES * 3;
    for (let s = 0; s <= SEG; s++) {
      const a = Math.max(0, s - 1) * 3, b = Math.min(SEG, s + 1) * 3; let dx = X[b] - X[a], dy = X[b + 1] - X[a + 1], dz = X[b + 2] - X[a + 2]; const l = Math.hypot(dx, dy, dz) || 1; dx /= l; dy /= l; dz /= l;
      let ux = -dy, uy = dx, uz = 0; if (Math.abs(dz) > 0.9) { ux = 0; uy = -dz; uz = dy; } const m = Math.hypot(ux, uy, uz) || 1; ux /= m; uy /= m; uz /= m; const vx = dy * uz - dz * uy, vy = dz * ux - dx * uz, vz = dx * uy - dy * ux;
      for (let c = 0; c < COTES; c++, o += 3) { const t = c / COTES * 6.2832, k = Math.cos(t), n = Math.sin(t); for (const [i, u, v] of [[0, ux, vx], [1, uy, vy], [2, uz, vz]]) { const w = u * k + v * n; No[o + i] = i === 1 ? w + INCLINAISON : w; P[o + i] = X[s * 3 + i] + w * RAYON; } }
    }
  }
  return { m, ecrire, maj() { g.attributes.position.needsUpdate = g.attributes.normal.needsUpdate = true; } };
}

export function construire({ z = -66, graine = 7 } = {}, contexte = {}) {
  const dessin = plan(), objet = new THREE.Group(); objet.name = 'pont'; objet.position.set(0, 0, z);
  const par = new Map(dessin.pieces.map(q => [q.id, q])), conj = new THREE.Quaternion(), v = new THREE.Vector3(), q4 = new THREE.Quaternion();
  const local = (id, x) => { const q = par.get(id); return v.fromArray(x).sub(new THREE.Vector3(...q.p)).applyQuaternion(conj.fromArray(q.q ?? [0, 0, 0, 1]).conjugate()).toArray(); };
  const haubans = dessin.liens.flatMap((l, lien) => l.hauban ? [{ lien, a: l.a, b: l.b, A: local(l.a, l.haut), B: local(l.b, l.bas), L: Math.hypot(...l.haut.map((x, i) => x - l.bas[i])), haut: l.haut, bas: l.bas, X: new Float32Array((SEG + 1) * 3), V: new Float32Array((SEG + 1) * 3), etat: 0, calme: 0 }] : []);
  const dessinFils = fils(haubans), pose = { p: [0, 0, 0], q: [0, 0, 0, 1] }, bout = new Float32Array(6); objet.add(dessinFils.m);
  const r = hasard(graine), O = cap(r, [C.kraftClair, C.vert, C.vertFonce, C.vert, C.vertFonce, C.vert, C.vertFonce]), E = cap(r, [C.kraftClair, C.vertFonce, C.vert, C.vertFonce, C.vert, C.vertFonce]); O.position.set(-(DEMI + 20), 0, -3); E.position.set(DEMI + 20, 0, -3); O.traverse(m => m.isMesh && retourner(m.geometry.scale(-1, 1, 1))); objet.add(O, E);
  let immeuble = null, traces = null;
  function lisserFils(oui) {
    if (oui) traces ??= lisserTraces(dessinFils.m);
    traces?.choisir(oui);
  }

  /* etat : 0 tendu, 1 lâché au tablier (pend du mât), 2 lâché au mât (traîne sur le tablier), 3 les deux bouts libres */
  function droit(h) { for (let s = 0; s <= SEG; s++) for (let i = 0; i < 3; i++) h.X[s * 3 + i] = h.haut[i] + (h.bas[i] - h.haut[i]) * s / SEG; }
  function ou(id, x, o) { const t = immeuble.pose(id, pose); if (!t) return false; v.fromArray(x).applyQuaternion(q4.fromArray(t.q)); bout[o] = v.x + t.p[0]; bout[o + 1] = v.y + t.p[1]; bout[o + 2] = v.z + t.p[2] - z; return true; }
  function pendre(h, dt, tientA, tientB) { // fil souple : chute, puis longueur de chaque brin remise en place
    const { X, V } = h, l = h.L / SEG, f = Math.exp(-1.1 * dt); let vite = 0;
    for (let s = 0; s <= SEG; s++) { const k = s * 3; V[k + 1] -= 9.81 * dt; for (let i = 0; i < 3; i++) { V[k + i] *= f; const d = V[k + i] * dt; X[k + i] += d; } }
    const fixe = s => (s === 0 && tientA) || (s === SEG && tientB); if (tientA) X.set(bout.subarray(0, 3), 0); if (tientB) X.set(bout.subarray(3, 6), SEG * 3);
    const mer = -1.5; for (let t = 0; t < 6; t++) for (let s = 0; s < SEG; s++) { const a = s * 3, b = a + 3, dx = X[b] - X[a], dy = X[b + 1] - X[a + 1], dz = X[b + 2] - X[a + 2], d = Math.hypot(dx, dy, dz) || 1, wa = fixe(s) ? 0 : 1, wb = fixe(s + 1) ? 0 : 1, e = (d - l) / d / (wa + wb || 1); X[a] += dx * e * wa; X[a + 1] += dy * e * wa; X[a + 2] += dz * e * wa; X[b] -= dx * e * wb; X[b + 1] -= dy * e * wb; X[b + 2] -= dz * e * wb; }
    for (let s = 0; s <= SEG; s++) { const k = s * 3; if (!fixe(s) && X[k + 1] < mer) { X[k + 1] = mer; V[k] *= 0.8; V[k + 2] *= 0.8; } }
    for (let k = 0; k < X.length; k++) { const d = (X[k] - h.avant[k]) / dt; V[k] = d * 0.995; vite = Math.max(vite, Math.abs(d)); h.avant[k] = X[k]; }
    return vite;
  }
  function avancer(dt) {
    if (!immeuble || !dt) return; let change = false;
    for (let f = 0; f < haubans.length; f++) {
      const h = haubans[f], tientA = h.etat < 2 && ou(h.a, h.A, 0), tientB = (h.etat === 0 || h.etat === 2) && ou(h.b, h.B, 3);
      if (h.etat === 0 && (!tientA || !tientB || !immeuble.tient(h.lien))) { // il lâche : du côté qui a disparu, sinon le plus souvent au tablier
        h.etat = !tientA && !tientB ? 3 : !tientA ? 2 : !tientB ? 1 : f % 5 ? 1 : 2; h.avant ??= new Float32Array(h.X.length); h.avant.set(h.X); h.calme = 0;
        const s = h.etat === 1 ? -1 : 1; for (let k = 0; k <= SEG; k++) { const w = (s < 0 ? k : SEG - k) / SEG * 7; for (let i = 0; i < 3; i++) h.V[k * 3 + i] = s * (h.bas[i] - h.haut[i]) / h.L * w; h.V[k * 3 + 2] += Math.sin(k * 2 + f) * w * 0.5; } // le coup de fouet
      }
      if (h.etat === 0) {
        let d = 0; for (let i = 0; i < 3; i++) d += Math.abs(bout[i] - h.X[i]) + Math.abs(bout[i + 3] - h.X[SEG * 3 + i]); if (d < 0.004) continue;
        const mou = Math.max(0, h.L - Math.hypot(bout[3] - bout[0], bout[4] - bout[1], bout[5] - bout[2])), fleche = Math.min(4, Math.sqrt(mou * h.L * 0.375)); // un fil trop long fait le ventre
        for (let s = 0; s <= SEG; s++) { const u = s / SEG; for (let i = 0; i < 3; i++) h.X[s * 3 + i] = bout[i] + (bout[i + 3] - bout[i]) * u; h.X[s * 3 + 1] -= 4 * u * (1 - u) * fleche; }
      } else {
        if (h.etat === 1 && !tientA || h.etat === 2 && !tientB) h.etat = 3;
        if (h.calme > 2) { const k = h.etat === 1 ? 0 : SEG * 3, o = h.etat === 1 ? 0 : 3; if (h.etat === 3 || Math.hypot(bout[o] - h.X[k], bout[o + 1] - h.X[k + 1], bout[o + 2] - h.X[k + 2]) < 0.01) continue; h.calme = 0; }
        h.calme = pendre(h, Math.min(dt, 1 / 30), h.etat === 1, h.etat === 2) < 0.15 ? h.calme + dt : 0;
      }
      dessinFils.ecrire(f, h.X); change = true;
    }
    if (change) dessinFils.maj();
  }
  function remettre() { haubans.forEach((h, f) => { h.etat = h.calme = 0; h.V.fill(0); droit(h); dessinFils.ecrire(f, h.X); }); dessinFils.maj(); }
  remettre(); const coupe = contexte.bus?.sur('remise', remettre);
  return { objet, plans: [{ plan: dessin, p: [0, 0, z], cap: 0 }], avancer, lisserFils, suivre(i) { immeuble = i; remettre(); }, remettre, vider() { coupe?.(); traces?.vider(); dessinFils.m.geometry.dispose(); objet.removeFromParent(); } };
}
/** Après un miroir, remettre les faces à l'endroit. */
function retourner(g) { for (const a of Object.values(g.attributes)) { const n = a.itemSize, t = a.array; for (let i = 0; i < a.count; i += 3) for (let k = 0; k < n; k++) { const x = t[(i + 1) * n + k]; t[(i + 1) * n + k] = t[(i + 2) * n + k]; t[(i + 2) * n + k] = x; } } }
