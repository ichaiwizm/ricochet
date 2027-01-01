import * as THREE from 'three';

export const SOLEIL = new THREE.Vector3(-1.12, 1.09, 0.43).normalize();
export const tour = Math.PI * 2;

export function graine(n) {
  return () => {
    n = (Math.imul(n, 1664525) + 1013904223) >>> 0;
    return n / 4294967296;
  };
}

// Une maille par plan du paysage. Utiliser des couleurs linéaires pour les
// mélanges, conserver les arêtes entre deux facettes.
export class Peinture {
  constructor() {
    this.points = [];
    this.teintes = [];
  }

  sommet(p, c) {
    this.points.push(p.x, p.y, p.z);
    this.teintes.push(c.r, c.g, c.b);
  }

  face(a, b, c, ca, cb = ca, cc = ca) {
    this.sommet(a, ca);
    this.sommet(b, cb);
    this.sommet(c, cc);
  }

  ajouter(geo, couleur, x, y, z, ry = 0, rx = 0, rz = 0) {
    const m = new THREE.Matrix4().makeRotationFromEuler(new THREE.Euler(rx, ry, rz, 'YXZ'));
    m.setPosition(x, y, z);
    const pos = geo.getAttribute('position'), p = new THREE.Vector3();
    const c = couleur.isColor ? couleur : new THREE.Color(couleur);
    const n = geo.index ? geo.index.count : pos.count;
    for (let i = 0; i < n; i++) {
      const k = geo.index ? geo.index.getX(i) : i;
      this.sommet(p.fromBufferAttribute(pos, k).applyMatrix4(m), c);
    }
    geo.dispose();
  }

  finir(scene, nom, options = {}) {
    const geo = new THREE.BufferGeometry();
    geo.setAttribute('position', new THREE.Float32BufferAttribute(this.points, 3));
    geo.setAttribute('color', new THREE.Float32BufferAttribute(this.teintes, 3));
    const { eclaire = false, ...props } = options;
    if (eclaire) geo.computeVertexNormals();
    const Type = eclaire ? THREE.MeshLambertMaterial : THREE.MeshBasicMaterial;
    const mesh = new THREE.Mesh(geo, new Type({ vertexColors: true, fog: false, ...props }));
    mesh.name = nom;
    scene.add(mesh);
    return mesh;
  }
}
