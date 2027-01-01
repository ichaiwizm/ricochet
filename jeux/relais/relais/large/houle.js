// Mer en repère Y haut, temps absolu de la scène en secondes.
// Une onde est définie par son cap horizontal, sa période, son amplitude et sa phase.
export const NIVEAU = -9;
export const ABRI = Object.freeze({ bord: 13, large: 30, minimum: .24 });
export const PHARE = Object.freeze({ x: -48, z: 54 });
export const DIGUE = Object.freeze({ x: PHARE.x + .9, z: PHARE.z + .7, rayonX: 10.1, rayonZ: 5.2 });
export const OISEAUX = Object.freeze([
  Object.freeze({ x: -30, y: 6, z: 9 }),
  Object.freeze({ x: -48, y: 4, z: 54 }),
]);

const periode = (x, z, duree, a, phase) => {
  const w = 2 * Math.PI / duree, k = w * w / 9.81, f = k / Math.hypot(x, z);
  return Object.freeze({ x: x * f, z: z * f, w, a, phase });
};
export const HOULE = Object.freeze([
  periode(0.60, 0.80, 3.05, 0.130, 0),
  periode(0.94, 0.34, 1.91, 0.067, 0.83),
  periode(0.23, 0.98, 1.31, 0.028, 3.52),
]);

export function phaseHoule(x, z, t, onde = HOULE[0]) {
  return onde.x * x + onde.z * z - t * onde.w + onde.phase;
}

export function abri(x, z) {
  const q = Math.max(0, Math.min(1, (-x - ABRI.bord) / (ABRI.large - ABRI.bord)));
  return ABRI.minimum + (1 - ABRI.minimum) * q * q * (3 - 2 * q);
}

export function niveau(x, z, t) {
  let h = 0;
  for (const onde of HOULE) h += onde.a * Math.sin(phaseHoule(x, z, t, onde));
  return NIVEAU + abri(x, z) * h;
}
