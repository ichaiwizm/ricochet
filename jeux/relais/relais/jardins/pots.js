import * as THREE from 'three';
import { grain, tour, V } from './volume.js';

const argiles = [0xc9653b, 0xd17547, 0xd9673f, 0xc85937, 0xe1804a];
const paillis = [0x9f6744, 0xb77c55, 0x794736, 0x704734, 0xc48e61, 0x714037];

// Le creux du rebord et le dessous du col restent plus sombres que la lèvre.
// Les cotes suivent les profils de Sculta, avant étirement de la jardinière.
function engobe(coupe, h, r) {
  if (coupe) {
    if (r <= 265 && h <= 248) return 0.58;
    if (h === 254) return 1.37;
    if (h === 208 || h === 35) return 0.6;
    if (h === 219 || h === 249) return 1.1;
    return h < 45 ? 0.78 : 1;
  }
  if (h < 43) return h < 27 ? 0.56 : 0.78;
  if (h <= 704 && r < 245) return 0.48;
  if (h === 713 || h === 711) return 1.33;
  if (h === 645 || h === 622 || h === 650) return 0.68;
  if (h === 663 || h === 701) return 1.09;
  return 0.84 + Math.min(h/360, 1) * 0.16;
}

function terre(jardin, centre, rx, rz, tirer) {
  const origine = jardin.point(centre, 0x523023);
  const n = 16;
  for (let k = 1; k <= 2; k++) {
    for (let i = 0; i < n; i++) {
      const a = i * tour / n;
      const p = new V(centre.x + rx*k*0.5*Math.cos(a),
        centre.y + (k === 1 ? tirer(-0.006, 0.007) : -0.008),
        centre.z - rz*k*0.5*Math.sin(a));
      jardin.point(p, k === 1 ? 0x71452f : 0x422a27, tirer(0.82, 1.18));
      if (k === 1) jardin.indices.push(origine, origine+1+i, origine+1+(i+1)%n);
    }
  }
  jardin.bande(origine+1+n, origine+1, n);
  for (let i = 0; i < 21; i++) {
    const a = tirer(0, tour), r = tirer(0.27, 0.86);
    const p = centre.clone().add(new V(Math.cos(a)*rx*r, -0.003, Math.sin(a)*rz*r));
    const largeur = tirer(0.008, 0.021);
    grain(jardin, p, largeur, largeur*0.61, largeur*0.8, paillis[Math.floor(tirer(0, paillis.length))], 0, 4);
  }
}

// Les coordonnées du pied et la forme commandent aussi la collision et
// l'assombrissement de contact, sans dépendance aux triangles du rendu.
export function pot(jardin, ancrages, pied, taille, coupe, tirer) {
  const peinture = argiles[Math.floor(tirer(0, argiles.length))];
  const sx = taille * 0.001, sz = sx * (coupe ? 1.82 : 1);
  const rayon = coupe ? 301 : 391;
  const phase = tirer(0, tour);
  const rotation = coupe ? 0 : phase;
  const c = Math.cos(rotation), s = Math.sin(rotation);
  jardin.piece(coupe ? 'coupe' : 'jarre', (x, y, z) => {
    const r = Math.hypot(x, z);
    const nuage = 1 + 0.045*Math.sin(x*0.009 + z*0.008 + y*0.006 + phase);
    const q = new V(pied.x + (x*c-z*s)*sx, pied.y + y*sx, pied.z + (x*s+z*c)*sz);
    const lustre = y >= (coupe ? 219 : 663) ? 0.59 : 0.85;
    jardin.point(q, peinture, nuage*engobe(coupe, y, r), 0, 0, 0, lustre);
  });
  ancrages.ajouter(pied, rayon*sx, rayon*sz);
  // L'anneau de terre entre légèrement dans la paroi, y compris au milieu
  // d'une facette lorsque les sommets du pot et de la terre sont décalés.
  const ouverture = coupe ? 272 : 247;
  const centre = pied.clone();
  centre.y += (coupe ? 224 : 670) * sx;
  terre(jardin, centre, ouverture*sx, ouverture*sz, tirer);
  return centre;
}

// Le grand axe d'une jardinière suit la rambarde. Une capsule approche son
// rebord elliptique tandis que les jarres gardent leur rayon exact.
export function ancrer() {
  const emprises = [], positions = [], couleurs = [], indices = [];
  const n = 20;
  function ajouter(pied, rx, rz = rx) {
    const { x, y, z } = pied;
    emprises.push({x, z, rayon:rx, demiLongueur:rz-rx});
    // L'ombre portée vient du soleil. Ce fin dégradé tient les pieds sur le
    // calcaire même à l'ombre d'une branche ou de l'autre côté du parcours.
    let precedent;
    for (const [k, opacite] of [[0.35, 0.58], [0.61, 0.42], [0.78, 0.17], [1.18, 0]]) {
      const depart = positions.length/3;
      for (let i = 0; i < n; i++) {
        const a = i * tour / n;
        positions.push(x + rx*k*Math.cos(a), y+0.001, z - rz*k*Math.sin(a));
        couleurs.push(0.062, 0.036, 0.08, opacite);
        if (precedent !== undefined) {
          const j = (i+1)%n;
          indices.push(precedent+i, depart+i, depart+j, precedent+i, depart+j, precedent+j);
        }
      }
      precedent = depart;
    }
  }

  function poser(scene) {
    if (!indices.length) return;
    const g = new THREE.BufferGeometry();
    g.setAttribute('position', new THREE.Float32BufferAttribute(positions, 3));
    g.setAttribute('color', new THREE.Float32BufferAttribute(couleurs, 4));
    g.setIndex(indices);
    const ombre = new THREE.Mesh(g, new THREE.MeshBasicMaterial({
      vertexColors:true, transparent:true, depthWrite:false,
      polygonOffset:true, polygonOffsetFactor:-1, polygonOffsetUnits:-1,
    }));
    ombre.name = 'Ombres de contact des jardins';
    ombre.matrixAutoUpdate = false;
    scene.add(ombre);
  }

  function bloque(x, z, rayon = 0) {
    for (const p of emprises) {
      const dx = x-p.x, portee = p.rayon+rayon;
      if (Math.abs(dx) >= portee) continue;
      const dz = Math.max(0, Math.abs(z-p.z)-p.demiLongueur);
      if (dx*dx + dz*dz < portee*portee) return true;
    }
    return false;
  }
  return { ajouter, poser, bloque };
}
