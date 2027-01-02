// Trancher une forme par un plan et refermer la coupe. Une forme : douze nombres par sommet (place, normale, tangente et sens, image), la matière de chacun, les triangles.
const PAS = 12, demi = h => { const s = h & 32768 ? -1 : 1, e = h >> 10 & 31, m = h & 1023; return e ? s * (1 + m / 1024) * 2 ** (e - 15) : s * m * 2 ** -24; };
const f = new Float32Array(1), u = new Uint32Array(f.buffer), versDemi = x => { f[0] = x; const b = u[0], s = b >>> 16 & 32768, e = (b >>> 23 & 255) - 112; if (e <= 0) return s; if (e >= 31) return s | 31743; return s | e << 10 | b >>> 13 & 1023; };

export function geometrie(o, morceau) {
  const q = o.morceaux[morceau].maillage, n = q?.nombreSommets ?? 0, v = new Float32Array(n * PAS), mat = new Uint8Array(n), d = new DataView(o.octets.buffer, o.octets.byteOffset), tri = [];
  for (let i = 0; i < n; i++) { const a = (q.premierSommet + i) * 20, k = i * PAS; for (let j = 0; j < 3; j++) { v[k + j] = o.p0[j] + (o.p1[j] - o.p0[j]) * d.getUint16(a + 2 * j, true) / 65535; v[k + 3 + j] = d.getInt8(a + 8 + j) / 127; } mat[i] = d.getUint8(a + 11); for (let j = 0; j < 4; j++) v[k + 6 + j] = d.getInt8(a + 12 + j) / 127; v[k + 10] = demi(d.getUint16(a + 16, true)); v[k + 11] = demi(d.getUint16(a + 18, true)); }
  for (const g of q?.groupes ?? []) for (let i = 0; i < g.nombreIndices; i++) tri.push(d.getUint32(o.sommets * 20 + (g.premierIndice + i) * 4, true) - q.premierSommet);
  return { v, mat, tri };
}
// Rangée comme les autres objets, vingt octets par sommet.
export function serrer(t, o) {
  const n = t.mat.length, b = new Uint8Array(n * 20), d = new DataView(b.buffer), s = x => Math.round(Math.max(-1, Math.min(1, x)) * 127);
  for (let i = 0; i < n; i++) { const a = i * 20, k = i * PAS; for (let j = 0; j < 3; j++) { d.setUint16(a + 2 * j, Math.round(Math.max(0, Math.min(1, (t.v[k + j] - o.p0[j]) / Math.max(o.p1[j] - o.p0[j], 1e-9))) * 65535), true); d.setInt8(a + 8 + j, s(t.v[k + 3 + j])); } d.setUint8(a + 11, t.mat[i]); for (let j = 0; j < 4; j++) d.setInt8(a + 12 + j, s(t.v[k + 6 + j])); d.setUint16(a + 16, versDemi(t.v[k + 10]), true); d.setUint16(a + 18, versDemi(t.v[k + 11]), true); }
  return { sommets: b, indices: new Uint32Array(t.tri) };
}

const croix = (a, b, c) => (b[0] - a[0]) * (c[1] - a[1]) - (b[1] - a[1]) * (c[0] - a[0]), aire = p => { let s = 0; for (let i = 0, j = p.length - 1; i < p.length; j = i++) s += p[j][0] * p[i][1] - p[i][0] * p[j][1]; return s / 2; };
const dedansDe = (p, q) => { let d = false; for (let i = 0, j = p.length - 1; i < p.length; j = i++) if (p[i][1] > q[1] !== p[j][1] > q[1] && q[0] < (p[j][0] - p[i][0]) * (q[1] - p[i][1]) / (p[j][1] - p[i][1]) + p[i][0]) d = !d; return d; };
// Un contour dans le sens direct, en triangles. S'il se croise, il finit en éventail plutôt que de laisser un trou.
function oreilles(p, sortie) {
  const v = p.map((_, i) => i), meme = (a, b) => a[0] === b[0] && a[1] === b[1]; let i = 0, rate = 0;
  while (v.length > 3 && rate < v.length) {
    const n = v.length; i %= n; const a = p[v[(i + n - 1) % n]], b = p[v[i]], c = p[v[(i + 1) % n]], s = croix(a, b, c);
    const ok = s > 0 && !v.some(k => { const q = p[k]; return !meme(q, a) && !meme(q, b) && !meme(q, c) && croix(a, b, q) >= 0 && croix(b, c, q) >= 0 && croix(c, a, q) >= 0; });
    if (ok || Math.abs(s) < 1e-13) { if (ok) sortie.push(a, b, c); v.splice(i, 1); rate = 0; if (i) i--; } else { i++; rate++; }
  }
  for (let k = 1; k + 1 < v.length; k++) sortie.push(p[v[0]], p[v[k]], p[v[k + 1]]);
}

// Garde le côté `cote` du plan n · p = d ; `dedans` est la matière que la lame met à nu.
export function tailler(t, n, d, cote, dedans) {
  const N = t.mat.length, h = new Float32Array(N), neuf = new Int32Array(N).fill(-1), v = [], mat = [], tri = [], milieux = new Map, bords = [];
  for (let i = 0; i < N; i++) { h[i] = (t.v[i * PAS] * n[0] + t.v[i * PAS + 1] * n[1] + t.v[i * PAS + 2] * n[2] - d) * cote; if (Math.abs(h[i]) < 1e-7) h[i] = 1e-7; }
  const garder = i => { if (neuf[i] < 0) { neuf[i] = mat.length; mat.push(t.mat[i]); for (let j = 0; j < PAS; j++) v.push(t.v[i * PAS + j]); } return neuf[i]; };
  const couper = (a, b) => { const c = a * N + b; let x = milieux.get(c); if (x !== undefined) return x; const k = h[a] / (h[a] - h[b]), s = []; for (let j = 0; j < PAS; j++) s.push(t.v[a * PAS + j] + (t.v[b * PAS + j] - t.v[a * PAS + j]) * k); s[9] = t.v[a * PAS + 9]; const l = Math.hypot(s[3], s[4], s[5]) || 1; for (let j = 3; j < 6; j++) s[j] /= l; x = mat.length; mat.push(t.mat[a]); v.push(...s); milieux.set(c, x); return x; };
  const lieu = i => v.slice(i * PAS, i * PAS + 3); let aireM = 0, aireU = 0;
  for (let k = 0; k < t.tri.length; k += 3) {
    const i = [t.tri[k], t.tri[k + 1], t.tri[k + 2]], dans = i.filter(j => h[j] > 0).length;
    if (t.mat[i[0]] === dedans) { const [a, b, c] = i.map(j => t.v.subarray(j * PAS, j * PAS + PAS)), x = [0, 1, 2].map(j => b[j] - a[j]), y = [0, 1, 2].map(j => c[j] - a[j]); aireM += Math.hypot(x[1] * y[2] - x[2] * y[1], x[2] * y[0] - x[0] * y[2], x[0] * y[1] - x[1] * y[0]); aireU += Math.abs((b[10] - a[10]) * (c[11] - a[11]) - (b[11] - a[11]) * (c[10] - a[10])); }
    if (!dans) continue; if (dans === 3) { for (const j of i) tri.push(garder(j)); continue; }
    let s = 0; while (!(h[i[s]] > 0 !== h[i[(s + 1) % 3]] > 0 && h[i[s]] > 0 !== h[i[(s + 2) % 3]] > 0)) s++; const a = i[s], b = i[(s + 1) % 3], c = i[(s + 2) % 3];
    if (h[a] > 0) { const p = couper(a, b), q = couper(a, c); tri.push(garder(a), p, q); bords.push([lieu(p), lieu(q)]); } else { const p = couper(b, a), q = couper(c, a), B = garder(b), C = garder(c); tri.push(p, B, C, p, C, q); bords.push([lieu(q), lieu(p)]); }
  }
  // Le couvercle : les bords se suivent bout à bout et forment des contours, qu'on remplit.
  const un = a => { const l = Math.hypot(...a) || 1; return a.map(x => x / l); }, x3 = (a, b) => [a[1] * b[2] - a[2] * b[1], a[2] * b[0] - a[0] * b[2], a[0] * b[1] - a[1] * b[0]], U = un(x3(Math.abs(n[1]) < .9 ? [0, 1, 0] : [1, 0, 0], n)), W = x3(n, U), fois = (a, b) => a[0] * b[0] + a[1] * b[1] + a[2] * b[2], cle = p => Math.round(p[0] * 2e4) + "," + Math.round(p[1] * 2e4);
  const b2 = [], departs = new Map; for (const [p, q] of bords) { const a = [fois(p, U), fois(p, W)], b = [fois(q, U), fois(q, W)], k = cle(a); if (k === cle(b)) continue; if (!departs.has(k)) departs.set(k, []); departs.get(k).push(b2.length); b2.push([a, b]); }
  const pris = new Uint8Array(b2.length), contours = []; for (let k = 0; k < b2.length; k++) { if (pris[k]) continue; const c = [], debut = cle(b2[k][0]); let i = k; while (i !== undefined) { pris[i] = 1; c.push(b2[i][0]); const s = cle(b2[i][1]); if (s === debut) break; i = departs.get(s)?.find(j => !pris[j]); } if (c.length >= 3 && Math.abs(aire(c)) > 1e-9) contours.push(c); }
  contours.sort((a, b) => Math.abs(aire(b)) - Math.abs(aire(a))); const pleins = [], faces = [];
  for (const c of contours) { const ou = pleins.findLastIndex(p => dedansDe(p, c[0])); if (ou < 0) { if (aire(c) < 0) c.reverse(); pleins.push(c); continue; } if (aire(c) > 0) c.reverse(); const p = pleins[ou]; let bi = 0, bj = 0, m = 1e9; p.forEach((a, i) => c.forEach((b, j) => { const l = (a[0] - b[0]) ** 2 + (a[1] - b[1]) ** 2; if (l < m) { m = l; bi = i; bj = j; } })); pleins[ou] = [...p.slice(0, bi + 1), ...c.map((_, j) => c[(bj + j) % c.length]), c[bj], ...p.slice(bi)]; }
  for (const p of pleins) oreilles(p, faces); const ech = aireM > 1e-9 && aireU > 1e-9 ? Math.sqrt(aireU / aireM) : 16, vus = new Map;
  for (const q of faces) { const k = cle(q); if (!vus.has(k)) { vus.set(k, mat.length); mat.push(dedans); v.push(...[0, 1, 2].map(j => n[j] * d + U[j] * q[0] + W[j] * q[1]), ...n.map(x => -cote * x), ...U, 1, q[0] * ech, q[1] * ech); } tri.push(vus.get(k)); }
  if (cote > 0) for (let k = tri.length - faces.length; k < tri.length; k += 3) [tri[k + 1], tri[k + 2]] = [tri[k + 2], tri[k + 1]]; // La coupe regarde du côté que la lame a libéré.
  return { v: new Float32Array(v), mat: new Uint8Array(mat), tri };
}
