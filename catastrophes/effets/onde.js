/* L'onde de choc : un pli qui court dans le papier du sol.
   Une crête à pans droits, comme une feuille qu'on pousse, avec son côté au soleil et son côté à l'ombre. Elle ne peint
   aucune couleur à elle : elle éclaircit ou assombrit le sol qu'elle soulève, donc elle convient à toute rue.
   Un appel de dessin, six plis au plus. effets(contexte) → { avancer(dt,t), vider(), objet } */
import * as THREE from 'three';
import { hasard } from '../socle/commun.js';
import { relief } from './relief.js';

const PLIS = 6, PANS = 56, PROFIL = [[-1, 0], [-0.42, 0.34], [-0.06, 1], [0.05, 0.93], [0.5, 0.12], [1, 0]], L = PROFIL.length;

export function effets(contexte) {
  const { scene, bus, ville } = contexte, sol = relief(ville), r = hasard('plis du sol');
  // Pans non soudés : chaque facette garde son ombre franche.
  const faces = PLIS * PANS * (L - 1), P = new THREE.BufferAttribute(new Float32Array(faces * 18), 3).setUsage(THREE.DynamicDrawUsage), T = new THREE.BufferAttribute(new Float32Array(faces * 6), 1).setUsage(THREE.DynamicDrawUsage), g = new THREE.BufferGeometry();
  g.setAttribute('position', P); g.setAttribute('force', T); g.setDrawRange(0, 0);
  const u = { uSoleil: { value: new THREE.Vector3(-0.45, 0.76, 0.45) } };
  const m = new THREE.ShaderMaterial({ uniforms: u, transparent: true, depthWrite: false, side: THREE.DoubleSide, polygonOffset: true, polygonOffsetFactor: -2, polygonOffsetUnits: -2,
    vertexShader: 'attribute float force; varying float vF; varying vec3 vP; void main() { vF = force; vP = position; gl_Position = projectionMatrix * viewMatrix * vec4(position, 1.0); }',
    fragmentShader: `uniform vec3 uSoleil; varying float vF; varying vec3 vP;
void main() { vec3 n = normalize(cross(dFdx(vP), dFdy(vP))); if (n.y < 0.0) n = -n;
  float ecart = (max(dot(n, uSoleil), 0.0) - max(uSoleil.y, 0.0)) * 1.5;            // par rapport au sol plat
  float a = clamp(abs(ecart) * vF, 0.0, 0.62); if (a < 0.01) discard;
  gl_FragColor = vec4(ecart > 0.0 ? vec3(1.0, 0.97, 0.9) : vec3(0.13, 0.11, 0.16), ecart > 0.0 ? a * 0.8 : a); }` });
  const objet = new THREE.Mesh(g, m); objet.name = 'pli du sol'; objet.frustumCulled = false; objet.renderOrder = 2; objet.visible = false; scene.add(objet);
  const O = Array.from({ length: PLIS }, () => ({ age: 9, vie: 1, x: 0, z: 0, portee: 0, haut: 0, large: 0, depart: 0, ecarts: new Float32Array(PANS), hauts: new Float32Array(PANS) }));
  const H = new Float32Array(PANS * L * 3), K = new Float32Array(PANS);

  function partir(p, portee, haut, depart = 0.5) {
    const y = sol(p[0], p[2]); if (p[1] - y > portee * 0.45) return;   // un coup loin au-dessus du sol ne le plisse pas
    let o = O[0]; for (const b of O) if (b.age / b.vie > o.age / o.vie) o = b;
    o.age = 0; o.x = p[0]; o.z = p[2]; o.portee = portee; o.haut = haut; o.large = 0.5 + haut * 2.2; o.depart = depart; o.vie = 0.35 + portee * 0.05;
    let e = 0; for (let i = 0; i < PANS; i++) { e = e * 0.5 + r.entre(-0.5, 0.5); o.ecarts[i] = e * 0.11; o.hauts[i] = r.entre(0.45, 1.15); }
  }
  let repit = 0;
  const quitter = [
    bus.sur('impact', ({ p, energie = 10 }) => { if (energie >= 4) partir(p, 3 + Math.sqrt(energie) * 2, 0.1 + Math.sqrt(energie) * 0.055); }),
    // Le sol plie quand une masse le frappe vraiment, pas quand l'effondrement s'annonce.
    bus.sur('chute', ({ p, masse = 1, vitesse = 0, energie }) => {
      const e = energie ?? 0.5 * masse * (Array.isArray(vitesse) ? vitesse.reduce((s, x) => s + x * x, 0) : vitesse * vitesse); if (e < 900 || repit > 0) return;
      repit = 0.35; const k = Math.cbrt(e); partir(p, Math.min(22, 2 + k * 0.5), Math.min(0.6, 0.08 + k * 0.014));
    }),
    bus.sur('remise', () => vider()),
  ];
  let soleil = null, cherche = 0; const V = new THREE.Vector3();
  function avancer(dt) {
    repit -= dt; let n = 0, k = 0; const a = P.array, t = T.array;
    for (const o of O) {
      if (o.age >= o.vie) continue;
      o.age += dt; const c = Math.min(1, o.age / o.vie), rayon = o.depart + (o.portee - o.depart) * (1 - (1 - c) ** 1.7), f = (1 - c) ** 0.8 * Math.min(1, c * 10), haut = o.haut * f, large = o.large * (0.7 + 0.6 * c);
      for (let i = 0; i < PANS; i++) {
        const w = i / PANS * Math.PI * 2, x = Math.cos(w), z = Math.sin(w), R = rayon * (1 + o.ecarts[i]), y = sol(o.x + x * R, o.z + z * R) + 0.03; K[i] = o.hauts[i];
        for (let j = 0; j < L; j++) { const q = (i * L + j) * 3, d = Math.max(0.05, R + PROFIL[j][0] * large); H[q] = o.x + x * d; H[q + 1] = y + PROFIL[j][1] * haut * K[i]; H[q + 2] = o.z + z * d; }
      }
      for (let i = 0; i < PANS; i++) { const i2 = (i + 1) % PANS; for (let j = 0; j < L - 1; j++) { k = pose(a, t, k, i, j, f); k = pose(a, t, k, i2, j, f); k = pose(a, t, k, i2, j + 1, f); k = pose(a, t, k, i, j, f); k = pose(a, t, k, i2, j + 1, f); k = pose(a, t, k, i, j + 1, f); } }
      n++;
    }
    objet.visible = n > 0; g.setDrawRange(0, k); if (!n) return;
    P.clearUpdateRanges(); P.addUpdateRange(0, k * 3); P.needsUpdate = true; T.clearUpdateRanges(); T.addUpdateRange(0, k); T.needsUpdate = true;
    if ((cherche -= dt) <= 0 || (soleil && !soleil.parent)) { cherche = 3; soleil = null; scene.traverse(x => { if (x.isDirectionalLight && (!soleil || x.intensity > soleil.intensity)) soleil = x; }); }
    if (soleil) { soleil.updateMatrixWorld(); u.uSoleil.value.setFromMatrixPosition(soleil.matrixWorld).sub(V.setFromMatrixPosition(soleil.target.matrixWorld)).normalize(); }
  }
  function pose(a, t, k, i, j, f) { const q = (i * L + j) * 3; a[k * 3] = H[q]; a[k * 3 + 1] = H[q + 1]; a[k * 3 + 2] = H[q + 2]; t[k] = f > 0.25 ? 1 : f * 4; return k + 1; }
  function vider() { for (const o of O) o.age = 9; g.setDrawRange(0, 0); objet.visible = false; }
  return { avancer, vider, objet, liberer() { quitter.forEach(f => f()); scene.remove(objet); g.dispose(); m.dispose(); } };
}
