/* Report de charge : quel effort passe dans chaque lien d'un immeuble qui tient encore ?
   Chaque pièce peut glisser et tourner un peu (six inconnues), chaque lien est un ressort. On cherche l'équilibre sous
   le poids et les poussées par gradient conjugué, quelques tours par image : le calcul reprend où il s'était arrêté.
   Le déplacement trouvé sert deux fois : il dit ce qui va céder et de combien l'immeuble plie. Aucune dépendance. */
export const DENSITE = { carton: 50, ondule: 42, papier: 22, soie: 12 };   // kg par m³, comme physique/air.js
const BRAS = 0.5;          // m : distance à laquelle un lien résiste à la rotation
const AIRE = c => Math.abs(c.reduce((s, [x, y], i) => { const [u, v] = c[(i + 1) % c.length]; return s + x * v - u * y; }, 0)) / 2;

/** Masse d'une pièce de Plan, en kilogrammes, trous déduits. */
export function masse(q) {
  const [a, b, c] = q.taille, d = DENSITE[q.matiere] ?? 50;
  if (q.forme === 'tube') return Math.max(0.5, Math.PI * a * a / 4 * b * d * 0.35);     // un tube de carton est creux
  if (q.forme === 'boite') return Math.max(0.5, a * b * c * d * (Math.min(a, b, c) > 0.5 ? 0.3 : 1));
  const s = (q.contour ? AIRE(q.contour) : a * b) - (q.trous ?? []).reduce((t, k) => t + AIRE(k), 0);
  return Math.max(0.5, Math.max(s, 0.15 * a * b) * c * d);
}

const unite = (x, y, z) => { const d = Math.hypot(x, y, z) || 1; return [x / d, y / d, z / d]; };
const grandir = (t, n) => { const r = new t.constructor(n); r.set(t); return r; };

export class Reseau {
  constructor(n = 64, m = 128) {
    this.n = this.m = 0;
    this.x = new Float64Array(n * 3); this.masse = new Float64Array(n); this.fixe = new Uint8Array(n); this.dans = new Uint8Array(n);
    for (const k of ['u', 'u0', 'f', 'r', 'z', 'd', 'Ad']) this[k] = new Float64Array(n * 6);
    this.inv = new Float64Array(n * 36);
    this.a = new Int32Array(m); this.b = new Int32Array(m); this.p = new Float64Array(m * 3); this.pb = new Float64Array(m * 3); this.axe = new Array(m); this.vif = new Uint8Array(m);
    for (const k of ['force', 'cap', 'dom', 'effort', 'pli']) this[k] = new Float64Array(m);
    this.actifs = new Int32Array(m); this.na = 0; this.K = 1; this.neuf = true; this.forme = true; this.converge = false; this.tours = 0;
  }
  noeud(x, y, z, masse, fixe = false) {
    const i = this.n++;
    if (i >= this.masse.length) {
      const c = this.masse.length * 2; this.x = grandir(this.x, c * 3); this.masse = grandir(this.masse, c); this.fixe = grandir(this.fixe, c); this.dans = grandir(this.dans, c);
      for (const k of ['u', 'u0', 'f', 'r', 'z', 'd', 'Ad']) this[k] = grandir(this[k], c * 6);
      this.inv = grandir(this.inv, c * 36);
    }
    this.x[i * 3] = x; this.x[i * 3 + 1] = y; this.x[i * 3 + 2] = z; this.masse[i] = masse; this.fixe[i] = fixe ? 1 : 0; this.dans[i] = 1;
    this.forme = true; return i;
  }
  /** `pb` différent de `p` : un fil tendu entre deux points, qui ne travaille que dans sa longueur. */
  lien(a, b, p, force, pli = 1, pb = null) {
    const l = this.m++;
    if (l >= this.a.length) {
      const c = this.a.length * 2; for (const k of ['a', 'b', 'vif', 'force', 'cap', 'dom', 'effort', 'pli', 'actifs']) this[k] = grandir(this[k], c);
      this.p = grandir(this.p, c * 3); this.pb = grandir(this.pb, c * 3);
    }
    this.a[l] = a; this.b[l] = b; this.p.set(p, l * 3); this.pb.set(pb ?? p, l * 3); this.axe[l] = pb ? unite(pb[0] - p[0], pb[1] - p[1], pb[2] - p[2]) : null; this.vif[l] = 1; this.force[l] = this.cap[l] = force; this.dom[l] = this.effort[l] = 0; this.pli[l] = pli;
    this.forme = true; return l;
  }
  /** Retient les liens utiles et prépare l'inverse de chaque bloc 6 × 6. */
  preparer() {
    const { a, b, x, p, pb, vif, dans, fixe, inv, actifs } = this; let na = 0;
    inv.fill(0, 0, this.n * 36);
    for (let l = 0; l < this.m; l++) {
      if (!vif[l] || !dans[a[l]] || !dans[b[l]] || (fixe[a[l]] && fixe[b[l]])) continue;
      actifs[na++] = l;
      const k = this.raideur(l), w = k * BRAS * BRAS * this.pli[l];
      for (const i of [a[l], b[l]]) {
        const o = i * 36, c = i === a[l] ? p : pb, rx = c[l * 3] - x[i * 3], ry = c[l * 3 + 1] - x[i * 3 + 1], rz = c[l * 3 + 2] - x[i * 3 + 2];
        inv[o] += k; inv[o + 7] += k; inv[o + 14] += k;
        // moitié basse seulement : couple = r × k(u + θ × r)
        inv[o + 19] -= k * rz; inv[o + 20] += k * ry; inv[o + 24] += k * rz; inv[o + 26] -= k * rx; inv[o + 30] -= k * ry; inv[o + 31] += k * rx;
        inv[o + 21] += k * (ry * ry + rz * rz) + w; inv[o + 28] += k * (rx * rx + rz * rz) + w; inv[o + 35] += k * (rx * rx + ry * ry) + w;
        inv[o + 27] -= k * rx * ry; inv[o + 33] -= k * rx * rz; inv[o + 34] -= k * ry * rz;
      }
    }
    this.na = na;
    for (let i = 0; i < this.n; i++) if (dans[i] && !fixe[i]) inverser(inv, i * 36);
    this.forme = false; this.neuf = true;
  }
  raideur(l) { const d = this.dom[l]; return this.K * (d >= 1 ? 0.02 : 1 - 0.9 * d); }
  /** sortie = A·v, sur les liens actifs. */
  appliquer(v, s) {
    const { a, b, x, p, pb, axe, actifs, fixe } = this; s.fill(0, 0, this.n * 6);
    for (let t = 0; t < this.na; t++) {
      const l = actifs[t], i = a[l], j = b[l], I = i * 6, J = j * 6, k = this.raideur(l), w = k * BRAS * BRAS * this.pli[l];
      const px = p[l * 3], py = p[l * 3 + 1], pz = p[l * 3 + 2], ax = px - x[i * 3], ay = py - x[i * 3 + 1], az = pz - x[i * 3 + 2], bx = pb[l * 3] - x[j * 3], by = pb[l * 3 + 1] - x[j * 3 + 1], bz = pb[l * 3 + 2] - x[j * 3 + 2];
      let fx = k * (v[I] + v[I + 4] * az - v[I + 5] * ay - v[J] - v[J + 4] * bz + v[J + 5] * by);
      let fy = k * (v[I + 1] + v[I + 5] * ax - v[I + 3] * az - v[J + 1] - v[J + 5] * bx + v[J + 3] * bz);
      let fz = k * (v[I + 2] + v[I + 3] * ay - v[I + 4] * ax - v[J + 2] - v[J + 3] * by + v[J + 4] * bx);
      const e = axe[l]; if (e) { const q = fx * e[0] + fy * e[1] + fz * e[2]; fx = q * e[0]; fy = q * e[1]; fz = q * e[2]; }
      const wx = w * (v[I + 3] - v[J + 3]), wy = w * (v[I + 4] - v[J + 4]), wz = w * (v[I + 5] - v[J + 5]);
      s[I] += fx; s[I + 1] += fy; s[I + 2] += fz; s[I + 3] += ay * fz - az * fy + wx; s[I + 4] += az * fx - ax * fz + wy; s[I + 5] += ax * fy - ay * fx + wz;
      s[J] -= fx; s[J + 1] -= fy; s[J + 2] -= fz; s[J + 3] -= by * fz - bz * fy + wx; s[J + 4] -= bz * fx - bx * fz + wy; s[J + 5] -= bx * fy - by * fx + wz;
    }
    for (let i = 0; i < this.n; i++) if (fixe[i]) for (let c = i * 6, e = c + 6; c < e; c++) s[c] = 0;
  }
  /** Avance la recherche d'équilibre de `tours` au plus. Rend le nombre de tours faits ; `converge` dit si l'effort est lisible. */
  resoudre(tours, precision = 0.02) {
    if (this.forme) this.preparer();
    const { u, f, r, z, d, Ad, dans, fixe } = this, N = this.n * 6; let t = 0;
    if (this.neuf) {
      for (let i = 0; i < this.n; i++) if (!dans[i] || fixe[i]) for (let c = i * 6; c < i * 6 + 6; c++) u[c] = f[c] = 0;
      this.appliquer(u, r); this.ff = 0;
      for (let c = 0; c < N; c++) { r[c] = f[c] - r[c]; this.ff += f[c] * f[c]; }
      this.rz = this.conditionner(); d.set(z.subarray(0, N)); this.neuf = false; this.converge = false;
    }
    for (; t < tours && !this.converge; t++) {
      this.appliquer(d, Ad); let dAd = 0; for (let c = 0; c < N; c++) dAd += d[c] * Ad[c];
      if (!(dAd > 1e-30)) { this.converge = true; break; }
      const g = this.rz / dAd; let rr = 0;
      for (let c = 0; c < N; c++) { u[c] += g * d[c]; r[c] -= g * Ad[c]; rr += r[c] * r[c]; }
      const rz = this.conditionner(), h = rz / this.rz; this.rz = rz;
      for (let c = 0; c < N; c++) d[c] = z[c] + h * d[c];
      if (rr <= precision * precision * this.ff) this.converge = true;
    }
    this.tours += t; return t;
  }
  conditionner() {
    const { r, z, inv, dans, fixe } = this; let s = 0;
    for (let i = 0; i < this.n; i++) {
      const I = i * 6, o = i * 36;
      if (!dans[i] || fixe[i]) { for (let c = 0; c < 6; c++) z[I + c] = r[I + c] = 0; continue; }
      for (let c = 0; c < 6; c++) { let v = 0; for (let e = 0; e < 6; e++) v += inv[o + c * 6 + e] * r[I + e]; z[I + c] = v; s += v * r[I + c]; }
    }
    return s;
  }
  /** Effort de chaque lien actif, en newtons : traction ou cisaillement, plus la rotation ramenée au bras du lien. */
  efforts() {
    const { a, b, x, p, pb, axe, u, actifs, effort } = this;
    for (let t = 0; t < this.na; t++) {
      const l = actifs[t], i = a[l], j = b[l], I = i * 6, J = j * 6, k = this.raideur(l), w = k * BRAS * this.pli[l];
      const px = p[l * 3], py = p[l * 3 + 1], pz = p[l * 3 + 2], ax = px - x[i * 3], ay = py - x[i * 3 + 1], az = pz - x[i * 3 + 2], bx = pb[l * 3] - x[j * 3], by = pb[l * 3 + 1] - x[j * 3 + 1], bz = pb[l * 3 + 2] - x[j * 3 + 2];
      const dx = u[I] + u[I + 4] * az - u[I + 5] * ay - u[J] - u[J + 4] * bz + u[J + 5] * by, dy = u[I + 1] + u[I + 5] * ax - u[I + 3] * az - u[J + 1] - u[J + 5] * bx + u[J + 3] * bz, dz = u[I + 2] + u[I + 3] * ay - u[I + 4] * ax - u[J + 2] - u[J + 3] * by + u[J + 4] * bx, e = axe[l];
      effort[l] = e ? k * Math.abs(dx * e[0] + dy * e[1] + dz * e[2]) : k * Math.hypot(dx, dy, dz) + w * Math.hypot(u[I + 3] - u[J + 3], u[I + 4] - u[J + 4], u[I + 5] - u[J + 5]);
    }
  }
}

/** Inverse d'un bloc symétrique donné par sa moitié basse (Cholesky), sur place. */
const L = new Float64Array(36), M = new Float64Array(36);
function inverser(A, o) {
  const t = (A[o] + A[o + 7] + A[o + 14]) * 1e-6 + 1e-9;
  for (let i = 0; i < 6; i++) for (let j = 0; j <= i; j++) {
    let s = A[o + i * 6 + j] + (i === j ? t : 0); for (let k = 0; k < j; k++) s -= L[i * 6 + k] * L[j * 6 + k];
    L[i * 6 + j] = i === j ? Math.sqrt(Math.max(s, t)) : s / L[j * 6 + j];
  }
  M.fill(0);
  for (let c = 0; c < 6; c++) for (let i = c; i < 6; i++) { let s = i === c ? 1 : 0; for (let k = c; k < i; k++) s -= L[i * 6 + k] * M[k * 6 + c]; M[i * 6 + c] = s / L[i * 7]; }
  for (let i = 0; i < 6; i++) for (let j = 0; j < 6; j++) { let s = 0; for (let k = Math.max(i, j); k < 6; k++) s += M[k * 6 + i] * M[k * 6 + j]; A[o + i * 6 + j] = s; }
}
