import * as THREE from 'three';
import { formes } from './formes.js';
import { ventGLSL } from './vent.js';

export const V = THREE.Vector3;
export const tour = Math.PI * 2;
export const haut = new V(0, 1, 0);

export function hasard(graine) {
  let n = graine >>> 0;
  return (a = 0, b = 1) => {
    n = (Math.imul(n, 1664525) + 1013904223) >>> 0;
    return a + (b-a) * n / 4294967296;
  };
}

export function peintures() {
  const temps = { value:0 };
  function souple(matiere) {
    matiere.onBeforeCompile = shader => {
      shader.uniforms.tempsDuJardin = temps;
      let entete = ventGLSL + '\n';
      let mouvement = '#include <begin_vertex>\ntransformed = souffler(position);';
      // L'huile de l'olive, le fer peint et la lèvre de terre cuite prennent
      // des reflets différents sans fractionner le maillage ni les ombres.
      if (matiere.isMeshStandardMaterial) {
        const reflet = 'varying vec2 finitionDuJardin;\n';
        entete += 'attribute float rugosite;\n' + reflet;
        mouvement += '\nfinitionDuJardin = vec2(rugosite, smoothstep(0.0, 0.045, priseAuVent.z));';
        // La lumière traverse un peu la toile simple, beaucoup moins le revers cousu.
        shader.fragmentShader = reflet + shader.fragmentShader.replace(
          '#include <roughnessmap_fragment>', '#include <roughnessmap_fragment>\nroughnessFactor = finitionDuJardin.x;'
        ).replace(
          '#include <emissivemap_fragment>',
          '#include <emissivemap_fragment>\ntotalEmissiveRadiance += diffuseColor.rgb * (0.18 * finitionDuJardin.y);'
        );
      }
      shader.vertexShader = entete + shader.vertexShader.replace('#include <begin_vertex>', mouvement);
    };
    matiere.customProgramCacheKey = () => 'jardins-souples-1';
    return matiere;
  }
  return {
    surface:souple(new THREE.MeshStandardMaterial({
      vertexColors:true, flatShading:true, roughness:0.79,
    })),
    profondeur:souple(new THREE.MeshDepthMaterial()),
    animer(t) { temps.value = t; },
  };
}

const palette = new Map();
function pigment(hex) {
  if (!palette.has(hex)) palette.set(hex, new THREE.Color(hex));
  return palette.get(hex);
}

// Un maillage indexé par portion de toit. Les trois poids des sommets
// pilotent respectivement la flexion du bois, le frisson et la toile libre.
export class Jardin {
  positions = [];
  couleurs = [];
  souplesse = [];
  rugosite = [];
  indices = [];

  point(p, hex, valeur = 1, flexion = 0, frisson = 0, toile = 0, rugosite = 0.84) {
    const n = this.positions.length / 3;
    this.positions.push(p.x, p.y, p.z);
    const c = pigment(hex);
    this.couleurs.push(c.r*valeur, c.g*valeur, c.b*valeur);
    this.souplesse.push(flexion, frisson, toile);
    this.rugosite.push(Math.round(255*rugosite));
    return n;
  }

  // La fonction de placement dépose un sommet par position de Sculta.
  piece(nom, placer) {
    const [positions, faces] = formes[nom];
    const depart = this.positions.length / 3;
    for (let i = 0; i < positions.length; i += 3)
      placer(positions[i], positions[i+1], positions[i+2]);
    for (const i of faces) this.indices.push(depart+i);
  }

  bande(a, b, n) {
    for (let i = 0; i < n; i++) {
      const j = (i+1) % n;
      this.indices.push(a+i, a+j, b+i, b+i, a+j, b+j);
    }
  }

  poser(scene, peintures, nom) {
    if (!this.indices.length) return;
    const g = new THREE.BufferGeometry();
    g.setAttribute('position', new THREE.Float32BufferAttribute(this.positions, 3));
    g.setAttribute('color', new THREE.Float32BufferAttribute(this.couleurs, 3));
    g.setAttribute('priseAuVent', new THREE.Float32BufferAttribute(this.souplesse, 3));
    g.setAttribute('rugosite', new THREE.Uint8BufferAttribute(this.rugosite, 1, true));
    g.setIndex(this.indices);
    g.computeVertexNormals();
    g.computeBoundingSphere();
    g.boundingSphere.radius += 0.45;
    const objet = new THREE.Mesh(g, peintures.surface);
    objet.name = nom;
    objet.matrixAutoUpdate = false;
    objet.castShadow = objet.receiveShadow = true;
    objet.customDepthMaterial = peintures.profondeur;
    scene.add(objet);
  }
}

// Le même repère suit le rameau jusqu'au bout, sans retournement quand
// une portion se redresse. Les deux extrémités sont bouchées dans le bois.
export function tube(jardin, chemin, rayons, couleur, n = 5, flexions = [], ecorce = 0) {
  let premier, precedent, u;
  const dernier = chemin.length - 1;
  for (let k = 0; k <= dernier; k++) {
    const p = chemin[k], r = rayons[k], f = flexions[k] || 0;
    const d = new V().subVectors(chemin[Math.min(k+1, dernier)], chemin[Math.max(0, k-1)]).normalize();
    if (!u) u = Math.abs(d.y) < 0.95 ? haut.clone() : new V(1, 0, 0);
    u.addScaledVector(d, -u.dot(d)).normalize();
    const v = new V().crossVectors(d, u);
    let debut;
    for (let i = 0; i < n; i++) {
      const a = i * tour/n + k * ecorce * 0.14;
      const pli = ecorce * Math.sin(i*17.3 + k*0.34);
      const largeur = r * (1 + 0.135*pli);
      const q = p.clone().addScaledVector(u, largeur*Math.cos(a)).addScaledVector(v, largeur*Math.sin(a));
      const id = jardin.point(q, couleur, (0.91 + 0.09*k/dernier) * (1 + 0.21*pli), f);
      if (i === 0) debut = id;
    }
    if (!k) premier = debut;
    else jardin.bande(precedent, debut, n);
    precedent = debut;
  }
  for (let i = 1; i < n-1; i++)
    jardin.indices.push(premier, premier+i+1, premier+i, precedent, precedent+i, precedent+i+1);
}

// Fruit, bourgeon ou caillou. Les anneaux forment une enveloppe fermée.
export function grain(jardin, p, rx, ry, rz, couleur, flexion = 0, n = 6, biais = 0, rugosite = 0.84) {
  const bas = jardin.point(new V(p.x - biais, p.y-ry, p.z), couleur, 0.58, flexion, 0, 0, rugosite);
  for (const s of [-1, 1]) {
    for (let i = 0; i < n; i++) {
      const a = tour * i/n;
      jardin.point(new V(p.x + s*biais*0.44 + rx*Math.cos(a), p.y + s*ry*0.46, p.z - rz*Math.sin(a)),
        couleur, s < 0 ? 0.87 : 1.03, flexion, 0, 0, rugosite);
    }
  }
  const tete = jardin.point(new V(p.x + biais, p.y+ry, p.z), couleur, 1.25, flexion, 0, 0, rugosite);
  jardin.bande(bas+1, bas+1+n, n);
  for (let i = 0; i < n; i++) {
    const j = (i+1) % n;
    jardin.indices.push(bas, bas+1+j, bas+1+i, tete, bas+1+n+i, bas+1+n+j);
  }
}
