// Les formes du soin, modelées par calcul. Une unité vaut une demi-largeur de visage, X à droite, Y en haut, Z vers la joueuse.
import * as T from 'three';
import { mergeGeometries } from 'three/addons/utils/BufferGeometryUtils.js';
import { pate } from './matiere.js';

const { sin, cos, PI, abs, exp, sqrt, max, min, pow } = Math, V = (x, y, z) => new T.Vector3(x, y, z);
export const FUCHSIA = '#cf1a6c', CREME = '#f3dfc6', ROSE = '#ee9a9c', CANARD = '#1f8a8c', ORANGE = '#ea7a26', CACAO = '#4a2621';

// --- Le visage : largeur et profondeur à chaque hauteur, puis nez, pommettes et creux des yeux.
const HAUT = 1.2, BAS = -.985;
const part = y => { const t = y > -.12 ? (y + .12) / (HAUT + .12) : (y + .12) / (BAS + .12); return pow(max(0, 1 - pow(min(1, abs(t)), y > -.12 ? 2.2 : 2.45)), 1 / (y > -.12 ? 2.2 : 2.45)); };
const large = y => 1.03 * part(y), profond = y => .93 * part(y);
const relief = (x, y) => {
  const a = abs(x), n = 1 - ((x / .118) ** 2 + ((y + .03) / .17) ** 2);
  return .055 * exp(-(((a - .5) / .27) ** 2) - (((y + .3) / .24) ** 2)) - .035 * exp(-(((a - .385) / .2) ** 2) - (((y - .1) / .15) ** 2)) + (n > 0 ? .2 * sqrt(n) * min(1, n * 5) : 0) - .012 * exp(-((x / .12) ** 2) - (((y + .53) / .06) ** 2));
};
export const surface = (x, y) => { const w = large(y); return w < 1e-3 || abs(x) >= w ? 0 : profond(y) * pow(1 - pow(abs(x) / w, 2.15), 1 / 2.15) + relief(x, y); };
export function normaleFace(x, y) { const e = .02; return V(surface(x - e, y) - surface(x + e, y), surface(x, y - e) - surface(x, y + e), 2 * e).normalize(); }

function grille(f, nu, nv, ferme) {
  const p = [], ix = [], w = nu + 1;
  for (let j = 0; j <= nv; j++) for (let i = 0; i <= nu; i++) p.push(...f(i / nu, j / nv));
  for (let j = 0; j < nv; j++) for (let i = 0; i < nu; i++) { const a = j * w + i, b = a + 1, c = a + w, d = c + 1; ix.push(a, b, d, a, d, c); }
  const g = new T.BufferGeometry(); g.setAttribute('position', new T.Float32BufferAttribute(p, 3)); g.setIndex(ix); g.computeVertexNormals();
  if (ferme) { const n = g.attributes.normal; for (let j = 0; j <= nv; j++) { const a = j * w, b = a + nu, v = V(n.getX(a) + n.getX(b), n.getY(a) + n.getY(b), n.getZ(a) + n.getZ(b)).normalize(); n.setXYZ(a, v.x, v.y, v.z); n.setXYZ(b, v.x, v.y, v.z); } }
  return g;
}
export function geoVisage(devant) {                               // devant seul pour les couches, tour complet pour la peau
  const m = devant ? 1 : 2;
  return grille((u, v) => {
    const a = devant ? PI * (1 - u) : PI * (1 - u * 2), y = BAS + (HAUT - BAS) * (.5 - .5 * cos(PI * (.012 + .976 * v))), s = sin(a), c = cos(a), w = large(y);
    const x = w * Math.sign(c) * pow(abs(c), .93), z = profond(y) * Math.sign(s) * pow(abs(s), .93);
    return [x, y, z + (s > 0 ? relief(x, y) * min(1, s * 4) : 0)];
  }, 230 * m, 230, !devant);
}

// --- Boudin le long d'une courbe, avec sillons.
export function boudin(noeuds, rayon, o = {}) {
  const { n = 60, m = 20, plat = 1, sillons = 0, prof = .06, bouts = true, dehors, tord = 0 } = o;
  const c = new T.CatmullRomCurve3(noeuds.map(p => p.isVector3 ? p : V(...p)), !!o.boucle, 'centripetal'), P = c.getSpacedPoints(n), G = P.map((_, i) => c.getTangentAt(i / n));
  let guide = dehors ? null : (abs(G[0].z) < .9 ? V(0, 0, 1) : V(1, 0, 0));
  return grille((u, v) => {
    const i = Math.round(v * n), t = G[i], d = dehors ? dehors(P[i]) : guide, a = -u * 2 * PI + tord * v;
    const N = d.clone().addScaledVector(t, -d.dot(t)).normalize(), B = V(0, 0, 0).crossVectors(t, N); if (!dehors) guide = N;
    let r = typeof rayon === 'function' ? rayon(v) : rayon; if (bouts && !o.boucle) r *= pow(max(1e-4, 1 - pow(abs(2 * v - 1), 14)), .5);
    r *= 1 + (sillons ? prof * (abs(sin(a * sillons * .5)) - .6) : 0) + .012 * sin(v * 23 + a * 2);
    const x = cos(a) * r, y = sin(a) * r * plat;
    return [P[i].x + B.x * x + N.x * y, P[i].y + B.y * x + N.y * y, P[i].z + B.z * x + N.z * y];
  }, m, n, true);
}
export const tourne = (profil, n = 48) => new T.LatheGeometry(new T.SplineCurve(profil.map(p => new T.Vector2(...p))).getPoints(profil.length * 7), n);
export const galet = (x, y, z, e = 2.6, n = 48) => { const s = (a, p) => Math.sign(a) * pow(abs(a), p), q = 2 / e; return grille((u, v) => { const a = PI * 2 * u, b = PI * (v - .5); return [x * s(max(0, cos(b)), q) * s(sin(a), q), y * s(sin(b), q), z * s(max(0, cos(b)), q) * s(cos(a), q)]; }, n, n >> 1, true); };
export const mets = (g, m, ombre = true) => { const o = new T.Mesh(g, m); o.castShadow = ombre; o.receiveShadow = true; return o; };
const place = (g, x, y, z, rx = 0, ry = 0, rz = 0) => g.applyMatrix4(new T.Matrix4().compose(V(x, y, z), new T.Quaternion().setFromEuler(new T.Euler(rx, ry, rz)), V(1, 1, 1)));
const miroir = g => { const h = g.clone().applyMatrix4(new T.Matrix4().makeScale(-1, 1, 1)), i = h.index.array; for (let k = 0; k < i.length; k += 3) { const t = i[k]; i[k] = i[k + 1]; i[k + 1] = t; } h.computeVertexNormals(); return h; };
const paire = g => { g.deleteAttribute('uv'); return mergeGeometries([g, miroir(g)]); };
const nu = g => { g.deleteAttribute('uv'); return g; };

// --- L'héroïne en parties provisoires, remplacées une à une par visage.js, cheveux.js, habits.js et regard.js.
export function tetePlus() { const tete = new T.Group(), buste = tete, chair = pate('#f3b590');
  // oreilles
  const or = paire(boudin([[.98, .1, -.02], [1.1, .13, -.01], [1.205, .05, -.01], [1.2, -.12, 0], [1.1, -.25, .01], [.98, -.23, .02]], t => .075 + .01 * sin(t * PI), { m: 20, plat: 1.1 }));
  const conque = paire(place(galet(.15, .185, .07, 2.1), 1.06, -.06, -.03, 0, .25, 0)), mo = pate('#e98d6b');
  tete.add(mets(or, chair), mets(conque, mo));
  // cou, col et pull
  buste.add(mets(place(new T.CylinderGeometry(.33, .4, .6, 48), 0, -1.12, -.1), chair));
  return tete; }
export function cheveux() { const tete = new T.Group(), chev = pate(CACAO, { roughness: .5, clearcoat: .3, sheenColor: new T.Color('#a8695a') }), loin = p => V(p.x, p.y * .5, p.z + .15).normalize();
  // mèches de devant, séparées au milieu
  const devant = [];
  for (const [d, r, k] of [[0, .165, 0], [.1, .15, .5], [.2, .13, 1.1]]) {
    const pts = []; for (let i = 0; i <= 9; i++) { const t = i / 9, a = .03 + t * 1.22, R = 1.02 + d * .5; const x = R * sin(a) * 1.02 - .0, y = 1.11 + d * .95 - .98 * pow(1 - cos(a), 1.02) * 1.12 + .035 * sin(t * 11 + k) - .02 * d; pts.push(V(x, y, .54 + .32 * cos(a * .9) - d * .8 - t * .42 + .03 * sin(t * 9 + k))); }
    devant.push(nu(boudin(pts, t => r * (.72 + .42 * sin(PI * pow(t, .75))) , { n: 80, m: 40, sillons: 9, prof: .07, plat: .78, dehors: p => V(p.x * .4, p.y * .5, 1).normalize(), tord: .5 })));
  }
  // masses sur les côtés, ondulées, jusqu'aux épaules
  const cotes = [];
  for (const [x0, z0, r, k, bas, ec] of [[.98, -.22, .27, 0, -1.9, .42], [1.14, -.42, .3, 1.3, -2.0, .5], [.9, -.62, .34, 2.2, -2.1, .42], [.6, -.75, .36, .6, -2.1, .3], [1.2, -.3, .16, 2.9, -1.55, .5]]) {
    const pts = []; for (let i = 0; i <= 12; i++) { const t = i / 12, y = .95 + (bas - .95) * t; pts.push(V(x0 * (.72 + .28 * min(1, t * 3)) + ec * pow(t, 1.25) + .085 * sin(t * 12 + k), y, z0 + .1 * sin(t * 10 + k + 1) + .12 * t)); }
    cotes.push(nu(boudin(pts, t => r * (.8 + .3 * sin(PI * t) - .35 * pow(t, 6)), { n: 110, m: 44, sillons: 10, prof: .075, dehors: loin, tord: 1.4 })));
  }
  const calotte = nu(galet(1.09, 1.12, 1.02, 2.15, 96)); place(calotte, 0, .2, -.24);
  const tout = [...devant, ...cotes]; tete.add(mets(mergeGeometries([...tout, ...tout.map(miroir)]), chev), mets(calotte, chev));
  return tete; }
export function bandeau() { const tete = new T.Group(), tissu = pate(FUCHSIA, { roughness: .85, clearcoat: 0, sheen: .8, sheenColor: new T.Color('#ff7db4') });
  // bandeau et noeud
  const arc = []; for (let i = 0; i <= 16; i++) { const a = PI * (i / 16) * 1.1 - .05 * PI; arc.push(V(-1.19 * cos(a), .12 + 1.24 * sin(a), .16 - .06 * sin(a))); }
  tete.add(mets(boudin(arc, t => .19 * (.82 + .25 * sin(PI * t)) * (1 + .03 * sin(t * 60)), { n: 120, m: 32, plat: .62, sillons: 5, prof: .06, dehors: p => V(p.x, p.y - .1, .1).normalize() }), tissu));
  const boucle = grille((u, v) => { // une boucle du noeud : gonflée, pincée au centre, deux plis
    const a = -u * 2 * PI, t = v, h = .1 + .3 * pow(sin(PI * min(1, .12 + t * .62)), 1.2) * (t > .8 ? sqrt(max(0, 1 - ((t - .8) / .2) ** 2)) : 1), e = (.09 + .17 * sin(PI * min(1, t * .9 + .06))) * (t > .8 ? sqrt(max(0, 1 - ((t - .8) / .2) ** 2)) : 1);
    const pli = 1 - .16 * exp(-((sin(a) - .25) ** 2) * 26) * (1 - t) * (cos(a) > 0) ; return [.06 + t * .68, h * sin(a) * 1.0 + .07 * t, e * cos(a) * pli];
  }, 48, 40, true);
  const noeud = new T.Group(); noeud.add(mets(paire(boucle), tissu), mets(galet(.135, .225, .19, 2.8), tissu)); noeud.position.set(0, 1.44, .3); noeud.rotation.x = -.12; tete.add(noeud);
  return tete; }
export function pull() { const buste = new T.Group();
  const laine = pate(FUCHSIA, { tricot: true, roughness: .9, clearcoat: 0, sheen: 1, sheenColor: new T.Color('#ff6fae') });
  const col = []; for (let i = 0; i < 12; i++) { const a = i / 12 * 2 * PI; col.push(V(.44 * cos(a), -1.2, -.1 + .4 * sin(a))); }
  buste.add(mets(boudin(col, .125, { boucle: true, n: 80, m: 24, plat: 1.15, bouts: false, sillons: 0 }), laine));
  const corps = grille((u, v) => { const a = u * 2 * PI, t = v, y = -1.15 - 1.35 * t, w = .4 + .95 * pow(sin(min(1, t * 1.25) * PI / 2), .8), z = .36 + .36 * pow(sin(min(1, t * 1.2) * PI / 2), .8); return [w * sin(a), y, -.12 + z * cos(a)]; }, 96, 60, true); // sens retourné ci-dessous
  corps.index.array.reverse(); corps.computeVertexNormals(); buste.add(mets(corps, laine));
  return buste; }
export function traits() { const tete = new T.Group();
  // yeux, sourcils, bouche
  const trait = pate(CACAO, { suit: true, roughness: .4, clearcoat: .5, grain: .3 }), levre = pate('#d8574f', { suit: true, grain: .3, roughness: .4 }), fermes = new T.Group(), ouverts = new T.Group();
  const sur = (x, y, d = 0) => V(x, y, surface(x, y) + d);
  const ligne = (f, r, m, o) => { const p = []; for (let i = 0; i <= 14; i++) p.push(sur(...f(i / 7 - 1))); return mets(boudin(p, r, { n: 50, m: 14, dehors: () => V(0, 0, 1), ...o }), m, false); };
  const fin = r => t => r * (.5 + .6 * sin(PI * t));
  for (const s of [-1, 1]) {
    fermes.add(ligne(t => [s * .385 + t * .118, .095 + .062 * t * t - .02, .008], fin(.034), trait));
    tete.add(ligne(t => [s * .39 + t * .115, .375 - .04 * t * t + s * t * -.012, .012], fin(.031), trait));
    const oeil = new T.Group(); oeil.position.copy(sur(s * .385, .1, -.012)); oeil.rotation.y = s * .25;
    oeil.add(mets(galet(.072, .09, .045, 2), new T.MeshPhysicalMaterial({ color: '#1d0f10', roughness: .12, clearcoat: 1 }), false));
    const e1 = mets(new T.SphereGeometry(.02, 16, 12), new T.MeshBasicMaterial({ color: '#fff4e8' }), false), e2 = e1.clone(); e1.position.set(-.024, .034, .038); e2.position.set(.024, -.03, .04); e2.scale.setScalar(.5); oeil.add(e1, e2); ouverts.add(oeil);
  }
  const bouche = ligne(t => [t * .115, -.415 + .045 * t * t, .006], fin(.022), levre); tete.add(fermes, ouverts, bouche);
  return { g: tete, fermes, ouverts, bouche }; }

// --- Les outils. Le bout qui touche la peau est à l'origine, le manche part vers +Y.
export function outils() {
  const o = {}, bois = pate(ROSE), creme = pate(CREME), fus = pate(FUCHSIA, { roughness: .4, clearcoat: .6 }), can = pate(CANARD, { roughness: .35, clearcoat: .7 }), or = pate(ORANGE), metal = pate('#e9a79a', { roughness: .25, metalness: .35, clearcoat: 1 }), chair = pate('#f3b590');
  { // pinceau à mousse
    const g = new T.Group(), poils = [];
    for (let r = 0; r < 5; r++) for (let i = 0, n = max(1, r * 8); i < n; i++) { const a = i / n * 2 * PI + r, R = r * .055; poils.push(nu(boudin([[R * 1.25 * cos(a), .02 + R * R * .9, R * 1.25 * sin(a)], [R * 1.12 * cos(a), .22, R * 1.12 * sin(a)], [R * .9 * cos(a), .42, R * .9 * sin(a)]], .032, { n: 6, m: 7 }))); }
    g.add(mets(mergeGeometries(poils), pate('#f6e4c8', { grain: .4 })), mets(tourne([[.001, .36], [.2, .37], [.27, .42], [.27, .5], [.2, .55], [.17, .62], [.2, .75], [.19, .92], [.1, 1.0], [.001, 1.01]]), bois), mets(place(new T.TorusGeometry(.262, .035, 16, 48), 0, .46, 0, PI / 2), or));
    o.mousse = { g, rayon: .27, incline: [-.95, 0, -.62], repos: [-1.72, 0, 0], debout: true, haut: 1.0, son: 'mousse' };
  }
  { // éponge humide
    const g = new T.Group(), geo = galet(.3, .13, .22, 3.4, 64), p = geo.attributes.position;
    for (let i = 0; i < p.count; i++) { const x = p.getX(i), y = p.getY(i), z = p.getZ(i), k = 1 - .07 * pow(max(0, sin(x * 31 + sin(z * 17)) * sin(z * 33 + y * 9) * cos(y * 27)), 2) * 2; p.setXYZ(i, x * k, y * k, z * k); } geo.computeVertexNormals();
    const s = mets(geo, pate('#3aa7a3', { roughness: .8 })); s.position.y = .12; g.add(s); o.eponge = { g, rayon: .3, incline: [PI / 2 - .25, 0, .2], repos: [-1.12, 0, 0], haut: .3, son: 'eponge' };
  }
  { // spatule et son pot
    const g = new T.Group(), lame = grille((u, v) => { const a = u * 2 * PI, t = v, w = (t < .35 ? .19 * pow(sin(PI * min(1, .12 + t * 1.15)), .5) : .19 - .13 * T.MathUtils.smoothstep(t, .3, .62) + .02 * T.MathUtils.smoothstep(t, .7, 1)) * sqrt(max(0, 1 - pow(abs(2 * t - 1), 24))), e = .028 + .03 * T.MathUtils.smoothstep(t, .3, .7); return [w * sin(a), t * 1.15, e * cos(a) + .12 * pow(max(0, .3 - t), 2) * 6]; }, 40, 70, true);
    g.add(mets(lame, creme)); const noix = mets(galet(.13, .1, .05, 2), new T.MeshPhysicalMaterial({ color: '#d3126b', roughness: .25, clearcoat: 1 })); noix.position.set(0, .12, .03); g.add(noix);
    o.masque = { g, rayon: .185, incline: [-.75, 0, -.55], repos: [-.42, .3, .0], couche: [0, 0, .32], pot: true, haut: 1.2, son: 'creme', noix };
  }
  { // compte-gouttes
    const g = new T.Group(), verre = new T.MeshPhysicalMaterial({ color: '#ffe9e2', roughness: .06, clearcoat: 1, transparent: true, opacity: .42, side: T.DoubleSide, depthWrite: false });
    g.add(mets(tourne([[.028, 0], [.036, .03], [.034, .1], [.075, .2], [.08, .3], [.08, .56]]), verre, false), mets(tourne([[.001, .06], [.02, .07], [.055, .2], [.06, .4], [.001, .41]]), new T.MeshPhysicalMaterial({ color: '#f39a55', roughness: .1, clearcoat: 1, emissive: '#c2501f', emissiveIntensity: .25 }), false), mets(tourne([[.001, .53], [.13, .54], [.145, .6], [.145, .72], [.1, .77], [.001, .77]]), bois), mets(tourne([[.001, .74], [.085, .76], [.1, .86], [.095, 1.0], [.05, 1.08], [.001, 1.09]]), fus));
    o.serum = { g, rayon: .13, incline: [-.6, 0, -.62], repos: [.4, 0, 0], debout: true, flacon: true, haut: 1.1, recul: .2 };
  }
  { // rouleau
    const g = new T.Group(), cyl = mets(place(tourne([[.001, -.24], [.08, -.235], [.13, -.17], [.145, 0], [.13, .17], [.08, .235], [.001, .24]].map(p => p)), 0, 0, 0, 0, 0, PI / 2), can), a = new T.Group(); a.add(cyl); a.position.set(0, .06, 0); g.add(a);
    g.add(mets(boudin([[-.27, .06, 0], [-.33, .1, .02], [-.3, .3, .06], [-.1, .42, .08], [0, .5, .08]], .022, { m: 12 }), metal), mets(boudin([[.27, .06, 0], [.33, .1, .02], [.3, .3, .06], [.1, .42, .08], [0, .5, .08]], .022, { m: 12 }), metal), mets(boudin([[0, .46, .08], [0, .7, .1], [0, 1.0, .1], [0, 1.2, .1]], t => .075 + .03 * sin(PI * t), { m: 28 }), can));
    o.rouleau = { g, rayon: .22, incline: [-.95, 0, -.5], repos: [1.05, .1, 0], couche: [.0, 0, 1.2], cylindre: cyl, haut: 1.2, son: 'rouleau' };
  }
  { // concombre
    const g = new T.Group(), dq = mets(tourne([[.001, 0], [.15, 0], [.205, .012], [.21, .035], [.205, .06], [.15, .07], [.001, .07]]), pate('#cfe6a0', { roughness: .35, clearcoat: .7 })), ec = mets(place(new T.TorusGeometry(.2, .035, 14, 48), 0, .035, 0, PI / 2), pate('#3f8f3a')), pep = [];
    for (let i = 0; i < 9; i++) { const a = i / 9 * 2 * PI; pep.push(nu(place(galet(.014, .008, .03, 2, 12), .09 * sin(a), .073, .09 * cos(a), 0, a))); } g.add(dq, ec, mets(mergeGeometries(pep), pate('#f2f3cf')));
    o.concombre = { g, rayon: .2, incline: [PI / 2, 0, 0], repos: [1.72, 0, 0], haut: .3, tas: true };
  }
  { // les doigts, pour décoller et pour pincer les joues
    const g = new T.Group(), doigts = [[[0, .02, .0], [.02, .17, .05], [.1, .34, .06], [.2, .5, .02]], [[-.03, .0, .06], [-.09, .13, .14], [-.05, .32, .2], [.1, .5, .14]]], b = [];
    b.push(boudin(doigts[0], t => .085 + .02 * t, { m: 24 }), boudin(doigts[1], t => .088 + .025 * t, { m: 24 }), boudin([[.2, .22, -.02], [.25, .3, .02], [.27, .45, .02], [.26, .6, 0]], .09, { m: 22 }), boudin([[.32, .28, -.05], [.36, .36, -.02], [.37, .5, -.01], [.33, .64, 0]], .085, { m: 22 }), boudin([[.43, .38, -.07], [.46, .45, -.05], [.45, .56, -.03], [.38, .68, 0]], .072, { m: 22 }), place(galet(.24, .25, .17, 2.3), .23, .62, .05), boudin([[.26, .7, .04], [.36, .95, .06], [.46, 1.2, .1]], .15, { m: 28 }));
    g.add(mets(mergeGeometries(b.map(nu)), pate('#f0a883')), mets(boudin([[.38, .98, .06], [.6, 1.5, .14], [.8, 2.0, .2]], t => .235 + .03 * t, { m: 36, sillons: 12, prof: .05 }), pate(ROSE, { roughness: .9 })));
    o.main = { g, rayon: .26, incline: [-.35, 0, -.5], haut: 1, cachee: true };
  }
  return o;
}

export function pot(couleur, r = .3, h = .42, bouchon = '#fff', o = {}) {
  const g = new T.Group(), m = pate(couleur, { roughness: .45, clearcoat: .4 });
  g.add(mets(tourne([[.001, 0], [r * .85, 0], [r, .05], [r * 1.03, h * .5], [r * .97, h - .04], [r * .82, h], [r * .8, h + .03]].concat(o.ouvert ? [[r * .74, h + .03], [r * .72, h - .08], [.001, h - .1]] : [[.001, h + .03]])), m));
  if (o.ouvert) { const c = mets(tourne([[.001, h + .14], [.03, h + .12], [r * .25, h + .05], [r * .5, h + .035], [r * .73, h - .01], [r * .73, h - .06]]), o.contenu); g.add(c); }
  else { g.add(mets(tourne([[.001, h + .01], [r * .92, h + .01], [r * 1.02, h + .05], [r * 1.02, h + .15], [r * .9, h + .2], [.001, h + .205]]), pate(bouchon))); if (o.bouton) { const b = mets(galet(.07, .07, .07, 2), pate(o.bouton)); b.position.y = h + .26; g.add(b); } }
  if (o.etiquette) { const e = grille((u, v) => { const a = (u - .5) * 1.1, R = r * 1.045; return [R * sin(a), h * (.25 + .45 * v), R * cos(a)]; }, 20, 8); g.add(mets(e, pate(o.etiquette), false)); }
  return g;
}

export function decor() {
  const loin = new T.Group(), pres = new T.Group(), mur = pate('#e79d95', { roughness: .95, clearcoat: 0, grain: 1.6 }), rose = pate('#eda79c'), planche = pate('#d9806f');
  const m = mets(new T.PlaneGeometry(16, 10), mur); m.position.set(0, 0, -3.2); loin.add(m);
  const miroirB = mets(new T.TorusGeometry(1.85, .15, 24, 90), pate(CREME)); miroirB.position.set(0, .75, -2.75); const glace = mets(new T.CircleGeometry(1.8, 64), new T.MeshStandardMaterial({ color: '#f3c5b8', roughness: .5 })); glace.position.set(0, .75, -2.9); loin.add(miroirB, glace);
  const pose = (g, x, y, z, s = 1) => { g.position.set(x, y, z); g.scale.setScalar(s); loin.add(g); };
  for (const [y, s] of [[.72, 1], [-.72, 1]]) for (const c of [-1, 1]) { const p = mets(galet(1.35, .075, .42, 6), planche); p.position.set(c * 3.55, y, -2.7); loin.add(p); }
  pose(pot(CREME, .3, .5, CREME, { bouton: ROSE }), -3.9, .8, -2.6); pose(pot(FUCHSIA, .28, .38, ROSE, { etiquette: CREME }), -3.15, .8, -2.55); pose(pot(CANARD, .2, .62, CREME), -2.6, .8, -2.6);
  pose(pot(ROSE, .32, .4, FUCHSIA, { etiquette: CREME }), 2.75, .8, -2.6); pose(pot(CANARD, .19, .7, CREME), 3.4, .8, -2.65); pose(pot(ORANGE, .24, .42, CREME), 3.95, .8, -2.6);
  pose(pot(FUCHSIA, .3, .36, CREME, { etiquette: ROSE }), -3.8, -.64, -2.6); pose(pot('#8cc9bb', .27, .4, CANARD), -3.0, -.64, -2.5); pose(pot('#8cc9bb', .3, .48, '#8cc9bb'), 2.8, -.64, -2.5); pose(pot(ORANGE, .28, .4, ORANGE), 3.6, -.64, -2.6);
  // le comptoir devant elle
  const t = mets(galet(4.6, .22, .72, 7, 90), pate('#f6e3cf', { clearcoat: .35, roughness: .5 })); t.position.set(0, -2.02, 1.45); const f = mets(galet(4.5, .8, .6, 8, 60), rose); f.position.set(0, -2.95, 1.4); pres.add(t, f);
  return { loin, pres };
}
