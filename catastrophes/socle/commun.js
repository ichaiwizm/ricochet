/* Ce que toutes les briques partagent : unités, hasard rejouable, événements. Aucune dépendance. */
export const GRAVITE = 9.81;
export const EPAISSEUR = { papier: 0.03, carton: 0.12, ondule: 0.22 };   // mètres
export const ETAGE = 1.6;
/** Couleurs du papier. Un module n'en invente pas : il les prend ici, ou demande l'ajout. */
export const COULEURS = {
  kraft: '#b98a5e', kraftClair: '#d2a77c', blanc: '#f4efe6', creme: '#f3e2bd', rouge: '#c9402f', corail: '#ee7657',
  orange: '#f08a2c', jaune: '#f3cb4e', vert: '#74b04c', vertFonce: '#3f8f5a', turquoise: '#3fb3b5', bleu: '#3b8fd0',
  bleuFonce: '#2b5fa3', violet: '#9b6fc0', rose: '#ee9fb8', gris: '#a9a7a3', bitume: '#55535a', ciel: '#bfe0ea', mer: '#3fa2d6', braise: '#ff6a1f',
};
/** Hasard rejouable. Jamais Math.random dans une brique. */
export function hasard(graine = 1) {
  let a = (typeof graine === 'string' ? [...graine].reduce((h, c) => Math.imul(h ^ c.charCodeAt(0), 16777619), 2166136261) : graine) >>> 0;
  const r = () => { a = (a + 0x6d2b79f5) >>> 0; let t = Math.imul(a ^ (a >>> 15), 1 | a); t = (t + Math.imul(t ^ (t >>> 7), 61 | t)) ^ t; return ((t ^ (t >>> 14)) >>> 0) / 4294967296; };
  r.entre = (x, y) => x + (y - x) * r();
  r.entier = (x, y) => Math.floor(r.entre(x, y + 1));
  r.parmi = l => l[Math.floor(r() * l.length)];
  return r;
}
/** Le bus : `sur(nom, f)` rend de quoi se désabonner, `dire(nom, donnees)` prévient tout de suite. */
export function bus() {
  const m = new Map();
  return {
    sur(nom, f) { (m.get(nom) ?? m.set(nom, new Set()).get(nom)).add(f); return () => m.get(nom)?.delete(f); },
    dire(nom, d = {}) { for (const f of m.get(nom) ?? []) f(d); },
  };
}
