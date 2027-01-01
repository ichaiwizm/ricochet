// Dessin local en millimètres autour de l’os de tête. Une seule conversion
// pour les traits fixes, les poses de l’expression et la coiffure.
import * as THREE from 'three';

export const tau = Math.PI * 2;
export const borne = (x, a = 0, b = 1) => Math.max(a, Math.min(b, x));
export const entre = (a, b, t) => a + (b-a)*t;
export const doux = (a, b, t) => {
  const x = borne((t-a)/(b-a));
  return x*x*(3-2*x);
};

const teintes = new Map();
function couleur(c) {
  if (typeof c !== 'number') return c;
  if (!teintes.has(c)) teintes.set(c, new THREE.Color(c));
  return teintes.get(c);
}
export function nuance(a, b, f) {
  return couleur(a).clone().lerp(couleur(b), borne(f));
}

// Une section n’est pas contrainte à être ronde. La suite des points de
// contrôle commande aussi sa largeur et son épaisseur le long d’une mèche.
function interpolation(points, t) {
  const x = t * (points.length - 1), i = Math.floor(x), u = x-i;
  const a = points[Math.max(0,i-1)], b = points[i];
  const c = points[Math.min(i+1,points.length-1)], d = points[Math.min(i+2,points.length-1)];
  return b.map((val, k) => {
    const m = (c[k] - a[k]) * .5, n = (d[k] - val) * .5;
    return entre(val, c[k], u*u*(3-2*u)) + u*(1-u)*((1-u)*m - u*n);
  });
}

export class Volume {
  constructor() {
    this.xyz = [];
    this.rgb = [];
    this.uv = [];
    this.indices = [];
    this.libres = [];
  }

  point(p, c, libre = 0) {
    this.xyz.push(.001*p[0], .001*p[1], .001*p[2]);
    const teinte = couleur(c);
    this.rgb.push(teinte.r, teinte.g, teinte.b);
    if (p.length >= 5) this.uv.push(p[3], p[4]);
    this.libres.push(libre);
  }

  // La normale pointe selon du × dv. Des lignes fermées sans couture
  // assurent des normales communes sur les côtés et à l’arrière.
  surface(n, m, position, ton, { boucle = false, inverser = false, libre } = {}) {
    const pas = n + (boucle ? 0 : 1);
    const depart = this.xyz.length / 3;
    for (let j = 0; j <= m; ++j) {
      for (let i = 0; i < pas; ++i) {
        const u = i/n, v = j/m;
        const p = position(u, v);
        this.point(p, typeof ton === 'function' ? ton(u, v, p) : ton, libre?.(u, v, p));
        if (j === 0 || i === n) continue;
        const a = depart + (j-1)*pas + i;
        const b = depart + (j-1)*pas + (i+1)%pas;
        if (inverser) this.indices.push(a, a+pas, b, b, a+pas, b+pas);
        else this.indices.push(a, b, a+pas, b, b+pas, a+pas);
      }
    }
  }

  // La largeur reste dans le plan de la peau, l’épaisseur va vers
  // l’extérieur. Le transport du repère empêche une vrille aux pointes.
  trait(points, direction, ton, { faces = 9, pas = 3, libre } = {}) {
    const n = (points.length-1) * pas;
    const sections = [];
    let precedent;
    for (let i = 0; i <= n; i++) {
      const t = i/n, centre = interpolation(points, t);
      const tangente = new THREE.Vector3().fromArray(interpolation(points, borne(t+.001)))
        .sub(new THREE.Vector3().fromArray(interpolation(points, borne(t-.001)))).normalize();
      const devant = new THREE.Vector3().fromArray(typeof direction === 'function' ? direction(t) : direction);
      const travers = tangente.clone().cross(devant);
      if (travers.lengthSq() < 1e-5) {
        if (precedent) travers.copy(precedent);
        else travers.crossVectors(tangente, Math.abs(tangente.y)<.8 ? axeY : axeX);
      }
      if (precedent && travers.dot(precedent) < 0) travers.negate();
      precedent = travers.normalize();
      const relief = travers.clone().cross(tangente).normalize();
      sections.push({ centre, travers, relief });
    }
    const debut = this.xyz.length/3;
    this.surface(faces, n, (u, t) => {
      const { centre:p, travers:a, relief:b } = sections[Math.round(t*n)];
      const l = Math.sin(tau*u) * Math.max(.001, p[3]);
      const h = Math.cos(tau*u) * Math.max(.001, p[4]);
      return [p[0] + a.x*l + b.x*h, p[1] + a.y*l + b.y*h, p[2] + a.z*l + b.z*h];
    }, ton, { boucle:true, libre });
    // Fermer les coupes, sauf pour un galon qui revient sur lui-même.
    if (points[0].slice(0,3).every((x,i)=>Math.abs(x-points[points.length-1][i])<.001)) return;
    for (const t of [0,1]) {
      const depart = debut+t*n*faces, centre = this.xyz.length/3;
      const p = sections[t*n].centre.slice(0,3);
      this.point(p,typeof ton==='function' ? ton(0,t,p) : ton,libre?.(0,t,p));
      for (let i=0; i<faces; i++) {
        const a = depart+i, b = depart+(i+1)%faces;
        if (t) this.indices.push(centre,a,b);
        else this.indices.push(centre,b,a);
      }
    }
  }

  construire() {
    const g = new THREE.BufferGeometry();
    g.setAttribute('position', new THREE.Float32BufferAttribute(this.xyz, 3));
    g.setAttribute('color', new THREE.Float32BufferAttribute(this.rgb, 3));
    if (this.uv.length) g.setAttribute('uv', new THREE.Float32BufferAttribute(this.uv, 2));
    g.setIndex(this.indices);
    g.computeVertexNormals();
    return g;
  }
}

const axeX = new THREE.Vector3(1,0,0), axeY = new THREE.Vector3(0,1,0);

export function poser(parent, geometrie, nom, options = {}, ombre = true) {
  const mat = new THREE.MeshStandardMaterial({
    roughness:.82, metalness:0, vertexColors:true, ...options,
  });
  const piece = new THREE.Mesh(geometrie, mat);
  piece.name = nom;
  piece.castShadow = ombre;
  piece.receiveShadow = true;
  parent.add(piece);
  return piece;
}

// Les expressions changent la courbe des volumes, sans imposer de pose à l’os.
export function expressions(dessiner, poses) {
  const [base, ...autres] = poses.map(pose => {
    const v = new Volume();
    dessiner(v, ...pose);
    return v.construire();
  });
  for (const cle of ['position','normal']) {
    base.morphAttributes[cle] = autres.map(g => g.getAttribute(cle));
  }
  return base;
}
