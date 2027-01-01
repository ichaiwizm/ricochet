import * as T from 'three';
import { graine } from './matieres.js';

// Éléments de charpente, toiles et fruits sont regroupés par forme.
// Une seule série d'instances est visible, même après plusieurs tournées.
export function habiller(scene,sol,plan,numero) {
  if(!numero) return ()=>{};
  const bois=0x985032, fer=0x233d55, lin=0xffefcf, pin=0xe0a766;
  const r=graine(709+numero);
  const boite=new T.BoxGeometry(), boule=new T.IcosahedronGeometry(.5,1);
  const fanal=new T.SphereGeometry(.5,12,8), feu=new T.SphereGeometry(.5,10,6);
  const lots=new Map(), pose=new T.Object3D();
  function piece(forme,c,x,y,z,l,h,p,a=0,b=0) {
    pose.position.set(x,y,z);pose.scale.set(l,h,p);pose.rotation.set(a,0,b);
    pose.updateMatrix();
    if(!lots.has(forme)) lots.set(forme,[]);
    lots.get(forme).push([pose.matrix.clone(),new T.Color(c)]);
  }
  const poutre=(...args)=>piece(boite,...args);
  function fil(a,b,teinte,d=.026) {
    const A=new T.Vector3(...a),B=new T.Vector3(...b);
    const u=B.clone().sub(A);
    pose.position.lerpVectors(A,B,.5);
    pose.scale.set(d,u.length(),d);
    pose.quaternion.setFromUnitVectors(new T.Vector3(0,1,0),u.normalize());
    pose.updateMatrix();
    lots.get(boite).push([pose.matrix.clone(),new T.Color(teinte)]);
  }
  function lanterne(x,y,z,k,c) {
    piece(fanal,c,x,y,z,k,k*1.22,k);
    for(const j of [-1,1]) {
      poutre(fer,x,y+j*k*.58,z,k*.5,k*.12,k*.5);
      poutre(0xffbf42,x,y+j*k*.42,z,k*.73,k*.034,k*.73);
    }
    poutre(0xc43133,x,y-k*.84,z,.032,k*.4,.032);
  }
  function arche(z,y,haut,c) {
    for(const k of [-1,1]) {
      poutre(c,k*4.22,y+haut/2-.4,z,.18,haut+1,.18);
      fil([k*4.22,y+haut-1,z],[k*3.2,y+haut,z],c,.13);
      poutre(pin,k*4.22,y+haut+.22,z,.215,.13,.215);
    }
    poutre(c,0,y+haut,z,9.1,.17,.22);
  }
  function etal(x,y,z) {
    const sens=Math.sign(x);
    poutre(bois,x,y+.48,z,.92,1,2.4);
    for(let i=0;i<6;i++) poutre(i%2?pin:0xc57942,x-sens*.46,y+.1+.155*i,z,.06,.134,2.3);
    for(const k of [-1,1]) poutre(bois,x,y+.98,z+k*1.18,1.08,.22,.07);
    for(let i=0;i<3;i++) {
      const t=z+.78*(i-1);
      poutre(pin,x,y+.98,t+.39,1,.21,.045);
      for(let j=0;j<21;j++) {
        const a=x+(j%5-2)*.157,b=t+((j/5|0)-1.5)*.15;
        piece(boule,[0xff891c,0xffd340,0xc84224][i],a,y+1.09+r()*.084,b,.17,.17,.17);
        if(j%4===0) piece(boule,0x457a39,a+.044,y+1.21,b,.135,.04,.063,0,.37);
      }
    }
  }
  if(plan.marche || plan.ponton) {
    // Même hauteur que le contact de paume de la prise, avec deux
    // passages ouverts autour du chargement qui occupe le milieu.
    for(let i=0;i<3;i++) {
      const z=1.23,x=(i-1)*.66;
      poutre(bois,x,.4,z,.63,.8,.39);
      for(let j=0;j<4;j++)poutre(j%2?pin:0xd08b4c,x,.13+j*.19,z-.21,.626,.158,.044);
      for(const k of [-1,1])poutre(lin,x+k*.24,.44,z,.058,.85,.53);
      poutre(pin,x,.842,z,.65,.065,.55);
    }
  }
  if(numero===1) {
    // Marché couvert au fond d'une rue. Les boutiques laissent respirer
    // une place centrale puis resserrent l'allée à la sortie.
    poutre(0xc99575,0,-1.2,17,9.4,2.38,74);
    for(let i=0;i<81;i++) {
      const z=-18+i*.9;
      for(let j=-4;j<=4;j++) {
        const c=[0xe6b586,0xf2cda5,0xeabf95][Math.floor(r()*3)];
        poutre(Math.abs(j)===3?0xb15b3c:c,j*.99,-.025,z,.982,.05,.891);
      }
    }
    for(const k of [-1,1]){
      for(let j=0;j<8;j++){
        const z=-13+j*8.6;
        if(j===3||j===6) continue;
        const mur=[0xd77947,0xffd294,0xf3ae77,0xe09853][j%4];
        poutre(mur,k*5.2,2.65,z,1.3,7.3,8.52);
        for(let l=-1;l<=1;l++) {
          const t=z+l*2.52;
          poutre(fer,k*4.53,1.41,t,.14,2.82,1.85);
          for(let m=-3;m<=3;m++){
            poutre(m%2?0x256e79:0x328797,k*4.42,1.25,t+.23*m,.08,2.47,.214);
          }
          poutre(lin,k*4.38,2.75,t,.26,.17,2.04);
        }
      }
      for(let j=0;j<4;j++)etal(k*3.94,0,45+2.55*j);
    }
    const couleurs=[0xda453c,0x007e81,0xdd8a17,0x5264ac];
    for(let i=0;i<11;i++) {
      const z=-12+5.6*i,y=sol(0,z),c=couleurs[i%4];
      arche(z,y,3.98,bois);
      for(const k of [-1,1]) {
        for(let j=0;j<10;j++) {
          const t=z+j*.48;
          const ton=j%2?lin:c;
          poutre(ton,k*2.85,y+3.46,t,3.52,.052,.485,0,k*.29);
          poutre(ton,k*1.17,y+2.85,t,.05,.31,.48);
          piece(boule,ton,k*1.17,y+2.7,t,.064,.24,.49);
        }
        if([0,2,4,7,9].includes(i)) etal(k*3.98,sol(k*3.98,z+1.8),z+1.8);
        fil([4.3*k,y+3.94,z],[k*1.2,y+3,z],bois,.08);
      }
      for(let j=-2;j<=2;j++) {
        const h=y+3.35+.14*Math.abs(j);
        poutre(fer,j*.47,(h+y+4)/2,z,.014,y+4-h,.014);
        piece(boule,j%2?0xf9bd29:0xf07826,j*.47,h,z,.23,.26,.23);
      }
    }
  } else if(numero===2) {
    // Pontons, mâts et grands focs triangulaires vus par-dessous.
    const voiles=[],teintes=[];
    function voile(a,b,c,ton) {
      voiles.push(...a,...b,...c);
      const couleur=new T.Color(ton);
      for(const m of [.91,1,.76])teintes.push(...couleur.clone().multiplyScalar(m).toArray());
      fil(a,b,lin);fil(a,c,lin);fil(c,b,lin);
    }
    for(let i=0;i<=12;i++){
      const z=-12+4.8*i,y=sol(0,z);
      const k=i%2?1:-1;
      poutre(bois,k*4.26,y+3.45,z,.17,8.9,.17);
      for(let j=0;j<4;j++)poutre(lin,k*4.26,y+1.17+j*.074,z,.21,.044,.21);
      const sommet=[k*4.25,y+7.82,z], coin=[k*4.2,y+1.12,z+4];
      voile(sommet,coin,[k*4.18,y+1.05,z+.19],i%3?lin:0x118dc1);
      voile(sommet,[-k*4.21,y+3.55,z+4.8],[k*1.5,y+3.31,z+3.35],i%2?0x399fc2:lin);
      fil(sommet,[-k*4.21,y+2.98,z-4.8],bois);
      for(let j=0;j<6;j++)fil([k*4.26,y+1.6+j*.4,z],[k*4.17,y+1.6+j*.4,z+.54],pin,.044);
    }
    const geo=new T.BufferGeometry();
    geo.setAttribute('position',new T.Float32BufferAttribute(voiles,3));
    geo.setAttribute('color',new T.Float32BufferAttribute(teintes,3));geo.computeVertexNormals();
    const m=new T.Mesh(geo,new T.MeshLambertMaterial({vertexColors:true,side:T.DoubleSide}));
    m.castShadow=true;scene.add(m);
    for(let i=0;i<288;i++) {
      const z=-17.875+i*.25;
      const ton=r()>.55?0xce935c:0xedbe84;
      if(z>33.75&&z<35.75) {
        for(const k of [-1,1])poutre(ton,k*3.1,-.068,z,2.07,.136,.241);
      } else {
        const bord=Math.abs(z-33.63)<.15||Math.abs(z-35.875)<.15;
        poutre(bord?0xff5421:ton,0,-.068,z,8.48,.136,.241);
      }
    }
    for(const k of [-1,1]){
      poutre(bois,k*3.97,-.23,17,.34,.34,70);
      for(let i=0;i<23;i++){
        const z=-16+i*3.18;
        poutre(bois,k*4.04,-.76,z,.27,3.55,.27);
        poutre(0x125e85,k*4.04,.99,z,.29,.26,.29);
        for(let j=0;j<4;j++) {
          const t=z+j*.795;
          const h=n=>.83-.22*Math.sin(n*Math.PI/4);
          fil([k*4.04,h(j),t],[k*4.04,h(j+1),t+.795],lin,.042);
        }
      }
    }
  } else {
    for(let i=0;i<11;i++) {
      const z=-12+i*5.7,y=sol(0,z);
      arche(z,y,4.35,0x8c2c32);
      for(let j=-6;j<=6;j++){
        const x=j*.63,h=y+3.22+x*x*.046;
        fil([x,y+4.35,z],[x,h,z],fer,.016);
        lanterne(x,h,z,j%3===0?.52:.32,[0xfc5927,0xfaaa29,0xffe786][(j+6+i)%3]);
      }
      for(const k of [-1,1]) {
        for(let j=0;j<7;j++){
          const x=k*(4.17-.09*r()),t=z+j*.82;
          piece(feu,0xffd056,x,y+.77,t,.065,.09,.065);
          fil([x,y+.77,t],[x,y+.77,t+.82],fer,.01);
        }
      }
    }
  }
  let guirlande;
  for(const [forme,pieces] of lots) {
    const lumineux=forme===fanal||forme===feu;
    const m=new T.InstancedMesh(forme,lumineux?new T.MeshBasicMaterial():new T.MeshLambertMaterial(),pieces.length);
    pieces.forEach(([mat,c],i)=>{m.setMatrixAt(i,mat);m.setColorAt(i,c);});
    if(forme===fanal)guirlande=m;
    m.castShadow=m.receiveShadow=!lumineux;
    scene.add(m);
  }
  // Les filets traversent le passage dans le même sens que la poussée.
  const filets=(plan.vent||[]).map(v=>{
    const mesh=new T.InstancedMesh(boite,new T.MeshBasicMaterial({
      color:0xd9fcff,transparent:true,opacity:.58,depthWrite:false,
    }),26);
    mesh.frustumCulled=false;
    scene.add(mesh);
    return {mesh,v};
  });
  const points=(plan.postes||[]).map((p,i)=>{
    const g=new T.Group();
    g.position.set(p.x,sol(p.x,p.z)+1.2,p.z);
    const couleur=new T.MeshLambertMaterial({color:0xff9f21});
    const centre=new T.Mesh(numero===1?boule:fanal,couleur);
    centre.scale.set(.42,numero===1 ? .44 : .59,.42);
    const halo=new T.Mesh(new T.TorusGeometry(.45,.028,8,36),new T.MeshBasicMaterial({color:0xffeb93}));
    g.add(halo,centre);
    if(numero===1) {
      const feuille=new T.Mesh(boule,new T.MeshLambertMaterial({color:0x398952}));
      feuille.position.set(.085,.225,0);feuille.scale.set(.24,.072,.126);feuille.rotation.z=.42;
      g.add(feuille);
    } else {
      const cercles=new T.InstancedMesh(new T.TorusGeometry(1,.044,6,24),new T.MeshLambertMaterial({color:0x90301e}),7);
      for(let j=0;j<7;j++){
        const s=(j-3)*.295;
        pose.position.set(0,.295*s,0);pose.scale.setScalar(.212*Math.sqrt(1-s*s));
        pose.rotation.set(Math.PI/2,0,0);pose.updateMatrix();cercles.setMatrixAt(j,pose.matrix);
      }
      g.add(cercles);
      const embout=new T.Mesh(new T.CylinderGeometry(.104,.104,.064,12),new T.MeshLambertMaterial({color:fer}));
      embout.position.y=.292;g.add(embout);
      const bas=embout.clone();bas.position.y=-.292;g.add(bas);
    }
    scene.add(g);
    return {g,halo,centre,i,base:g.position.y};
  });
  let allume=-1;
  return (t,e)=>{
    if(guirlande && allume!==e.postes){
      allume=e.postes;
      lots.get(fanal).forEach(([mat,c],i)=>{
        const actif=mat.elements[14]<(allume===3?Infinity:plan.postes[allume].z);
        guirlande.setColorAt(i,actif?c:new T.Color(0x92566a));
      });
      guirlande.instanceColor.needsUpdate=true;
    }
    for(const {mesh,v} of filets){
      mesh.visible=e.z>v.de-10 && e.z<v.a+2;
      if(!mesh.visible)continue;
      for(let j=0;j<mesh.count;j++){
        const z=v.de+(v.a-v.de)*((j*.618)%1);
        const x=(((j*.337+t*Math.abs(v.force)*.22)%1)-.5)*9*Math.sign(v.force);
        pose.position.set(x,sol(0,z)+.35+(j*.243%1)*2.1+.08*Math.sin(5*t+j),z);
        pose.rotation.set(0,.035,.063*Math.cos(t*4+j));
        pose.scale.set(.16+.27*(j%3),.015,.013);
        pose.updateMatrix();mesh.setMatrixAt(j,pose.matrix);
      }
      mesh.instanceMatrix.needsUpdate=true;
    }
    for(const {g,halo,centre,i,base} of points) {
      const fait=i<e.postes;
      g.visible=!fait||numero===3;
      const lever=fait && i===e.postes-1 ? T.MathUtils.smoothstep(.95-e.reaction,0,.68) : 1;
      g.position.y=base+.08*Math.sin(3*t+i)+(fait?1.6*lever:0);
      halo.visible=i===e.postes;
      halo.scale.setScalar(1+.084*Math.sin(6*t));
      centre.material.color.setHex(numero===1 ? (i?0xffdb14:0xff8214) : 0xf57828);
      centre.material.emissive.setHex(fait?0xffb620:i===e.postes?0x743006:0x110a00);
    }
  };
}
