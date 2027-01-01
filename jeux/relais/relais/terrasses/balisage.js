import { habiller } from './quartiers.js';
import { tournee, solDuQuartier } from '../relais/parcours.js';
import * as T from 'three';
import { profil, finitions } from './matieres.js';

function motif(largeur,hauteur,peindre) {
  const toile=document.createElement('canvas');
  toile.width=largeur; toile.height=hauteur;
  const g=toile.getContext('2d');
  peindre(g);
  const texture=new T.CanvasTexture(toile);
  texture.colorSpace=T.SRGBColorSpace;
  texture.anisotropy=4;
  return texture;
}
function timbre() {
  const map=motif(256,256,g=>{
    g.fillStyle='#ffae18';g.beginPath();g.arc(128,128,121,0,Math.PI*2);g.fill();
    g.lineWidth=7;g.strokeStyle='#fff5c3';g.stroke();
    g.fillStyle='#123457';g.beginPath();g.arc(128,128,99,0,Math.PI*2);g.fill();
    g.fillStyle='#fff8dc';g.fillRect(56,81,144,94);
    g.strokeStyle='#db611b';g.lineWidth=9;
    g.beginPath();g.moveTo(55,83);g.lineTo(128,139);g.lineTo(201,83);g.stroke();
  });
  return new T.SpriteMaterial({map,transparent:true,depthWrite:false});
}
function bande(fin,nom) {
  return motif(1024,256,g=>{
    g.fillStyle=fin?'#153557':'#de5128';g.fillRect(0,0,1024,256);
    g.fillStyle='#fff1cb';
    for(let i=0;i<16;i+=2) {
      g.fillRect(i*64,0,64,fin?34:14);
      g.fillRect((i+1)*64,fin?222:242,64,fin?34:14);
    }
    if(fin) {
      g.font='900 110px system-ui';g.textAlign='center';
      g.fillText(nom.toUpperCase(),512,165,930);
    } else for(let i=0;i<5;i++){
      const x=102+i*205;
      g.beginPath();g.moveTo(x-72,55);g.lineTo(x,132);g.lineTo(x+72,55);
      g.lineTo(x+72,117);g.lineTo(x,194);g.lineTo(x-72,117);g.fill();
    }
  });
}
export function baliser(scene,sol) {
  const etapes=tournee.map((plan,i)=>{
    const g=new T.Group();
    scene.add(g);
    return {g,animer:construire(g,(x,z)=>solDuQuartier(plan,sol,x,z),plan,i)};
  });
  const soleil=scene.children.find(o=>o.isDirectionalLight&&o.castShadow);
  const blanc=soleil.color.clone(),force=soleil.intensity;
  let active=-2;
  function actualiser(t,e,alma,camera) {
    const i=e.phase==='reprise'?-1:e.etape;
    if(active!==i) {
      etapes.forEach(({g},j)=>{g.visible=i===j;});
      soleil.color.copy(blanc);
      if(i===3) soleil.color.setHex(0xff9f65);
      soleil.intensity=force*(i===3 ? .49 : 1);
      active=i;
    }
    if(i>=0) etapes[i].animer(t,e,alma,camera);
  }
  // Pendant le tout premier dessin, les groupes partagent les mêmes
  // programmes graphiques. Préparer aussi les étals hors du champ courant.
  actualiser.preparer=oui=>etapes.forEach(({g},i)=>{g.visible=oui||i===active;});
  return actualiser;
}
function construire(scene,sol,plan,numero) {
  const quartier=habiller(scene,sol,plan,numero);
  const lots=finitions(), fanions=[], toile=bande(false), cible=bande(true,plan.nom);
  for(const s of [...plan.stores,{x:0,z:49.4,demi:3.26,fin:true}]) {
    const y=sol(0,s.z), h=s.fin?3.77:2.81;
    const point=(k,a)=>[s.x+k*s.demi,y+a,s.z];
    for(const k of [-1,1]) {
      profil(lots.fer,point(k,-.12),point(k,h+.15),.085,.085,0x1e3854);
      profil(lots.fer,point(k,0),point(k,.29),.17,.17,0x284969);
      profil(lots.fer,point(k,h+.09),point(k,h+.23),.117,.117,0xffaf3e);
    }
    profil(lots.fer,point(-1,h),point(1,h),.07,.08,0xf2bc63);
    const geo=new T.PlaneGeometry(2*s.demi,1,24,4);
    geo.translate(0,-.5,0);
    const mat=new T.MeshStandardMaterial({map:s.fin?cible:toile,side:T.DoubleSide});
    const mesh=new T.Mesh(geo,mat);
    mesh.castShadow=mesh.receiveShadow=true;mesh.rotation.y=Math.PI;
    mesh.position.set(s.x,y+h,s.z);
    scene.add(mesh);
    if(!s.fin) fanions.push(mesh);
  }
  lots.fer.poser(scene);
  const mat=timbre();
  const points=plan.timbres.map((p,i)=>{
    const point=new T.Sprite(mat);
    point.position.set(p.x,p.vol?1.19:sol(p.x,p.z)+1.15,p.z);
    point.scale.setScalar(.54);scene.add(point);
    return {point,y:point.position.y};
  });
  const prise=new T.Vector3(), regard=new T.Vector3();
  return function animer(t,etat,alma,camera) {
    quartier(t,etat);
    for(const m of fanions) {
      // La toile se déploie après le passage de la coursière.
      const k=T.MathUtils.smoothstep(alma.z-m.position.z,.28,2.4);
      m.scale.y=.61+k*.97;
      m.rotation.x=.06*Math.sin(2.4*t+m.position.z);
    }
    points.forEach(({point,y},i)=>{
      point.visible=etat.phase==='course'&&!etat.pris.has(i);
      if (!point.visible) return;
      const p=plan.timbres[i];
      point.position.set(p.x,y+.063*Math.sin(3*t+i),p.z);
      // Dans le dernier mètre, le timbre quitte sa trajectoire pour flotter
      // en regard de la main tendue. Il reste visible jusqu'à la prise.
      const k=etat.cibleCourrier===i ? 1-T.MathUtils.smoothstep(p.z-etat.z,1.14,2.4) : 0;
      if(k>0) {
        regard.set(.38,-.16,.5).unproject(camera).sub(camera.position).normalize();
        prise.copy(camera.position).addScaledVector(regard,1.09);
        point.position.lerp(prise,k);
      }
      point.scale.setScalar(.44-.27*k);
    });
  };
}
