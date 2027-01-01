import * as THREE from 'three';

// La variation d’une dalle appartient à sa rangée, celle de la roche à sa
// surface. Tourner la tête ou rejouer une course laisse les deux immobiles.
export function graine(valeur) {
  let n = valeur >>> 0;
  return () => {
    n = (Math.imul(n, 1664525) + 1013904223) >>> 0;
    return n / 4294967296;
  };
}

function grainCalcaire() {
  const toile = document.createElement('canvas');
  const n = 512, hasard = graine(7584);
  toile.width = toile.height = n;
  const pinceau = toile.getContext('2d');
  if (!pinceau) return null;
  pinceau.fillStyle = '#fffdfa';
  pinceau.fillRect(0,0,n,n);
  // Des inclusions aplaties, les plus larges à peine visibles sous la chaux.
  // Une tache à cheval sur le bord continue sur l’autre côté du grain.
  for (const [nombre, taille, encre] of [
    [370, 28, 'rgba(152,97,77,0.048)'],
    [1550, 5, 'rgba(148,103,63,0.085)'],
    [4700, 1.65, 'rgba(103,60,55,0.155)'],
    [1550, 1.9, 'rgba(255,255,255,0.65)'],
  ]) {
    pinceau.fillStyle = encre;
    for (let i=0; i<nombre; i++) {
      const x = n*hasard(), y = n*hasard();
      const a = 0.40 + taille*hasard(), b = a*(0.15 + 0.66*hasard());
      const angle = 0.45*(hasard()-0.5);
      const ox = x < a ? n : (x > n-a ? -n : 0);
      const oy = y < a ? n : (y > n-a ? -n : 0);
      function tache(u,v) {
        pinceau.beginPath();
        pinceau.ellipse(u,v,a,b,angle,0,2*Math.PI);
        pinceau.fill();
      }
      tache(x,y);
      if (ox) tache(x+ox,y);
      if (oy) tache(x,y+oy);
      if (ox && oy) tache(x+ox,y+oy);
    }
  }
  const pierre = new THREE.CanvasTexture(toile);
  pierre.wrapS = pierre.wrapT = THREE.RepeatWrapping;
  pierre.colorSpace = THREE.SRGBColorSpace;
  pierre.anisotropy = 4;
  return pierre;
}

// Une seule géométrie indexée par finition. Les arêtes gardent deux normales
// distinctes pour le dessin en facettes, y compris au revers des parapets.
class Surface {
  constructor(nom, materiau, projette = true) {
    this.nom = nom;
    this.materiau = materiau;
    this.projette = projette;
    this.positions = [];
    this.normales = [];
    this.couleurs = [];
    this.indices = [];
    this.uv = materiau.map ? [] : null;
    this.palette = new Map();
    this.n = new THREE.Vector3();
    this.u = new THREE.Vector3();
  }

  face(points, teinte, intensite = 1) {
    const [a,b,c] = points;
    const normale = this.n.set(b[0]-a[0],b[1]-a[1],b[2]-a[2])
      .cross(this.u.set(c[0]-a[0],c[1]-a[1],c[2]-a[2])).normalize();
    let couleur = this.palette.get(teinte);
    if (!couleur) {
      couleur = new THREE.Color(teinte);
      this.palette.set(teinte, couleur);
    }
    const depart = this.positions.length/3;
    const haut = Math.abs(normale.y) > 0.65;
    const cote = Math.abs(normale.x) > Math.abs(normale.z);
    const facteurs = Array.isArray(intensite);
    for (let i=0; i<points.length; i++) {
      const [x,y,z] = points[i];
      const k = facteurs ? intensite[i] : intensite;
      this.positions.push(x,y,z);
      this.normales.push(normale.x,normale.y,normale.z);
      this.couleurs.push(couleur.r*k, couleur.g*k, couleur.b*k);
      if (this.uv) this.uv.push((haut || !cote ? x : z) / 2.6, (haut ? z : y) / 2.6);
      if (i>1) this.indices.push(depart, depart+i-1, depart+i);
    }
  }

  poser(scene) {
    const g = new THREE.BufferGeometry();
    g.setAttribute('position', new THREE.Float32BufferAttribute(this.positions, 3));
    g.setAttribute('normal', new THREE.Float32BufferAttribute(this.normales, 3));
    g.setAttribute('color', new THREE.Float32BufferAttribute(this.couleurs, 3));
    if (this.uv) g.setAttribute('uv',new THREE.Float32BufferAttribute(this.uv,2));
    g.setIndex(this.indices);
    const objet = new THREE.Mesh(g,this.materiau);
    objet.name = this.nom;
    objet.castShadow = this.projette;
    objet.receiveShadow = true;
    objet.matrixAutoUpdate = false;
    scene.add(objet);
  }
}

export function finitions() {
  const pierre = new Surface('Calcaire des terrasses', new THREE.MeshLambertMaterial({
    vertexColors:true, map:grainCalcaire(),
  }));
  const fer = new Surface('Lisses et ferrures', new THREE.MeshStandardMaterial({
    vertexColors:true, roughness:0.51, metalness:0.14,
  }));
  const peinture = new Surface('Chaux peinte et marquage du quai', new THREE.MeshLambertMaterial({
    vertexColors:true, polygonOffset:true, polygonOffsetFactor:-1, polygonOffsetUnits:-1,
  }), false);
  return { pierre, fer, peinture, poser(scene) {
    pierre.poser(scene);
    fer.poser(scene);
    peinture.poser(scene);
  }};
}

// Extrusion d’un profil chanfreiné, le long d’une lisse ou d’un montant.
// Les cotes sont hors tout. Les deux appuis décrivent l’axe, en pente ou non.
export function profil(surface, a, b, largeur, epaisseur, teinte, chanfrein = 0.005, aplomb = false) {
  const w = new THREE.Vector3(b[0]-a[0],b[1]-a[1],b[2]-a[2]).normalize();
  const u = Math.abs(w.y) > 0.99999 ? new THREE.Vector3(1,0,0)
    : new THREE.Vector3(w.z,0,-w.x).normalize();
  // Pour la maçonnerie en pente, les joints restent verticaux aux paliers.
  const v = aplomb ? new THREE.Vector3(0,1,0) : new THREE.Vector3().crossVectors(w,u);
  const x = largeur/2, y = epaisseur/2, c = Math.min(chanfrein, x*0.8, y*0.8);
  const coupe = [[c-x,-y],[x-c,-y],[x,c-y],[x,y-c],[x-c,y],[c-x,y],[-x,y-c],[-x,c-y]];
  const anneau = p => coupe.map(([i,j]) => [
    p[0]+u.x*i+v.x*j, p[1]+u.y*i+v.y*j, p[2]+u.z*i+v.z*j,
  ]);
  const bas = anneau(a), haut = anneau(b);
  for (let i=0; i<coupe.length; i++) {
    const j = (i+1)%coupe.length;
    surface.face([bas[i],bas[j],haut[j],haut[i]],teinte);
  }
  surface.face(haut,teinte);
  surface.face(bas.reverse(),teinte);
}
