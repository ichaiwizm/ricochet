/* L'air et le poids du carton. Fonctions pures, sans Rapier ni allocation : elles modifient les tableaux reçus.
   Règle du poids : une grande pièce tombe à sa vitesse limite, v = √(2·m·g / (ρ·C·A)). Avec ces densités, une plaque de carton
   à plat plafonne vers 9 m/s, une feuille vers 3, une soie vers 1,5 ; un bloc creux descend tout droit, presque en chute libre.
   Une tour de 28 m met donc 3 à 5 s à finir de tomber, sans toucher au temps. */
export const DENSITE = { soie: 12, papier: 22, carton: 50, ondule: 42 };   // kg/m³, carton creux compris
export const masseDe = (matiere, volume) => Math.max(0.002, (DENSITE[matiere] ?? DENSITE.carton) * volume);
const POUSSEE = 0.5 * 1.2 * 1.15;   // ½ · masse de l'air · traînée d'une face plate
const GLISSE = 0.02;                // ce que l'air retient d'une face qu'il longe
const AVANCE = 0.3;                 // l'appui de l'air se déplace vers le bord d'attaque : c'est lui qui fait tournoyer
const u = [0, 0, 0], o = [0, 0, 0], F = [0, 0, 0], r = [0, 0, 0];

/** v ← q·v (sens = 1) ou q⁻¹·v (sens = −1), dans `s`. */
export function tourner(q, v, s, sens = 1) {
  const x = q[0] * sens, y = q[1] * sens, z = q[2] * sens, w = q[3], a = v[0], b = v[1], c = v[2];
  const tx = 2 * (y * c - z * b), ty = 2 * (z * a - x * c), tz = 2 * (x * b - y * a);
  s[0] = a + w * tx + y * tz - z * ty; s[1] = b + w * ty + z * tx - x * tz; s[2] = c + w * tz + x * ty - y * tx;
  return s;
}
/** Prise au vent d'un corps : demi-tailles, centre, aire de chaque face, inertie. `parties` : [{demi, aire, p, q}]. */
export function prise(parties, masse) {
  const mi = [1e9, 1e9, 1e9], ma = [-1e9, -1e9, -1e9], aire = [0, 0, 0], e = [0, 0, 0], l = [0, 0, 0];
  for (const c of parties) for (let k = 0; k < 3; k++) {
    e[0] = e[1] = e[2] = 0; e[k] = 1; tourner(c.q, e, l, -1);   // axe k du corps, vu par la partie
    const h = Math.abs(l[0]) * c.demi[0] + Math.abs(l[1]) * c.demi[1] + Math.abs(l[2]) * c.demi[2];
    mi[k] = Math.min(mi[k], c.p[k] - h); ma[k] = Math.max(ma[k], c.p[k] + h);
    aire[k] += Math.abs(l[0]) * c.aire[0] + Math.abs(l[1]) * c.aire[1] + Math.abs(l[2]) * c.aire[2];
  }
  const d = mi.map((m, k) => Math.max(0.005, (ma[k] - m) / 2)), centre = mi.map((m, k) => (ma[k] + m) / 2);
  for (let k = 0; k < 3; k++) aire[k] = Math.min(aire[k], 4 * d[(k + 1) % 3] * d[(k + 2) % 3]);   // des cloisons se cachent l'une l'autre
  const inertie = d.map((_, k) => masse / 3 * (d[(k + 1) % 3] ** 2 + d[(k + 2) % 3] ** 2));
  return { demi: d, centre, aire, inertie, masse };
}
/** Un pas d'air sur un corps : freine `v` et `w` (repère du monde) selon les faces offertes, et fait tourner les feuilles. */
export function freiner(c, q, v, w, vent, dt) {
  const { aire: A, demi: h, masse: m, inertie: I } = c;
  u[0] = v[0] - vent[0]; u[1] = v[1] - vent[1]; u[2] = v[2] - vent[2];
  tourner(q, u, u, -1); tourner(q, w, o, -1);
  const n = Math.hypot(u[0], u[1], u[2]), tout = A[0] + A[1] + A[2];
  if (n > 0.01) for (let k = 0; k < 3; k++) {
    const g = POUSSEE * (A[k] + GLISSE * (tout - A[k])) * n / m, f = g / (1 + g * dt);   // implicite : ne dépasse jamais l'arrêt
    F[k] = -f * u[k]; r[k] = AVANCE * h[k] * u[k] / n;
  } else F[0] = F[1] = F[2] = 0;
  for (let k = 0; k < 3; k++) {
    const a = (k + 1) % 3, b = (k + 2) % 3;
    const couple = Math.max(-4, Math.min(4, m * (r[a] * F[b] - r[b] * F[a]) / I[k] * dt));
    const frein = 0.75 * POUSSEE * (A[a] * h[b] + A[b] * h[a]) / m * Math.abs(o[k]) + 0.1;
    u[k] = F[k] * dt; o[k] = (o[k] + couple) / (1 + frein * dt);
  }
  tourner(q, u, u); v[0] += u[0]; v[1] += u[1]; v[2] += u[2];
  tourner(q, o, w);
}
/** Aire offerte à un souffle de direction `d` (monde, unité). */
export function aireVue(c, q, d) { tourner(q, d, u, -1); return Math.abs(u[0]) * c.aire[0] + Math.abs(u[1]) * c.aire[1] + Math.abs(u[2]) * c.aire[2]; }
