import * as THREE from 'three';
import { graine, Peinture, SOLEIL, tour } from './atelier.js';

function voute(scene) {
  const ciel = new THREE.Mesh(new THREE.SphereGeometry(462, 48, 24), new THREE.ShaderMaterial({
    side: THREE.BackSide,
    depthWrite: false,
    fog: false,
    uniforms: { soir:{value:0}, soleil: { value: SOLEIL } },
    vertexShader: `
      varying vec3 direction;
      void main() {
        direction = position;
        gl_Position = projectionMatrix * modelViewMatrix * vec4(position, 1.);
      }
    `,
    fragmentShader: `
      varying vec3 direction;
      uniform vec3 soleil;
      uniform float soir;
      void main() {
        vec3 d = normalize(direction);
        float h = max(0., d.y);
        float est = dot(d.xz, normalize(soleil.xz));
        float jour = pow(max(0., est), 6.);
        float rayon = max(0., dot(d, soleil));
        vec3 bord = mix(vec3(.48,.746,1.), vec3(.96,.805,.685), jour);
        vec3 air = mix(vec3(.043,.313,.95), vec3(.036,.16,.532), smoothstep(.2, 1., h));
        vec3 col = mix(bord, air, 1. - exp(-10.25 * h));
        col += jour * exp(-32. * (h-.24)*(h-.24)) * vec3(.33,.19,.075);
        col += vec3(1.,.75,.41) * (.44*pow(rayon, 12.) + 1.4*pow(rayon, 255.));
        col += vec3(1.,.94,.74) * smoothstep(.99982, .99996, rayon);
        vec3 crepuscule=mix(vec3(1.,.345,.166),vec3(.039,.032,.21),smoothstep(.0,.32,h));
        crepuscule+=vec3(.66,.27,.11)*pow(max(0.,dot(d,normalize(vec3(-.72,.107,.69)))),51.);
        col=mix(col,crepuscule,soir);
        gl_FragColor = vec4(col, 1.);
        #include <colorspace_fragment>
      }
    `,
  }));
  ciel.name = 'Ciel du large';
  ciel.renderOrder = 90;
  ciel.frustumCulled = false;
  scene.add(ciel);
  return ciel;
}

// Autour de chaque base aplatie, des lobes irréguliers se chevauchent.
// Leurs pieds ont la même ombre froide. Seuls les sommets accrochent l’ocre.
function cumulus(g, r, angle, distance, base, taille) {
  const dir = new THREE.Vector3(Math.sin(angle), 0, Math.cos(angle));
  const axe = new THREE.Vector3(dir.z, 0, -dir.x);
  const sol = dir.clone().multiplyScalar(distance);
  const fond = new THREE.Color(0xa5bcf1), coeur = new THREE.Color(0xe4d8ec);
  const rose = new THREE.Color(0xffd0ac), or = new THREE.Color(0xfff3d9);
  const eclat = new THREE.Vector3(SOLEIL.x, .6, SOLEIL.z).normalize();
  const teinte = (n, h, pli) => {
    const t = THREE.MathUtils.clamp(.12 + .48 * n.dot(eclat) + .58 * h + pli, 0, 1);
    return fond.clone().lerp(coeur, Math.min(1, t * 1.95))
      .lerp(rose, THREE.MathUtils.smoothstep(t, .44, .75))
      .lerp(or, THREE.MathUtils.smoothstep(t, .7, 1));
  };

  function lobe(dx, dz, largeur, hauteur, ventre) {
    const courant = sol.clone().addScaledVector(axe, dx * taille).addScaledVector(dir, dz * taille);
    const geo = new THREE.IcosahedronGeometry(1, hauteur > 4 ? 2 : 1);
    const v = geo.getAttribute('position');
    const facteur = .48 + r() * .28, inflexion = r() * tour;
    const points = [], normales = [], h = [];
    for (let i = 0; i < v.count; i++) {
      const n = new THREE.Vector3().fromBufferAttribute(v, i);
      const q = 1 + .18 * Math.sin(6*n.x + inflexion) * Math.sin(4*n.z - 5*n.y);
      const p = courant.clone().addScaledVector(axe, n.x * q * largeur * taille)
        .addScaledVector(dir, n.z * q * largeur * taille * facteur);
      const y = ventre + n.y * q * (n.y > 0 ? hauteur : .17 * hauteur);
      p.y = base + taille * y;
      const normale = axe.clone().multiplyScalar(n.x).addScaledVector(dir, n.z);
      normale.y = n.y;
      points.push(p);
      normales.push(normale);
      h.push(y / 11);
    }
    for (let i = 0; i < v.count; i += 3) {
      const pli = .07 * (r() - .5);
      for (let j = i; j < i+3; j++) g.sommet(points[j], teinte(normales[j], h[j], pli));
    }
    geo.dispose();
  }

  lobe(0, 1, 27, 2.2, .33);
  for (const [x, l, y] of [[-18,8,4], [-11,9,7], [-4,11,11], [4,8,6],
                            [11,7,5], [17,6,3], [23,5,1.9], [29,4,.78]]) {
    lobe(x, r()*4, l*(.8 + r()*.38), y*(.72 + r()*.61), .7);
  }
  // Des bourgeons sur le haut du nuage rompent le contour des grands lobes.
  for (const [x, y, d] of [[-12,5,3],[-7,8,2],[-3,9,3],[2,6,3],[8,4,2],[14,2,2]])
    lobe(x, -3, d*1.35, d, y);
  for (let j = 0; j < 11; j++) {
    const x = r() * 45 - 22;
    lobe(x, -2 - r()*2, 2+r()*4, (.75+r()*2)*(1 - .025*Math.abs(x)), .2 + r());
  }
}

function nuages(scene) {
  const g = new Peinture(), r = graine(2007);
  for (const [angle, distance, hauteur, taille] of [
    [-24, 292, 54, 1.16], [-41, 291, 46, .74], [-51, 267, 59, .51],
    [-12, 309, 54, .58], [14, 282, 89, .78], [47, 272, 60, 1.9],
    [75, 265, 55, 1.31], [117, 254, 67, 1.13], [126, 263, 65, .61],
    [164, 254, 57, 1.82], [179, 245, 60, .75], [-144, 275, 84, 1.68],
    [-116, 257, 46, 1.24], [-108, 259, 46, .55], [-76, 254, 40, .9],
  ]) cumulus(g, r, angle*Math.PI/180, distance, hauteur, taille);
  return g.finir(scene, 'Bancs de cumulus');
}

export function ouvrirLeCiel(scene) {
  const dome = voute(scene), bancs = nuages(scene);
  return (t, camera, soir) => {
    dome.material.uniforms.soir.value=soir;
    bancs.material.color.setHex(soir ? 0xffaa94 : 0xffffff);
    dome.position.copy(camera.position);
    bancs.position.set(13*Math.sin(.014*t), .32*Math.sin(.092*t), 22*Math.sin(.016*t));
  };
}
