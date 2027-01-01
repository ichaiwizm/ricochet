/* Quand cent morceaux tombent : la ville est découpée en zones. Dans chacune, le plus fort de chaque instant s'entend pour lui-même,
   tout le reste nourrit un fond de miettes qui enfle et retombe. Après un gros tas, quelques morceaux se calent encore, de plus en plus rares. */
import { nappe } from './nappe.js';
const ZONES = 6, LARGE = 13, BATTEMENT = 1 / 30, GENRES = ['chute', 'rupture', 'lien'];
export const force = e => Math.min(1.35, 0.9 * Math.pow(Math.max(0, e) / 600, 0.33));   // énergie d'un choc (joules) → volume

export function foule(table, mat, brefs) {
  const { r } = mat, zones = [];
  for (let i = 0; i < ZONES; i++) {
    const z = { p: [0, 0, 0], actif: 0, somme: 0, tas: 0, fort: 0, foule: 0, attend: 0, parts: [1, 0, 0], papier: 0, max: GENRES.map(() => ({ e: 0, p: [0, 0, 0], papier: false, x: 0 })), fond: null };
    z.fond = nappe(table, mat, { monte: 0.04, tombe: 0.4, salle: 0.3, couches: [{ f: 'carton-moyen', grain: [0.06, 0.2], recouvre: 2.4, allure: [0.75, 1.3], sec: true }, { f: 'froisse', grain: [0.05, 0.16], recouvre: 1.6, allure: [0.7, 1.15], sec: true, gain: 0.75 }] });
    z.fond.choisir = c => c === z.fond.couches[0] ? (r() < z.parts[1] ? 'dechire-carton' : r() < z.papier ? 'tombe-papier' : r() < 0.25 ? 'carton-gros' : 'carton-moyen') : r() < 0.3 ? 'tombe-papier' : 'froisse';
    zones.push(z);
  }
  let horloge = 0, budget = 0;
  const loin = (z, p) => Math.hypot(z.p[0] - p[0], (z.p[1] - p[1]) * 0.6, z.p[2] - p[2]);
  function zone(p) {
    let pres = null, d = LARGE, calme = zones[0];
    for (const z of zones) { const l = loin(z, p); if (z.actif > 0 && l < d) { pres = z; d = l; } if (z.actif < calme.actif) calme = z; }
    if (pres) return pres; if (calme.actif > 1.2) { pres = zones[0]; for (const z of zones) if (loin(z, p) < loin(pres, p)) pres = z; return pres; }
    for (let k = 0; k < 3; k++) calme.p[k] = p[k]; calme.somme = calme.tas = 0; calme.fond.niveau *= 0.3; return calme;
  }
  /** genre : 0 chute, 1 rupture, 2 lien. e en joules (ou ce qui en tient lieu), x : détail propre au genre. */
  function recevoir(genre, p, e, papier, x = 0) {
    const z = zone(p), m = z.max[genre], k = Math.min(0.25, e / (z.somme + e + 50)); z.actif = 2.5; z.somme += e; if (genre !== 2) z.tas += e;
    for (let i = 0; i < 3; i++) { z.p[i] += (p[i] - z.p[i]) * k; z.parts[i] += ((i === genre) - z.parts[i]) * 0.08; } z.papier += ((papier ? 1 : 0) - z.papier) * 0.08;
    if (e > m.e) { m.e = e; m.papier = papier; m.x = x; m.p[0] = p[0]; m.p[1] = p[1]; m.p[2] = p[2]; }
  }
  function battre(baisse) {
    budget = Math.min(7, budget + 1.1);
    for (const z of zones) {
      if (z.actif <= 0) continue; z.actif -= BATTEMENT; z.attend -= BATTEMENT; let reste = z.somme;
      if (z.attend <= 0) for (let g = 0; g < 3; g++) { const m = z.max[g]; if (m.e > 0 && budget >= 1 && m.e > 0.12 * z.fort) { brefs[GENRES[g]](m, r() * 0.028, baisse); reste -= m.e; budget--; z.attend = r.entre(0.03, 0.085); z.fort = Math.max(z.fort, m.e); m.e = 0; } }
      z.fort = z.fort * 0.86;                                                         // un petit choc derrière un gros passe dans le fond
      z.foule = z.foule * 0.9 + Math.max(0, reste) * 0.25; z.fond.cible = z.foule > 2 ? 0.34 * force(z.foule) * baisse : 0; z.fond.regler(0, { vif: 0.6 + Math.min(1.6, z.foule / 1500), allure: 1.12 - 0.3 * Math.min(1, z.foule / 4000) });
      for (let k = 0; k < 3; k++) z.fond.p[k] = z.p[k]; z.somme = 0; for (const m of z.max) m.e *= 0.5;
      if (z.tas > 400) { z.actif = Math.max(z.actif, 0.5); const calme = Math.exp(-z.foule / 300); if (r() < 0.16 * calme * Math.min(1, z.tas / 6000)) brefs.calage(z.p, Math.min(1, z.tas / 12000)); } z.tas *= 0.988;   // le tas se cale deux secondes environ
    }
  }
  return {
    recevoir, zones,
    avancer(dt, baisse) { horloge += dt; for (let n = 0; horloge >= BATTEMENT && n < 3; n++) { horloge -= BATTEMENT; battre(baisse); } if (horloge > 0.2) horloge = 0; for (const z of zones) { if (z.actif <= 0) z.fond.cible = 0; z.fond.avancer(dt); } },
    vider() { for (const z of zones) { z.actif = z.somme = z.tas = z.foule = z.fort = 0; for (const m of z.max) m.e = 0; z.fond.taire(); } },
  };
}
