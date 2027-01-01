import * as THREE from 'three';
import { graine, SOLEIL, tour } from './atelier.js';
import { ABRI, DIGUE, HOULE, NIVEAU, PHARE } from './houle.js';

function nappe() {
  // La finesse des mailles décroît au large, loin de toutes les trajectoires.
  function axe(debut, fin) {
    const v = [];
    for (let x = debut; x < fin; x += .84) v.push(x);
    for (let pas = .84; v[0] > -530 || v[v.length-1] < 530; pas *= 1.078) {
      v.unshift(v[0] - pas);
      v.push(v[v.length-1] + pas);
    }
    return v;
  }
  const X = axe(-68, 16), Z = axe(-30, 78);
  const pts = [], indices = [];
  for (let j = 0; j < Z.length; j++) {
    for (let i = 0; i < X.length; i++) {
      const k = j * X.length + i;
      pts.push(X[i], NIVEAU, Z[j]);
      if (i && j) indices.push(k-X.length-1, k-1, k, k-X.length-1, k, k-X.length);
    }
  }
  const geo = new THREE.BufferGeometry();
  geo.setAttribute('position', new THREE.Float32BufferAttribute(pts,3));
  geo.setIndex(indices);
  return geo;
}

// Pentes des petites rides et hauteur de leur crête dans une tuile périodique.
// Les mipmaps limitent le scintillement parasite au ras de l’horizon.
function clapot() {
  const n = 128, r = graine(218);
  const a = new Uint8Array(n*n*4);
  const harmoniques = [[2,5],[4,2],[5,11],[6,-4],[7,15],[-3,18],[13,7],[10,23],[16,-8],[9,27],[21,13]];
  const ondes = harmoniques.map(([x,z]) => [x,z,r()*tour, 1/Math.hypot(x,z)]);
  const coder = v => Math.round(THREE.MathUtils.clamp(127.5 + 44*v, 0, 255));
  for (let j=0; j<n; j++) for (let i=0; i<n; i++) {
    let px = 0, pz = 0, cr = 0;
    for (const [x,z,phase,k] of ondes) {
      const phi = (i*x + j*z)*tour/n + phase;
      const cos = Math.cos(phi)*k;
      px += x*cos;
      pz += z*cos;
      cr += Math.sin(phi)*k*6;
    }
    a.set([coder(px),coder(pz),coder(cr),Math.floor(256*r())], 4*(j*n+i));
  }
  const tex = new THREE.DataTexture(a, n, n, THREE.RGBAFormat);
  tex.wrapS = tex.wrapT = THREE.RepeatWrapping;
  tex.minFilter = THREE.LinearMipmapLinearFilter;
  tex.magFilter = THREE.LinearFilter;
  tex.generateMipmaps = true;
  tex.needsUpdate = true;
  return tex;
}

const sommet = `
  uniform float t;
  uniform vec4 ondes[NB_ONDES];
  uniform float phases[NB_ONDES];
  uniform vec3 abri;
  varying vec3 monde;
  varying vec2 pente;
  varying float force;
  varying float arrivee;
  void main() {
    monde = (modelMatrix*vec4(position,1.)).xyz;
    force = mix(abri.z, 1., smoothstep(abri.x,abri.y,-position.x));
    arrivee = 0.;
    float d = length(position.xz-cameraPosition.xz);
    pente = vec2(0.);
    for (int i=0; i<NB_ONDES; ++i) {
      vec4 onde = ondes[i];
      float phase = dot(onde.xy, position.xz) - t * onde.z + phases[i];
      float a = onde.w * force * (1.-smoothstep(98.,216.,d));
      pente += onde.xy * (a*cos(phase));
      monde.y += a * sin(phase);
      if (i == 0) arrivee = sin(phase);
    }
    gl_Position = projectionMatrix * viewMatrix * vec4(monde,1.);
  }
`;

const surface = `
  uniform float t;
  uniform vec3 soleil;
  uniform float soir;
  uniform sampler2D rides;
  uniform vec4 digue;
  uniform vec2 phare;
  uniform vec4 bateaux[NB_BATEAUX];
  varying vec3 monde;
  varying vec2 pente;
  varying float force;
  varying float arrivee;

  // Distance au parement à hauteur d’eau, d’après les socles et les
  // pontons du village. Le creux du saut demeure ouvert entre les piles.
  float rectangle(vec2 p, vec4 boite) {
    vec2 d = max(boite.xy-p, p-boite.zw);
    return length(max(d,vec2(0.))) + min(0.,max(d.x,d.y));
  }
  float pierre(vec2 p) {
    float q = min(rectangle(p,vec4(-4.56,-20.,4.56,33.84)),rectangle(p,vec4(-4.56,35.66,4.56,55.)));
    q = min(q,rectangle(p,vec4(-13.1,-20.4,-4.83,-5.7)));
    q = min(q,rectangle(p,vec4(-14.38,1.86,-4.84,13.18)));
    q = min(q,rectangle(p,vec4(-15.73,17.73,-4.87,28.76)));
    return min(q,rectangle(p,vec4(-12.43,40.86,-4.88,54.44)));
  }
  float bois(vec2 p) {
    float d = rectangle(p,vec4(-18.49,-14.30,-12.97,-12.20));
    d = min(d,rectangle(p,vec4(-18.68,7.725,-14.18,9.755)));
    d = min(d,rectangle(p,vec4(-18.72,20.29,-15.54,22.27)));
    return min(d,rectangle(p,vec4(-18.78,46.505,-12.3,49.075)));
  }

  void main() {
    vec2 p = monde.xz;
    vec3 regard = cameraPosition - monde;
    float distanceOeil = length(regard);
    vec3 vue = regard / distanceOeil;
    vec2 loin = -vue.xz / max(.001,length(vue.xz));
    float ouest = dot(loin,normalize(soleil.xz));
    vec4 a = texture2D(rides, p*.089 - t*vec2(.039,.061));
    vec4 b = texture2D(rides, p*.161 - t*vec2(.081,.037) + a.rg*.015);
    vec4 banc = texture2D(rides,p*.009 - t*vec2(.002,.003));
    vec2 fin = (.33*(a.rg-.5)+.19*(b.gr-.5)) * (.56 + .44*force);
    vec2 derivee = pente + fin;
    vec3 normale = normalize(vec3(-derivee.x,1.,-derivee.y));
    float creux = clamp(.52 + 1.22*dot(derivee,loin) + .21*(banc.g-.5),0.,1.);
    float trait = smoothstep(.57,.72,creux);
    vec3 eau = mix(vec3(.004,.091,.41),vec3(.018,.285,.78),creux);
    eau += vec3(.015,.056,.105) * trait * (.25+.75*a.b);
    eau += vec3(.002,.02,.031)*(banc.r-.4);

    // Les hauts-fonds et les couronnes d’écume suivent le contour de la digue.
    vec2 quai = p - digue.xy;
    float rocher = length(quai/digue.zw);
    float ecart = rocher + .108*(a.b-.5) + .09*(banc.b-.5);
    float peuProfond = max(1.-smoothstep(1.02,1.97,rocher), .62*(1.-force));
    eau = mix(eau,vec3(.008,.388,.471),peuProfond*(.32+.58*banc.g));
    float anneau = 1.11 - .045*arrivee;
    float ecume = (1.-smoothstep(.032,.13,abs(ecart-anneau))) * (.31+.68*b.b);
    float ombre = (1.-smoothstep(1.,1.43,rocher))*.58;

    if (p.x > -24. && p.x < 9. && p.y > -25. && p.y < 60.) {
      float dist = pierre(p);
      float pointe = max(0.,arrivee);
      float bordure = .065 + .35*pointe + .21*a.g;
      float mousse = 1.-smoothstep(.032,bordure,dist);
      ecume = max(ecume,mousse*(.18+.53*pointe)*(.43+.67*b.b));
      ombre = max(ombre,.57*(1.-smoothstep(.12,1.86,dist)));
      ombre = max(ombre,.64*(1.-smoothstep(-.22,.53,bois(p-vec2(.48,-.33)))));
    }

    // Reflet fragmenté du phare. La hauteur apparente s’obtient en prolongeant
    // le rayon de la caméra dans le miroir horizontal.
    float hauteurEau = max(.3, cameraPosition.y - monde.y);
    vec2 cible = phare - p;
    float profondeur = dot(cible,loin);
    float largeur = dot(cible,vec2(-loin.y,loin.x)) + 6.*derivee.x + (a.b-.5)*1.5;
    float y = profondeur * hauteurEau / max(.1,length(regard.xz));
    float reflet = (1.-smoothstep(1.1,2.4,abs(largeur))) * smoothstep(1.,3.,y)
      * (1.-smoothstep(12.,15.,y)) * smoothstep(.57,.86,a.g);
    vec3 tour = mix(vec3(.74,.67,.59),vec3(.72,.12,.08),step(7.,y)*(1.-step(9.,y)));
    eau = mix(eau,tour,.24*reflet);

    // Les voiliers transmettent cap et taille à la mer. Chaque sillage
    // s’ouvre en V derrière sa coque et s’efface en quelques longueurs.
    for (int i=0; i<NB_BATEAUX; ++i) {
      vec4 voilier = bateaux[i];
      vec2 delta = (p - voilier.xy)/voilier.w;
      if (dot(delta,delta)<256.) {
        vec2 cap = vec2(cos(voilier.z),-sin(voilier.z));
        float arriere = -dot(cap,delta);
        float bord = abs(dot(vec2(-cap.y,cap.x),delta));
        float coque = length(vec2((arriere+.23)*.29,bord*.8));
        ombre = max(ombre,.69*(1.-smoothstep(.52,1.46,coque)));
        float vague = abs(bord-.89-.21*arriere-(a.g-.5)*.51);
        float reste = smoothstep(-1.3,1.3,arriere)*(1.-smoothstep(2.,14.,arriere));
        float mousse = reste*(1.-smoothstep(.03,.51,vague));
        mousse += .71*(1.-smoothstep(.02,.23,abs(coque-.87)));
        ecume = max(ecume,mousse*(.18+.8*a.b));
      }
    }
    eau = mix(eau,vec3(.006,.047,.127),ombre);
    eau = mix(eau,vec3(.67,.89,.99),clamp(ecume,0.,1.));
    float air = smoothstep(68.,357.,distanceOeil);
    eau = mix(eau,vec3(.155,.351,.668),air*.73);
    eau = mix(eau,vec3(.31,.544,.835),smoothstep(222.,456.,distanceOeil)*.64);

    // Une traînée dans la direction du soleil, de petits éclats ailleurs.
    float axe = pow(max(ouest,0.),12.);
    float halo = pow(max(ouest,0.),7.) * smoothstep(20.,160.,distanceOeil);
    float lobe = max(0.,dot(soleil,reflect(-vue,normale)));
    float etincelle = smoothstep(.902,.995,lobe);
    float pic = a.r*.41 + b.b*.36 + a.a*.23;
    float scintille = smoothstep(.659 - .08*axe,.726 - .09*axe,pic);
    float crans = smoothstep(.28,.65,b.a) * smoothstep(.43,.87,banc.b);
    float eclat = etincelle*1.6 + scintille*(1.07 + 2.*axe);
    eclat += axe*pow(max(0.,a.g),5.)*(.44 + 2.45*crans);
    eau += vec3(1.,.839,.616) * (eclat + .071*halo + .19*axe*air);
    float paillette = smoothstep(.53,.69,b.g) * smoothstep(.50,.66,a.r);
    float ridesAuLarge=sin(p.x*4.+p.y*9.+t*.73)*sin(p.x*2.1-p.y*8.-t*.31);
    float eblouissement=smoothstep(.78,.97,ridesAuLarge)*smoothstep(24.,74.,distanceOeil);
    eau += vec3(1.,.92,.8)*(paillette*(1.2+axe)+eblouissement*(.24+.56*axe)*(1.-smoothstep(80.,225.,distanceOeil)));
    eau=mix(eau,eau*vec3(.66,.32,.54)+vec3(.16,.034,.036)*axe,soir);
    gl_FragColor = vec4(eau,1.);
    #include <colorspace_fragment>
  }
`;

export function deplierLaMer(scene, bateaux) {
  const uniforms = {
    soir:{ value:0 }, soleil: { value: SOLEIL },
    rides: { value: clapot() },
    t: { value: 0 },
    ondes: { value: HOULE.map(o => new THREE.Vector4(o.x,o.z,o.w,o.a)) },
    phases: { value: new Float32Array(HOULE.map(o => o.phase)) },
    abri: { value: new THREE.Vector3(ABRI.bord,ABRI.large,ABRI.minimum) },
    phare: { value: new THREE.Vector2(PHARE.x,PHARE.z) },
    digue: { value: new THREE.Vector4(DIGUE.x,DIGUE.z,DIGUE.rayonX,DIGUE.rayonZ) },
    bateaux: { value: bateaux },
  };
  const mer = new THREE.Mesh(nappe(), new THREE.ShaderMaterial({
    uniforms,
    defines: { NB_ONDES: HOULE.length, NB_BATEAUX: bateaux.length },
    vertexShader: sommet,
    fragmentShader: surface,
    fog: false,
  }));
  mer.name = 'Houle, reflets et ressac';
  scene.add(mer);
  return (t,soir) => { uniforms.t.value=t; uniforms.soir.value=soir; };
}
