// Le trajet : tout ce qui se règle sans toucher au moteur. x va du départ (-186) au marché (188), u se compte en travers de la route, positif à droite du camion.
export const DEPART = -186, MARCHE = 188;
export const routeZ = x => 20 * Math.sin(x / 62) + 9 * Math.sin(x / 171 + .6) - 5;
export const routeP = x => 20 / 62 * Math.cos(x / 62) + 9 / 171 * Math.cos(x / 171 + .6);
export const surRoute = (x, u) => { const p = routeP(x), l = Math.hypot(1, p); return [x - p * u / l, routeZ(x) + u / l]; };
// Les côtes : milieu, hauteur, largeur, en mètres.
export const COTES = [[-98, 5.6, 32], [22, 4.6, 27], [122, 6.2, 31]];
// Les bosses en travers : milieu, hauteur, demi-longueur.
export const BOSSES = [[-150, .22, 1.8], [-131, .28, 1.9], [-62, .17, 1.5], [-58.6, .17, 1.5], [-55.2, .17, 1.5], [-51.8, .17, 1.5], [-48.4, .17, 1.5], [60, .28, 2], [66.5, .28, 2], [151, .2, 1.5], [154.4, .2, 1.5], [157.8, .2, 1.5], [161.2, .2, 1.5]];
// Les tremplins : début, longueur de la montée, hauteur, longueur de la retombée.
export const TREMPLINS = [[-20, 9, .76, 5]];
// La route penche par endroits : milieu, demi-longueur, pente en travers.
export const DEVERS = [[-82, 14, .1], [88, 15, -.11]];
// Ce qui traîne sur la route : objet, x, u, angle.
export const OBSTACLES = [["rocher", -113, 1.9, .4, .62], ["rocher", -106, -2.3, 2, .55], ["baril", -74, -1.2, .3], ["baril", -73.2, -2.1, 1.4], ["baril", -72.4, -1.5, 2.2], ["caisse", -38, 1, .2], ["caisse", -37.6, 1.6, .9], ["caisse", -37.8, 1.3, .5, 1, .41], ["caisse", -36.7, .7, 1.2], ["rocher", 6, -1.9, 1, .66], ["rocher", 34, 2.2, 3, .7], ["rocher", 43, -2, .5, .6], ["table", 76, 1.6, 1.2], ["tabouret", 75, 2.5, .2], ["tabouret", 77.3, .9, 1.1], ["baril", 100, 1.4, 0], ["baril", 101, 2.1, 1], ["caisse", 106, -1.5, .3], ["caisse", 106.5, -2.1, .8], ["caisse", 106.2, -1.8, .1, 1, .41], ["rocher", 136, 1.8, 2.2, .68], ["rocher", 144, -2.3, 1.2, .6], ["jarre", 169, 2.3, .2], ["jarre", 169.8, 2.7, .9]];
// Les étals du marché : x, u, angle par rapport à la route.
export const ETALS = [[MARCHE - 5.2, 8.4, .12], [MARCHE - .6, 9, 0], [MARCHE + 4, 8.6, -.12], [MARCHE + 2, -8.2, Math.PI - .1], [MARCHE - 3, -8.4, Math.PI + .08]];
// Les trois livraisons : pastèques chargées, secondes avant la fermeture du marché, pastèques à sauver, puis pour trois étoiles.
export const LIVRAISONS = [{ charge: 12, temps: 90, minimum: 6, or: 11 }, { charge: 24, temps: 64, minimum: 14, or: 23 }, { charge: 42, temps: 58, minimum: 24, or: 41 }];
const cloche = t => Math.abs(t) < 1 ? .5 + .5 * Math.cos(Math.PI * t) : 0, lisse = t => { t = Math.max(0, Math.min(1, t)); return t * t * (3 - 2 * t); };
// Ce que le trajet ajoute à la terre de la vallée. `large` : les côtes seules, pour déplacer les arbres et les pierres.
export function relief(x, z, large) {
  const p = routeP(x), u = (z - routeZ(x)) / Math.hypot(1, p), bord = 1 - lisse((Math.max(Math.abs(x), Math.abs(z)) - 190) / 32); let h = 0;
  for (const [m, a, l] of COTES) h += a * Math.exp(-(((x - m) / l) ** 2)); h *= 1 - lisse((Math.abs(u) - 26) / 70); if (large) return h * bord;
  const r = 1 - lisse((Math.abs(u) - 3.2) / 2.2); if (r > 0) { for (const [m, a, l] of BOSSES) h += r * a * cloche((x - m) / l / 1.3); for (const [d, l, a, f] of TREMPLINS) if (x > d && x < d + l + f) h += r * a * (x < d + l ? lisse((x - d) / l) : 1 - lisse((x - d - l) / f)); }
  for (const [m, l, k] of DEVERS) h += k * Math.max(-4, Math.min(4, u)) * cloche((x - m) / l) * (1 - lisse((Math.abs(u) - 5) / 6));
  return h * bord;
}
