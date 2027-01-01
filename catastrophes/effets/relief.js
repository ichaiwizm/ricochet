/* La hauteur du sol, retenue par mètre carré à mesure qu'on la demande : ce qui vole la relit des centaines de fois par image,
   et la ville met vingt microsecondes à la recalculer. relief(ville) → f(x, z) ; la même grille pour tous les effets. */
const COTE = 200, M = COTE / 2, gardes = new WeakMap();
export function relief(ville) {
  if (!ville?.hauteur) return () => 0;
  let f = gardes.get(ville);
  if (!f) {
    const H = new Float32Array(COTE * COTE).fill(NaN), lire = (i, j) => { const k = j * COTE + i, h = H[k]; return h === h ? h : (H[k] = ville.hauteur(i - M, j - M)); };
    gardes.set(ville, f = (x, z) => {
      const a = Math.min(COTE - 1.001, Math.max(0, x + M)), b = Math.min(COTE - 1.001, Math.max(0, z + M)), i = a | 0, j = b | 0, u = a - i, v = b - j;
      const g = lire(i, j), d = lire(i, j + 1); return (g + (lire(i + 1, j) - g) * u) * (1 - v) + (d + (lire(i + 1, j + 1) - d) * u) * v;
    });
  }
  return f;
}
