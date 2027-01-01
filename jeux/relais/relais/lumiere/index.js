import * as THREE from 'three';

export function pleinSoleil(scene, toile) {
  const rendu = new THREE.WebGLRenderer({
    canvas:toile, alpha:false, antialias:true, powerPreference:'high-performance',
  });
  rendu.outputColorSpace = THREE.SRGBColorSpace;
  rendu.toneMapping = THREE.NoToneMapping;
  rendu.shadowMap.enabled = true;
  rendu.shadowMap.type = THREE.PCFShadowMap;
  const camera = new THREE.PerspectiveCamera(54, 1, 0.035, 550);
  scene.add(camera);
  scene.background = new THREE.Color(0x9bcbf2);
  scene.fog = new THREE.Fog(0x91bcfc, 16, 135);
  const ciel = new THREE.HemisphereLight(0x94baff, 0xffc7ac, 1.18);
  const jour = new THREE.DirectionalLight(0xffedce, 3.83);
  const rebond = new THREE.DirectionalLight(0xfff1de, 1.22);
  rebond.position.set(-.82,.10,-1.35);
  const liseré = new THREE.DirectionalLight(0xffda88,1.94);
  liseré.position.set(-.94,.04,1.27);
  scene.add(ciel, jour, jour.target, rebond, liseré);
  const ombre = jour.shadow;
  jour.castShadow = true;
  const taille = Math.min(2048, rendu.capabilities.maxTextureSize);
  ombre.mapSize.set(taille, taille);
  const demi = 12.25;
  Object.assign(ombre.camera, {left:-demi, right:demi, bottom:-demi, top:demi, near:0.5, far:82});
  ombre.camera.updateProjectionMatrix();
  ombre.bias = -0.00017;
  ombre.normalBias = 0.011;
  ombre.radius = 1.35;
  const direction = new THREE.Vector3(-1.12,1.09,0.43).normalize();
  const cote = new THREE.Vector3(direction.z,0,-direction.x).normalize();
  const verticale = new THREE.Vector3().crossVectors(direction,cote).normalize();
  const grille = 2*demi / taille, suivre = new THREE.Vector3();
  // Caler l’ombre sur sa propre grille évite qu’elle glisse sur les nez de marche.
  function eclairer(cible) {
    suivre.copy(camera.position).lerp(cible,0.52);
    if (suivre.distanceToSquared(camera.position) > 42) {
      suivre.sub(camera.position).setLength(6.4).add(camera.position);
    }
    for (const axe of [cote, verticale]) {
      const d = suivre.dot(axe);
      suivre.addScaledVector(axe, Math.round(d / grille)*grille - d);
    }
    jour.target.position.copy(suivre);
    jour.position.copy(suivre).addScaledVector(direction, 37);
  }
  let largeur, hauteur, densite;
  function ajuster() {
    const l = Math.max(1,toile.clientWidth), h = Math.max(1,toile.clientHeight);
    const d = Math.min(devicePixelRatio || 1, 2, Math.sqrt(3200000/(l*h)));
    if (largeur === l && hauteur === h && d === densite) return;
    largeur = l; hauteur = h; densite = d;
    camera.aspect = l/h;
    camera.fov = THREE.MathUtils.clamp(54 + (1.35 - l/h)*20, 54, 73);
    camera.updateProjectionMatrix();
    rendu.setPixelRatio(d);
    rendu.setSize(l,h,false);
  }
  ajuster();
  return {rendu,camera,ajuster,eclairer};
}

function voile() {
  const n = 64, rgba = new Uint8Array(n*n*4);
  for (let i=0;i<n*n;i++) {
    const u = 2*((i%n+0.5)/n)-1, v = 2*((Math.floor(i/n)+0.5)/n)-1;
    const a = Math.max(0, 1 - u*u - v*v);
    rgba.set([255,255,255,Math.round(255*a*a)],4*i);
  }
  const texture = new THREE.DataTexture(rgba,n,n);
  texture.magFilter = texture.minFilter = THREE.LinearFilter;
  texture.needsUpdate = true;
  return texture;
}

// L’ombre large vient du soleil. Sous la semelle, l’occlusion de proximité
// s’efface dès que la chaussure quitte la surface ou traverse le vide.
export function contacts(scene, rig, sol) {
  const base = new THREE.PlaneGeometry(1,1,10,16).rotateX(-Math.PI/2);
  const coord = base.getAttribute('position'), faces = base.index.array;
  const proche = new Uint8Array(coord.count);
  // Découper la tache sur le pied d’une marche et au bord du saut.
  // Aucun triangle n’est projeté dans le vide ou sur deux niveaux à la fois.
  function decouper(tache) {
    const {position:p,scale:e,rotation:r,geometry:g} = tache;
    const c = Math.cos(r.y), s = Math.sin(r.y);
    for (let i=0;i<coord.count;i++) {
      const x = e.x*coord.getX(i), z = e.z*coord.getZ(i);
      proche[i] = Math.abs(sol(p.x+c*x+s*z,p.z-s*x+c*z)-p.y) < 0.012;
    }
    let n=0;
    for (let i=0;i<faces.length;i+=3) {
      const a=faces[i], b=faces[i+1], c=faces[i+2];
      if (!proche[a] || !proche[b] || !proche[c]) continue;
      g.index.array[n++]=a; g.index.array[n++]=b; g.index.array[n++]=c;
    }
    g.index.needsUpdate = true;
    g.setDrawRange(0,n);
  }
  const map = voile();
  const traces = ['left','right'].map(cote => {
    const mat = new THREE.MeshBasicMaterial({color:0x49365d,map,transparent:true,
      depthWrite:false, polygonOffset:true,polygonOffsetFactor:-1,polygonOffsetUnits:-1});
    const tache = new THREE.Mesh(base.clone(),mat);
    scene.add(tache);
    return {pied:rig.os[cote+'Foot'],bout:rig.os[cote+'Toes'],tache};
  });
  const a = new THREE.Vector3(), b = new THREE.Vector3();
  return function mettreAJour() {
    for (const {pied,bout,tache} of traces) {
      a.setFromMatrixPosition(pied.matrixWorld);
      b.setFromMatrixPosition(bout.matrixWorld);
      const x = (a.x+b.x)*0.5, z = (a.z+b.z)*0.5;
      const y = sol(x,z);
      const haut = Math.min(a.y-0.074, b.y-0.025) - y;
      tache.visible = Number.isFinite(y) && haut < 0.24 && haut > -0.18;
      if (!tache.visible) continue;
      tache.position.set(x,y+0.0025,z);
      tache.rotation.y = Math.atan2(b.x-a.x,b.z-a.z);
      const v = THREE.MathUtils.clamp(haut/0.24,0,1);
      tache.scale.set(0.255+v*0.19,1,0.44+v*0.11);
      tache.material.opacity = 0.39*(1-v)*(1-v);
      decouper(tache);
    }
  };
}
