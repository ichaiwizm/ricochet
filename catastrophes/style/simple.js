/* Dessin provisoire d'un Plan, pour le banc seulement. Le vrai dessin est dans style/assemblage.js. */
import * as THREE from 'three';
export function dessinerSimple(plan) {
  const g = new THREE.Group();
  for (const q of plan.pieces) {
    let f;
    if (q.forme === 'tube') f = new THREE.CylinderGeometry(q.taille[0] / 2, q.taille[0] / 2, q.taille[1], 20);
    else if (q.forme === 'plaque' && (q.contour || q.trous?.length)) {
      const [l, h, e] = q.taille, s = new THREE.Shape((q.contour ?? [[-l / 2, -h / 2], [l / 2, -h / 2], [l / 2, h / 2], [-l / 2, h / 2]]).map(p => new THREE.Vector2(...p)));
      for (const t of q.trous ?? []) s.holes.push(new THREE.Path(t.map(p => new THREE.Vector2(...p))));
      f = new THREE.ExtrudeGeometry(s, { depth: e, bevelEnabled: false }).translate(0, 0, -e / 2);
    } else f = new THREE.BoxGeometry(...q.taille);
    const m = new THREE.Mesh(f, new THREE.MeshStandardMaterial({ color: q.couleur, roughness: 0.95 }));
    m.position.fromArray(q.p); if (q.q) m.quaternion.fromArray(q.q);
    m.castShadow = m.receiveShadow = true; g.add(m);
  }
  return g;
}
