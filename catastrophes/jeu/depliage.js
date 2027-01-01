/* La ville se redéplie comme un livre en relief : chaque immeuble part à plat sur sa base et se dresse, du plus près du joueur au plus loin.
   Ne bouge que le dessin ; la physique garde les immeubles intacts à leur place. */
import * as THREE from 'three';
const DUREE = 0.75, VAGUE = 0.9;
/** Ressort de carton : dépasse un peu, puis se pose. */
const dresse = t => t >= 1 ? 1 : 1 - Math.exp(-6.2 * t) * Math.cos(9.4 * t) * (1 - t);

export function depliage(assemblage) {
  let villes = [], t = 0, actif = false, fini = null;
  const q0 = new THREE.Quaternion(), q = new THREE.Quaternion(), v = new THREE.Vector3(), plat = new THREE.Quaternion(), P = [0, 0, 0], Q = [0, 0, 0, 1];
  function poser(b, k) {
    const { plan, pose, poignee } = b; q0.fromArray(pose.q ?? [0, 0, 0, 1]);
    for (let i = 0; i < plan.pieces.length; i++) {
      const s = plan.pieces[i], angle = b.angles[i] * (1 - k);
      v.fromArray(s.p); v.y *= k; v.applyQuaternion(q0); P[0] = v.x + pose.p[0]; P[1] = v.y + pose.p[1] + 0.02 * (1 - k) * (i % 9); P[2] = v.z + pose.p[2];
      q.fromArray(s.q ?? [0, 0, 0, 1]); if (angle) q.multiply(plat.set(Math.sin(angle / 2), 0, 0, Math.cos(angle / 2))); q.premultiply(q0); Q[0] = q.x; Q[1] = q.y; Q[2] = q.z; Q[3] = q.w; assemblage.bouger(poignee, s.id, P, Q);
    }
  }
  return {
    /** liste : [{ plan, pose: {p, q}, poignee }] · depuis : d'où part la vague · ensuite() est appelé quand tout est debout. */
    lancer(liste, { depuis = [0, 0, 34], ensuite } = {}) {
      const loin = Math.max(1, ...liste.map(b => Math.hypot(b.pose.p[0] - depuis[0], b.pose.p[2] - depuis[2]))), n = new THREE.Vector3(), u = new THREE.Quaternion();
      villes = liste.map(b => ({ ...b, retard: Math.hypot(b.pose.p[0] - depuis[0], b.pose.p[2] - depuis[2]) / loin * VAGUE, debout: false,
        angles: b.plan.pieces.map(s => { if (s.forme !== 'plaque') return 0; n.set(0, 0, 1).applyQuaternion(u.fromArray(s.q ?? [0, 0, 0, 1])); return Math.abs(n.y) > 0.7 ? 0 : -Math.PI / 2; }) }));
      t = 0; actif = true; fini = ensuite; for (const b of villes) poser(b, 0);
    },
    avancer(dt) { if (!actif) return; t += Math.min(dt, 0.05); let reste = 0; for (const b of villes) { if (b.debout) continue; const k = (t - b.retard) / DUREE; if (k > 0) poser(b, dresse(k)); if (k >= 1) b.debout = true; else reste++; } if (!reste) { actif = false; villes = []; fini?.(); } },
    get actif() { return actif; },
  };
}
