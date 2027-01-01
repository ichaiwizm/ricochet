/* La foudre : le ciel s'assombrit et un nuage d'ouate arrive en grondant pendant une seconde, puis un éclair de carton s'en déplie d'un coup, touche le point le plus haut,
   fend la pièce et y met le feu, puis se replie.

   fleau(contexte) → { id, nom, touche, portee(force), lancer({p, force}), avancer(dt, t), arreter(), actif }
   Un clic bref fait tomber un éclair. Tenir en fait tomber une série, autour du point visé.
   Le nuage reste dans l'image du joueur : au-dessus d'un toit trop haut, il descend,
   et l'éclair mord sur la façade pour rester grand.
   Lumière : une montée et une descente douces, la ville redevient sombre avant le suivant, jamais moins de 0,5 s entre deux éclairs, même en cliquant vite. */
import * as THREE from 'three';
import { mergeGeometries, mergeVertices } from 'three/addons/utils/BufferGeometryUtils.js';
import { COULEURS, hasard } from '../socle/commun.js';
import { habiller, matiere, tranche } from '../style/matiere.js';

const HAUT = 18, ECART = 0.55, ANNONCE = 1, CHUTE = 0.11, TIENT = 0.5, REPLI = 0.2, FILE = 10, FLOCONS = 22, PLI = 0.5, COTE = 1.5, MENTON = 3.5;
const serre = (x, a, b) => { const k = Math.min(1, Math.max(0, (x - a) / (b - a))); return k * k * (3 - 2 * k); };

/** Contour d'un éclair : des biais qui descendent vers la gauche, reliés par des crans, de plus en plus étroits. */
function zigzag(r, { y0 = HAUT, large = 3.6, crans = 3, biais = 1.9 }) {
  const droite = [], gauche = []; let x = biais * 0.35, w = large, y = y0;
  for (let k = 0; k < crans; k++) {
    const bas = k === crans - 1 ? 0 : y - (y0 / crans) * r.entre(0.88, 1.12), w2 = w * r.entre(0.66, 0.76), xb = bas ? x - biais * r.entre(0.85, 1.15) : 0;
    droite.push([x + w / 2, y + (k ? 0.5 : 0)]); gauche.push([x - w / 2, y]);
    if (!bas) { droite.push([0.06, 0]); gauche.push([-0.06, 0]); } else { droite.push([xb + w / 2, bas + 0.5]); gauche.push([xb - w / 2, bas]); x = xb + w * r.entre(0.5, 0.65); y = bas; w = w2; }
  }
  return [...droite, ...gauche.reverse()];
}
/** Resserre un contour vers l'intérieur, de moins en moins vers la pointe : le cœur jaune, qui laisse voir le bord blanc partout. */
function rentrer(c, e) {
  const haut = Math.max(...c.map(p => p[1]));
  return c.map((p, i) => {
    const a = c[(i + c.length - 1) % c.length], b = c[(i + 1) % c.length], n = (u, v) => { const l = Math.hypot(v[0] - u[0], v[1] - u[1]) || 1; return [(v[1] - u[1]) / l, -(v[0] - u[0]) / l]; };
    const m = n(a, p), q = n(p, b), k = e * (0.06 + 0.94 * Math.min(1, p[1] / haut * 1.9)) / Math.max(0.35, 1 + m[0] * q[0] + m[1] * q[1]); return [p[0] + (m[0] + q[0]) * k, p[1] + (m[1] + q[1]) * k];
  });
}
function decouper(contour, epais, graine, pied = 0) {
  const g = new THREE.ExtrudeGeometry(new THREE.Shape(contour.map(p => new THREE.Vector2(...p))), { depth: epais, bevelEnabled: false }).translate(0, 0, -epais / 2);
  // Papier plié : chaque cran part en avant puis en arrière, et prend la lumière autrement que son voisin.
  const q = g.attributes.position; for (let i = 0; i < q.count; i++) q.setZ(i, q.getZ(i) + PLI * Math.abs(((q.getY(i) + pied) / HAUT * 3 % 2 + 2) % 2 - 1)); g.computeVertexNormals();
  return habiller(g, { forme: 'plaque', taille: [1, 1, epais], matiere: 'carton' }, { graine });
}
function flocon(r) {
  let g = new THREE.IcosahedronGeometry(1, 6); g.deleteAttribute('uv'); g.deleteAttribute('normal'); g = mergeVertices(g, 1e-4);
  const lobes = Array.from({ length: 12 }, () => [new THREE.Vector3(r() - 0.5, r() - 0.4, r() - 0.5).normalize(), r.entre(0.15, 0.5), r.entre(4, 12)]), v = new THREE.Vector3(), q = g.attributes.position, uv = [];
  for (let i = 0; i < q.count; i++) { v.fromBufferAttribute(q, i).normalize(); let k = 0.66; for (const [d, a, s] of lobes) k += a * Math.exp(s * (v.dot(d) - 1)); v.multiplyScalar(k); if (v.y < -0.35) v.y = -0.35 + (v.y + 0.35) * 0.4; q.setXYZ(i, v.x, v.y, v.z); uv.push(v.x * 2 + v.z * 1.3, v.y * 2 + v.z); }
  g.setAttribute('uv', new THREE.Float32BufferAttribute(uv, 2)); g.computeVertexNormals(); return g;
}
/** La matière du papier, avec une lueur réglable. */
function luisante(base, couleur) {
  const m = base.clone(); m.defines = { ...base.defines }; m.onBeforeCompile = base.onBeforeCompile; m.customProgramCacheKey = base.customProgramCacheKey;
  m.emissive = new THREE.Color(couleur); m.emissiveIntensity = 0; return m;
}

/** Ouate du nuage : des brins creusent la masse et dépassent au bord. Le grain vient de la position, sans dessin étiré. */
function bourre() {
  const m = new THREE.MeshStandardMaterial({ roughness: 1 });
  m.onBeforeCompile = s => {
    s.vertexShader = s.vertexShader.replace('#include <common>', '#include <common>\nvarying vec3 vLieu;').replace('#include <begin_vertex>', '#include <begin_vertex>\nvLieu = position + float(gl_InstanceID) * 3.7;');
    s.fragmentShader = s.fragmentShader.replace('#include <common>', `#include <common>
varying vec3 vLieu;
float grain3(vec3 p){ return fract(sin(dot(p, vec3(127.1,311.7,74.7)))*43758.5453); }
float bruit3(vec3 p){ vec3 i=floor(p), f=fract(p); f=f*f*(3.0-2.0*f);
 return mix(mix(mix(grain3(i),grain3(i+vec3(1,0,0)),f.x),mix(grain3(i+vec3(0,1,0)),grain3(i+vec3(1,1,0)),f.x),f.y),mix(mix(grain3(i+vec3(0,0,1)),grain3(i+vec3(1,0,1)),f.x),mix(grain3(i+vec3(0,1,1)),grain3(i+vec3(1,1,1)),f.x),f.y),f.z); }`)
      .replace('#include <metalnessmap_fragment>', `float creux = bruit3(vLieu * 3.4), brin = 1.0 - abs(2.0 * bruit3(vLieu * vec3(10.0, 17.0, 12.0) + creux * 4.0) - 1.0), fil = 1.0 - abs(2.0 * bruit3(vLieu * 31.0 + brin * 2.0) - 1.0);
float point = fract(52.9829189 * fract(dot(gl_FragCoord.xy, vec2(0.06711056, 0.00583715))));
if (dot(normalize(vNormal), normalize(vViewPosition)) * 1.9 < 0.1 + 0.5 * (1.0 - brin * fil) + 0.3 * point) discard;
diffuseColor.rgb *= 0.55 + 0.6 * creux + 0.45 * brin * fil;
#include <metalnessmap_fragment>`);
  };
  return m;
}

export function fleau(contexte) {
  const { scene, bus, camera } = contexte, r = hasard('foudre'), cibles = hasard('foudre, cibles'), V = () => new THREE.Vector3(), a = V(), b = V(), c = V(), M = new THREE.Matrix4(), q = new THREE.Quaternion();
  const jaune = luisante(matiere('carton', COULEURS.jaune), COULEURS.jaune), blanc = luisante(matiere('papier', COULEURS.blanc), COULEURS.blanc), chant = tranche('ondule');
  // L'éclair brille de lui-même : il prend peu la lampe, sinon le coup de lumière délave son jaune.
  jaune.color.multiplyScalar(0.16); jaune.emissive.b = 0; blanc.color.multiplyScalar(0.3);
  const eclairs = [0, 1, 2].map(i => {
    // Le cœur dépasse d'un pli entier : les deux feuilles ne se plient pas aux mêmes endroits, le blanc passerait devant.
    const o = new THREE.Group(), tronc = zigzag(r, { crans: 3, biais: i === 1 ? 1.7 : 2.1 }), dehors = [decouper(tronc, 0.5, i + 1)], dedans = [decouper(rentrer(tronc, 0.62), 1.1, i + 4).translate(0, 0, 0.35)];
    for (const [n, [h, x, sens, long]] of [[0.74, -1.1, -1, 7], [0.5, 1, 1, 7.5], [0.34, -0.7, -1, 5]].slice(0, i === 1 ? 2 : 3).entries()) {
      const c = zigzag(r, { y0: long, large: 1.7, crans: 2, biais: 1.1 });
      for (const [l, g] of [[dehors, decouper(c, 0.4, 7 + i + n, 3)], [dedans, decouper(rentrer(c, 0.36), 1, 10 + i + n, 3).translate(0, 0, 0.3)]]) l.push(g.translate(0, -long, -0.02).rotateZ(sens * 0.75).translate(x, HAUT * h, 0));
    }
    // La fusion met les morceaux bout à bout : les groupes faces et chants se refont par morceau.
    for (const [l, m] of [[dehors, blanc], [dedans, jaune]]) {
      const g = mergeGeometries(l, false); let n = 0;
      for (const k of l) { for (const u of k.groups) g.addGroup(n + u.start, u.count, u.materialIndex); n += k.attributes.position.count; }
      o.add(new THREE.Mesh(g, [m, m === blanc ? chant : m]));
    }
    o.visible = false; scene.add(o); return o;
  });
  const ouate = bourre();
  const nuage = new THREE.InstancedMesh(flocon(r), ouate, FLOCONS), sombres = [1.5, 1.85, 1.2].map(k => new THREE.Color(COULEURS.bitume).multiplyScalar(k));   // gris foncé sous la lumière basse de l’orage
  const masses = Array.from({ length: FLOCONS }, (_, i) => { const k = Math.sqrt(i / FLOCONS), an = i * 2.4; nuage.setColorAt(i, sombres[i % 3]); return { x: Math.cos(an) * k * 3.7, z: Math.sin(an) * k * 2.2, y: (1 - k) * 1.1 * r() + r.entre(-0.2, 0.3), t: r.entre(1, 1.8) * (1.2 - 0.5 * k), an: r() * 6.283, retard: k * 0.3 }; });
  nuage.frustumCulled = false; nuage.visible = false; nuage.castShadow = true; scene.add(nuage);
  // Toujours dans la scène : une lampe ajoutée en cours de jeu ferait refaire toutes les matières.
  const lampe = new THREE.PointLight(COULEURS.blanc, 0, 90, 0.7); scene.add(lampe);

  const file = [], centre = V(), pointe = V(), sommet = V(), bout = V(); let t = 0, prochain = 0, dernier = -9, present = 0, coup = null, tour = 0, rayon, disque, lueur = 0;
  const portee = (force = 0) => 2.5 + 7.5 * Math.max(0, force - 0.3) / 0.7;

  /** Le point le plus haut près de p : un disque descend du ciel, ce qu'il touche d'abord est le plus haut. */
  function plusHaut(p, sortie) {
    sortie.copy(p); const m = contexte.monde; if (!m?.w) return null;
    const R = m.RAPIER; rayon ??= new R.Ray({ x: 0, y: 0, z: 0 }, { x: 0, y: -1, z: 0 }); disque ??= new R.Cylinder(0.05, 2.2);
    Object.assign(rayon.origin, { x: p.x, y: 70, z: p.z }); const droit = m.w.castRay(rayon, 90, true), yd = droit ? 70 - droit.timeOfImpact : p.y; let prise = droit?.collider ?? null; sortie.y = yd;
    const h = m.w.castShape({ x: p.x, y: 70, z: p.z }, { x: 0, y: 0, z: 0, w: 1 }, { x: 0, y: -1, z: 0 }, disque, 0, 90, true), yh = h ? 70 - (h.time_of_impact ?? h.timeOfImpact) : -1;
    if (h && yh > yd + 0.6) { // le témoin est dans le repère de l'un des deux : on garde celui qui tombe sous le disque
      const w = [h.witness1, h.witness2].find(k => k && Math.hypot(k.x - p.x, k.z - p.z) < 2.3 && Math.abs(k.y - yh) < 0.4); if (w) { sortie.set(w.x, w.y, w.z); prise = h.collider; }
      else { const k = h.collider.translation(); a.set(k.x - p.x, 0, k.z - p.z).clampLength(0, 2); sortie.set(p.x + a.x, yh, p.z + a.z); prise = h.collider; }
    }
    return prise;
  }
  function lancer({ p, force = 0.3 }) {
    const n = 1 + Math.round(6 * Math.max(0, force - 0.3) / 0.7), l = portee(force);
    for (let i = 0; i < n && file.length < FILE; i++) { const an = cibles() * 6.283, d = i ? l * Math.sqrt(cibles.entre(0.15, 1)) : 0; const k = { p: new THREE.Vector3(p[0] + Math.cos(an) * d, p[1], p[2] + Math.sin(an) * d), nuage: V(), force }; plusHaut(k.p, b); placer(b, k.nuage); file.push(k); }
    if (!coup && !present && file.length) centre.copy(file[0].nuage);
    prochain = Math.max(prochain, t + (present > 0.9 ? 0.05 : ANNONCE), dernier + ECART); bus.dire('fleau', { id: 'foudre', phase: 'debut', p: [...p] });
  }
  /** Place du nuage au-dessus de `but`. S'il sort par le haut de l'image, il descend et glisse vers le milieu de la vue. */
  function placer(but, sortie) {
    const haut = Math.max(21, but.y + 15); sortie.set(but.x, haut, but.z); if (!camera) return sortie;
    const ecran = (y, x = but.x, z = but.z) => c.set(x, y, z).project(camera), e = ecran(but.y).clone();
    if (e.z > 1 || Math.abs(e.x) > 1 || Math.abs(e.y) > 1) return sortie;      // le point visé n'est pas à l'image
    if (ecran(haut + 3.3).y <= 0.99) return sortie;
    sortie.addScaledVector(c.setFromMatrixColumn(camera.matrixWorld, 0).setY(0).normalize(), e.x > 0 ? -COTE : COTE);
    let bas = but.y + 1.2, sup = haut; for (let i = 0; i < 12; i++) { const y = (bas + sup) / 2; if (ecran(y + 3.3, sortie.x, sortie.z).y > 0.99) sup = y; else bas = y; }
    sortie.y = bas; return sortie;
  }
  /** Où l'éclair s'arrête à l'œil : sur la façade, un peu sous le sommet, quand l'image laisse peu de place au-dessus. Les dégâts restent au sommet. */
  function finir(but, nuage, sortie) {
    sortie.copy(but); const m = contexte.monde; if (!camera || nuage.y > but.y + 9) return sortie;
    b.copy(but); b.y -= MENTON; c.copy(b).sub(camera.position); const loin = c.length(); c.divideScalar(loin);
    if (!m?.w) return sortie.copy(b).addScaledVector(c, -1.5);
    Object.assign(rayon.origin, { x: camera.position.x, y: camera.position.y, z: camera.position.z }); Object.assign(rayon.dir, { x: c.x, y: c.y, z: c.z });
    const h = m.w.castRay(rayon, loin + 4, true); Object.assign(rayon.dir, { x: 0, y: -1, z: 0 });
    return h && h.timeOfImpact > loin - 9 ? sortie.copy(camera.position).addScaledVector(c, h.timeOfImpact - 0.5) : sortie;
  }
  function tomber(k) {
    plusHaut(k.p, pointe); placer(pointe, k.nuage); finir(pointe, k.nuage, bout); centre.y = k.nuage.y; if (centre.distanceTo(k.nuage) > 6) centre.lerp(k.nuage, 0.5);
    sommet.copy(centre).lerp(pointe, 0.2).setY(centre.y + 0.5); if (camera) sommet.addScaledVector(c.copy(camera.position).sub(sommet).setY(0).normalize(), 2.4);
    coup = { t0: t, touche: false, force: k.force, o: eclairs[tour++ % 3], p: pointe.toArray() }; coup.o.visible = true; dernier = t; prochain = t + ECART * r.entre(1, 1.35);
    // La découpe se présente de face à la caméra, comme un décor de théâtre ; son épaisseur se voit dès qu'on tourne.
    b.copy(sommet).sub(bout).normalize(); c.copy(camera?.position ?? a.set(0, 11, 34)).sub(bout).addScaledVector(b, -c.dot(b)).normalize(); a.crossVectors(b, c);
    coup.o.quaternion.setFromRotationMatrix(M.makeBasis(a, b, c)); coup.long = sommet.distanceTo(bout); coup.o.position.copy(sommet);
  }
  function toucher() {
    coup.touche = true; const e = { p: coup.p, dir: [0, -1, 0], rayon: 1.5, energie: 14 + 10 * coup.force, source: 'foudre' };
    contexte.structure?.frapper?.(e); bus.dire('eclair', { p: coup.p }); bus.dire('impact', e); bus.dire('feu', { p: coup.p, rayon: 2.2, phase: 'debut', source: 'foudre' });
  }
  function avancer(dt, heure) {
    t = heure; const actif = file.length || coup;
    if (!actif && !present) return;
    present = Math.min(1, Math.max(0, present + (actif || t < dernier + 1.6 ? dt / 0.8 : -dt / 1.1)));
    if (file.length) { if (!coup || t > coup.t0 + CHUTE + TIENT - REPLI) centre.lerp(file[0].nuage, Math.min(1, dt * 8)); if (!coup && t >= prochain) tomber(file.shift()); }
    let but = 0;
    if (coup) {
      const s = t - coup.t0, o = coup.o, ouvre = s < CHUTE ? (s / CHUTE) ** 2 : s < CHUTE + TIENT - REPLI ? 1 + 0.05 * Math.exp(-14 * (s - CHUTE)) * Math.sin(60 * (s - CHUTE)) : 1 - serre(s, CHUTE + TIENT - REPLI, CHUTE + TIENT);
      const k = coup.long / HAUT; o.scale.set(Math.min(1.25, Math.max(0.7, k)) * (1.25 - 0.25 * ouvre), Math.max(0.02, ouvre) * k, 1); o.position.copy(sommet).addScaledVector(b.set(0, 1, 0).applyQuaternion(o.quaternion), -coup.long * ouvre);
      but = serre(s, CHUTE * 0.3, CHUTE + 0.06) * (1 - serre(s, CHUTE + 0.12, CHUTE + 0.42));
      if (!coup.touche && s >= CHUTE) toucher();
      if (s >= CHUTE + TIENT) { o.visible = false; coup = null; if (!file.length) bus.dire('fleau', { id: 'foudre', phase: 'fin', p: pointe.toArray() }); }
    }
    lueur += (but - lueur) * Math.min(1, dt * 22);                                        // jamais de saut, même si une série s'arrête net
    // Devant la façade et sous le sommet : elle éclaire la tour de face et touche ses voisines.
    lampe.intensity = 22 * lueur; lampe.position.copy(pointe).setY(Math.max(6, pointe.y - 7)).addScaledVector(c.copy(camera?.position ?? sommet).sub(pointe).setY(0).normalize(), 14);
    jaune.emissiveIntensity = 0.75 + 0.15 * lueur; blanc.emissiveIntensity = 0.7 + 0.2 * lueur;
    nuage.visible = present > 0; masses.forEach((m, i) => { const k = serre(present, m.retard, m.retard + 0.6) * m.t; q.setFromAxisAngle(a.set(0, 1, 0), m.an); nuage.setMatrixAt(i, M.compose(b.set(centre.x + m.x, centre.y + 1.2 + m.y + 0.12 * Math.sin(t * 1.3 + m.an), centre.z + m.z), q, c.set(k * 1.25, k * 0.85, k))); }); nuage.instanceMatrix.needsUpdate = true;
  }
  /** Oublie la série. L'éclair en cours finit son geste. */
  function arreter() { file.length = 0; }
  bus.sur('remise', () => { arreter(); if (coup) coup.o.visible = false; coup = null; present = lueur = lampe.intensity = 0; nuage.visible = false; });
  return { id: 'foudre', nom: 'Foudre', touche: '4', portee, lancer, avancer, arreter, get actif() { return !!(file.length || coup); } };
}
