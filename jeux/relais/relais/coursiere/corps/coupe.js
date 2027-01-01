// Les cotes des patrons sont en millimètres dans la pose en A.
// Une seule conversion en mètres lors de la mise en commun de chaque étoffe.
import * as THREE from 'three';

export const tau = Math.PI * 2;
export const lerp = (a,b,u) => a + (b-a)*u;
export const clamp = t => Math.max(0, Math.min(1,t));
export function doux(a,b,x) {
  const t = clamp((x-a)/(b-a));
  return t*t*(3-2*t);
}
export const arrondi = (v,exposant) => Math.sign(v) * Math.pow(Math.abs(v), exposant);
export const ligne = (n, creer) => Array.from({length:n}, (_,i) => creer(i));
export const vec = p => new THREE.Vector3(...p);
export const entre = (a,b,t) => a.map((v,i) => lerp(v,b[i],t));

export function poids(a,b,t) {
  if (t <= 0) return a;
  if (t >= 1) return b;
  const resultat = {};
  function ajouter(valeur, part) {
    if (typeof valeur === 'string') resultat[valeur] = (resultat[valeur] ?? 0) + part;
    else for (const [nom,w] of Object.entries(valeur)) {
      resultat[nom] = (resultat[nom] ?? 0) + w*part;
    }
  }
  ajouter(a, 1-t);
  ajouter(b, t);
  return resultat;
}

// Raccord de deux surfaces au voisinage d’une charnière.
// La rotule et la pointe du coude suivent le demi-angle. Le creux reste
// sur le segment voisin jusqu’au pli pour que la lumière y dessine un creux.
export function charniere(haut,bas,guide,distance,avant) {
  const exterieur = doux(-.55,.65,avant);
  const cote = distance < 0 ? haut : bas;
  const volume = poids(cote,guide,doux(lerp(11,76,exterieur),0,Math.abs(distance)));
  return poids(poids(haut,bas,doux(-15,15,distance)),volume,exterieur);
}

export class Coupe {
  constructor() {
    this.sommets = [];
    this.faces = [];
    this.palette = new Map();
  }

  point(p, os, couleur, lumiere = 1) {
    if (!this.palette.has(couleur)) this.palette.set(couleur, new THREE.Color(couleur));
    const couleurLocale = this.palette.get(couleur).clone().multiplyScalar(lumiere);
    return this.sommets.push({ p:vec(p), os, couleur:couleurLocale, normale:new THREE.Vector3() }) - 1;
  }

  face(a,b,c,retour=false) {
    if (retour) [b,c] = [c,b];
    const A = this.sommets[a], B = this.sommets[b], C = this.sommets[c];
    const n = B.p.clone().sub(A.p).cross(C.p.clone().sub(A.p));
    if (n.lengthSq() < 1e-10) return;
    n.normalize();
    A.normale.add(n); B.normale.add(n); C.normale.add(n);
    this.faces.push({ a,b,c,n });
  }

  coudre(a,b,boucle=true,retour=false) {
    const n = a.length;
    for (let i=0; i<(boucle ? n : n-1); i++) {
      const j = (i+1)%n;
      this.face(a[i],a[j],b[i],retour);
      this.face(a[j],b[j],b[i],retour);
    }
  }

  fermer(rang,retour) {
    for (let i=1; i<rang.length-1; i++) this.face(rang[0],rang[i],rang[i+1],retour);
  }

  assembler(rangs,{ inverse=false, ouvert=false, bouts=true }={}) {
    for (let i=1; i<rangs.length; i++) this.coudre(rangs[i-1],rangs[i],!ouvert,inverse);
    if (!ouvert && bouts) {
      this.fermer(rangs[0],!inverse);
      this.fermer(rangs.at(-1),inverse);
    }
  }

  // Les coordonnées d’un patron avec épaisseur vont de 0 à 1 en largeur,
  // hauteur et profondeur. La face de devant est à profondeur 1.
  panneau(nx,ny,placer,inverse=false) {
    const nappes = [0,1].map(e => ligne(ny+1, j =>
      ligne(nx+1, i => this.point(...placer(i/nx,j/ny,e)))));
    const [dos,face] = nappes;
    this.assembler(dos,{ouvert:true,inverse:!inverse});
    this.assembler(face,{ouvert:true,inverse});
    for (const i of [0,nx]) this.coudre(dos.map(r=>r[i]),face.map(r=>r[i]),false,i===0 ? !inverse : inverse);
    for (const j of [0,ny]) this.coudre(dos[j],face[j],false,j===0 ? inverse : !inverse);
  }

  // Un cordon, un passepoil ou une couture. Le repère se transporte le long
  // de la courbe au lieu de choisir une nouvelle normale à chaque rang.
  cordon(chemin,rayon,os,couleur,n=6) {
    let normale;
    const anneaux = chemin.map((p,i) => {
      const direction = vec(chemin[Math.min(chemin.length-1,i+1)])
        .sub(vec(chemin[Math.max(0,i-1)])).normalize();
      if (!normale || Math.abs(normale.dot(direction)) > .995)
        normale = Math.abs(direction.z)<.85 ? vec([0,0,1]) : vec([1,0,0]);
      normale.addScaledVector(direction,-normale.dot(direction)).normalize();
      const cote = direction.clone().cross(normale).normalize();
      const attache = typeof os === 'function' ? os(i,p) : os;
      const r = typeof rayon === 'function' ? rayon(i) : rayon;
      return ligne(n,k => {
        const a = k*tau/n;
        const q = vec(p).addScaledVector(normale,r*Math.cos(a)).addScaledVector(cote,r*Math.sin(a));
        return this.point(q.toArray(),attache,couleur);
      });
    });
    this.assembler(anneaux);
  }

  // La matrice passe du repère de la ferrure (Z sortant) au patron.
  ferrure([positions,triangles],origine,droite,haut,os,couleur,echelle=1) {
    const x = vec(droite).normalize();
    const z = x.clone().cross(vec(haut)).normalize();
    const y = z.clone().cross(x);
    const debut = this.sommets.length;
    for (let i=0; i<positions.length; i+=3) {
      const p = vec(origine).addScaledVector(x,positions[i]*echelle)
        .addScaledVector(y,positions[i+1]*echelle).addScaledVector(z,positions[i+2]*echelle);
      this.point(p.toArray(),os,couleur);
    }
    for (let i=0; i<triangles.length; i+=3)
      this.face(debut+triangles[i],debut+triangles[i+1],debut+triangles[i+2]);
  }

  // Écrire les facettes dans les normales, sans matériau supplémentaire.
  // Une peau partagée par matière, indépendante du nombre de morceaux cousus.
  confectionner(nom, parent, squelette, facette, rugosite=.82, metal=0) {
    const taille = this.faces.length*3;
    const pos = new Float32Array(taille*3), couleurs = new Float32Array(taille*3);
    const normales = new Float32Array(taille*3);
    const indices = squelette && new Uint16Array(taille*4);
    const influences = squelette && new Float32Array(taille*4);
    const ids = squelette && new Map(squelette.bones.map((b,i)=>[b.name,i]));
    for (const v of this.sommets) {
      v.normale.normalize();
      if (!squelette) continue;
      const os = typeof v.os==='string' ? [[v.os,1]] : Object.entries(v.os);
      v.poids = os.sort((a,b)=>b[1]-a[1]).slice(0,4);
      const total = v.poids.reduce((s,p)=>s+p[1],0);
      for (const p of v.poids) {
        if (!ids.has(p[0])) throw new Error('Os absent du patron de la coursière, '+p[0]);
        p[0] = ids.get(p[0]);
        p[1] /= total;
      }
    }
    let i=0;
    const normale = new THREE.Vector3();
    for (const {a,b,c,n} of this.faces) {
      for (const index of [a,b,c]) {
        const v = this.sommets[index];
        pos[3*i] = v.p.x*.001; pos[3*i+1] = v.p.y*.001; pos[3*i+2] = v.p.z*.001;
        v.couleur.toArray(couleurs,3*i);
        normale.copy(v.normale).lerp(n,facette).normalize().toArray(normales,3*i);
        if (squelette) v.poids.forEach(([id,w],j) => {
          indices[4*i+j] = id;
          influences[4*i+j] = w;
        });
        i++;
      }
    }
    const geo = new THREE.BufferGeometry();
    geo.setAttribute('position',new THREE.BufferAttribute(pos,3));
    geo.setAttribute('color',new THREE.BufferAttribute(couleurs,3));
    geo.setAttribute('normal',new THREE.BufferAttribute(normales,3));
    const mat = new THREE.MeshStandardMaterial({vertexColors:true, roughness:rugosite, metalness:metal});
    const mesh = squelette ? new THREE.SkinnedMesh(geo,mat) : new THREE.Mesh(geo,mat);
    if (squelette) {
      geo.setAttribute('skinIndex',new THREE.BufferAttribute(indices,4));
      geo.setAttribute('skinWeight',new THREE.BufferAttribute(influences,4));
      mesh.bind(squelette,new THREE.Matrix4());
      // Le bassin se déplace dans le repère du personnage, parfois de dizaines
      // de mètres. Une sphère fixe à la première pose couperait ensuite la peau.
      mesh.frustumCulled = false;
    }
    mesh.name = nom;
    mesh.castShadow = mesh.receiveShadow = true;
    parent.add(mesh);
    return mesh;
  }
}
