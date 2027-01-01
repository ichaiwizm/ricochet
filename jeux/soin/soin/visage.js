// Le visage : la forme de la peau, les oreilles, le cou, et la pâte pêche avec tout ce qui se voit dessus.
// Une seule définition de la forme sert au maillage, aux nappes et au doigt qui vise.
import * as T from 'three';
import { BRUIT, APPUI, appui, COTE } from './matiere.js';
import { ROUGEUR } from './gestes/rouleau.js';

const { sin, cos, PI, abs, exp, sqrt, min, max, pow, atan2, hypot } = Math;
const doux = (a, b, x) => { x = min(1, max(0, (x - a) / (b - a))); return x * x * (3 - 2 * x); };
export const PECHE = '#f0b096';

// --- La boule : ronde, un peu plus haute que large, pleine à hauteur de joues.
const Y0 = -.12, HAUT = 1.32, BAS = .865, FOND = .93, EX = 2.12;
const boule = (x, y) => {                                     // 0 au milieu, 1 au bord de la tête
  const w = 1 + .032 * exp(-(((y + .3) / .32) ** 2)), t = (y - Y0) / (BAS + (HAUT - BAS) * doux(-.6, .5, y));
  return pow(abs(x) / w, EX) + pow(abs(t), 2.08);
};
// --- Ce que les pouces ont ajouté : pommettes, creux des yeux, menton, coins de bouche, nez.
const bosse = (x, y, cx, cy, rx, ry) => exp(-(((x - cx) / rx) ** 2) - (((y - cy) / ry) ** 2));
const nez = (x, y) => {                                       // un oeuf posé, plus large et plus saillant en bas
  const v = (y + .03) / .124, u = x / (.09 * (1 - .13 * v)), d = hypot(u, v); if (d > 1.28) return 0;
  let h; if (d < .86) h = sqrt(1 - d * d); else { const t = (d - .86) / .42, a = 1 - t; h = .5103 * a * a * (1 + 2 * t) - 1.6853 * .42 * t * a * a; }
  return .17 * h * (1 - .2 * v);
};
const modele = (x, y) => {
  const a = abs(x);
  return .062 * bosse(a, y, .54, -.27, .27, .24) - .034 * bosse(a, y, .385, .1, .2, .15) + .02 * bosse(x, y, 0, -.72, .24, .14) - .014 * bosse(x, y, 0, -.54, .15, .055)
    - .007 * bosse(a, y, .15, -.39, .045, .05) + .012 * bosse(a, y, .385, .36, .2, .07) + .0045 * (sin(x * 5.3 + 1.3) * sin(y * 4.1 + .4) + .6 * sin(x * 7.9 - y * 6.7 + 2)) + nez(x, y);
};
const poids = z => doux(0, .3, z);
const plan = (x, y) => { const s = boule(x, y); return s >= 1 ? 0 : FOND * pow(1 - s, 1 / EX); };

/** Hauteur de la peau au point (x, y), zéro hors du visage. */
export const surface = (x, y) => { const z = plan(x, y); return z > 0 ? z + modele(x, y) * poids(z) : 0; };

// Normale exacte, y compris au bord où la hauteur devient verticale.
function normale(x, y, z0, n, e = 1e-3) {
  const bx = (boule(x + e, y) - boule(x - e, y)) / (2 * e), by = (boule(x, y + e) - boule(x, y - e)) / (2 * e), bz = Math.sign(z0) * EX / FOND * pow(abs(z0) / FOND, EX - 1);
  if (z0 <= 0) return n.set(bx, by, bz).normalize();
  const k = poids(z0), kk = (poids(z0 + e) - poids(z0 - e)) / (2 * e), q = bz / max(.2, 1 + modele(x, y) * kk);
  return n.set(bx - q * k * (modele(x + e, y) - modele(x - e, y)) / (2 * e), by - q * k * (modele(x, y + e) - modele(x, y - e)) / (2 * e), q).normalize();
}
/** Normale de la peau, adoucie à la taille d'un doigt. `n` facultatif évite de créer un vecteur. */
export const normaleFace = (x, y, n = new T.Vector3()) => normale(x, y, plan(x, y), n, .025);

// --- Le maillage : une nappe carrée enroulée depuis le bout du nez. Ses quatre coins finissent derrière la
// tête, sous les cheveux : ni pôle ni couture devant. Les nappes prennent exactement les mêmes points.
const N = 320, cache = {}; let points;
function modeler() {
  const w = N + 1, pos = new Float32Array(w * w * 3), nor = new Float32Array(w * w * 3), n = new T.Vector3();
  for (let j = 0, o = 0; j <= N; j++) for (let i = 0; i <= N; i++, o += 3) {
    const u = i / N * 2 - 1, v = j / N * 2 - 1, a = u * sqrt(1 - v * v / 2), b = v * sqrt(1 - u * u / 2), r = hypot(a, b), f = atan2(b, a), t = r * (1.104 + 1.496 * r * r);
    const dx = cos(f) * sin(t), dy = sin(f) * sin(t), dz = cos(t); let k = 1;
    for (let q = 0; q < 4; q++) k *= pow(boule(k * dx, Y0 + k * dy) + pow(abs(k * dz) / FOND, EX), -1 / 2.1);
    const x = k * dx, y = Y0 + k * dy, z0 = k * dz; normale(x, y, z0, n);
    pos.set([x, y, z0 > 0 ? z0 + modele(x, y) * poids(z0) : z0], o); nor.set([n.x, n.y, n.z], o);
  }
  return { pos: new T.BufferAttribute(pos, 3), nor: new T.BufferAttribute(nor, 3) };
}
/** devant : la moitié qui porte les couches ; sinon la tête entière. Les deux partagent leurs points. */
export function geoVisage(devant) {
  if (cache[!!devant]) return cache[!!devant];
  points ??= modeler(); const w = N + 1, pos = points.pos.array;
  const ix = [], garde = k => !devant || pos[k * 3 + 2] > -.09;
  for (let j = 0; j < N; j++) for (let i = 0; i < N; i++) {
    const a = j * w + i, b = a + 1, c = a + w, d = c + 1; if (!(garde(a) && garde(b) && garde(c) && garde(d))) continue;
    if ((i < N / 2) === (j < N / 2)) ix.push(a, b, d, a, d, c); else ix.push(a, b, c, b, d, c);   // diagonales symétriques autour du nez
  }
  const g = new T.BufferGeometry(); g.setAttribute('position', points.pos); g.setAttribute('normal', points.nor); g.setIndex(ix);
  return cache[!!devant] = g;
}

// --- La matière. Avec les couches c'est la peau du visage, sans elles la chair des oreilles, du cou et des mains.
const EMPREINTES = [[-.30, .62, .20, .4], [.22, .70, .17, -.5], [.02, .36, .15, 1.2], [-.70, .22, .16, .9], [.74, .20, .15, -.8], [.60, -.52, .19, -.6], [-.58, -.56, .18, .7], [-.22, -.70, .15, 1.4], [.24, -.74, .16, -1.1], [-.27, -.22, .13, .2], [.29, -.24, .13, -.3], [.86, -.2, .14, .1], [-.86, -.16, .14, -.2], [0, -.03, .11, .0]];
const nb = v => v.toFixed(3);
const PATE = /* glsl */`
const vec4 EMP[${EMPREINTES.length}]=vec4[${EMPREINTES.length}](${EMPREINTES.map(e => `vec4(${e.map(nb)})`).join(',')});
// Bruit à pente continue, tourné de travers : le commun laisse des lignes droites dans un reflet.
float bq(vec3 x){ vec3 i=floor(x), f=fract(x); f=f*f*f*(f*(f*6.-15.)+10.);
  return mix(mix(mix(ha(i),ha(i+vec3(1,0,0)),f.x),mix(ha(i+vec3(0,1,0)),ha(i+vec3(1,1,0)),f.x),f.y),mix(mix(ha(i+vec3(0,0,1)),ha(i+vec3(1,0,1)),f.x),mix(ha(i+vec3(0,1,1)),ha(i+vec3(1,1,1)),f.x),f.y),f.z); }
const mat3 BIAIS=mat3(.36,.48,-.8,-.8,.6,0.,.48,.64,.6);
float bosses(vec3 p){ p=BIAIS*p; return bq(p*3.1+3.)*.040+smoothstep(.28,.66,bq(p*5.2+9.))*.0080+bq(p*10.5)*.0038; }
// Les sillons d'un doigt : des boucles ovales et serrées, effacées par endroits. Rend la pente, pas la hauteur.
vec2 sillons(vec2 p, float flou){
  vec2 g=vec2(0.); float tord=br(vec3(p*5.,3.))*.05+br(vec3(p*13.,8.))*.008, use=.35+.65*smoothstep(.3,.62,br(vec3(p*6.5,21.)));
  for(int i=0;i<${EMPREINTES.length};i++){ vec4 e=EMP[i]; vec2 v=p-e.xy; if(dot(v,v)>e.z*e.z*2.6) continue;
    float c=cos(e.w), s=sin(e.w); vec2 q=vec2(c*v.x+s*v.y,(c*v.y-s*v.x)*.74); q.y+=q.x*q.x*1.6; float r=length(q)+1e-4, k=1.-smoothstep(e.z*.55,e.z*1.2,r);
    vec2 d=q/r; g+=vec2(c*d.x-s*d.y*.74,s*d.x+c*d.y*.74)*cos((r+tord)*225.)*k; }
  return g*use*flou; }
`;
const COUCHES = /* glsl */`
uniform sampler2D uC; vec4 couche(vec2 p){ return texture2D(uC,p/${COTE.toFixed(1)}+.5); }
vec2 ha2(vec2 p){ vec3 q=fract(vec3(p.xyx)*vec3(.1031,.103,.0973)); q+=dot(q,q.yzx+33.33); return fract((q.xx+q.yz)*q.zy); }
// La saleté : des boulettes de pâte brune écrasées au pouce. Elles rapetissent quand on les frotte.
float boulettes(vec2 p, float a){
  if(a<.02) return 0.; vec2 q=p*14.+.16*vec2(sin(p.y*47.+p.x*19.),sin(p.x*53.-p.y*23.)), c=floor(q); float h=0.; a+=.16*sin(q.x*1.9+q.y*.7)*sin(q.y*2.3-q.x*.9)*smoothstep(.02,.3,a); float boue=smoothstep(.03,1.02,a)*.24;
  for(int j=-1;j<2;j++) for(int i=-1;i<2;i++){ vec2 k=c+vec2(i,j), o=ha2(k+7.); float R=(.26+.44*ha2(k+31.).x)*smoothstep(.12,.8,a);
    vec2 v=(q-k-.18-.64*o)*vec2(1.,.8+.45*o.y); float d=dot(v,v)/(R*R+1e-4); if(d<1.){ float b=pow(1.-d*d,.62)*R*.8; h=max(h,b)+.22*min(h,b); } }
  return (boue+max(0.,h-.10)*smoothstep(.04,.2,boue)*.85)*.04; }
`;

function matierePeau(couches, o = {}) {
  const v = !!couches, m = new T.MeshPhysicalMaterial({ color: PECHE, roughness: .6, clearcoat: 1, clearcoatRoughness: .3, sheen: .4, sheenRoughness: .55, sheenColor: new T.Color('#ff9a7c'), ...o });
  m.onBeforeCompile = h => {
    Object.assign(h.uniforms, v ? { ...appui, uC: couches.texture } : {});
    h.vertexShader = h.vertexShader.replace('#include <common>', '#include <common>\nvarying vec3 vP;' + (v ? APPUI + COUCHES : ''))
      .replace('#include <beginnormal_vertex>', '#include <beginnormal_vertex>\n' + (v ? 'objectNormal=roulerNormale(position,objectNormal);' : ''))
      .replace('#include <begin_vertex>', '#include <begin_vertex>\nvP=position;' + (v ? 'if(position.z>0.) transformed+=normal*boulettes(position.xy,couche(position.xy).a); transformed=presser(transformed);' : ''));
    h.fragmentShader = h.fragmentShader.replace('#include <common>', '#include <common>\nvarying vec3 vP; uniform mat3 normalMatrix; float gEclat=0., gSale=0., gJoue=0., gPli=0.; vec3 gFilm=vec3(0.);' + BRUIT + PATE + (v ? 'uniform vec4 uAppui;' + ROUGEUR + COUCHES : ''))
      .replace('#include <color_fragment>', /* glsl */`#include <color_fragment>
        float tache=bq(BIAIS*vP*2.3); diffuseColor.rgb*=mix(vec3(.93,.89,.86),vec3(1.04,1.05,1.06),tache);
        ${v ? /* glsl */`
        float face=smoothstep(-.02,.06,vP.z); vec2 p=vP.xy; vec4 c=couche(p)*face; gEclat=smoothstep(.02,.75,c.b);
        float bord=(br(vP*6.)-.5)*.055+(br(vP*17.)-.5)*.018;
        gJoue=(1.-smoothstep(.175,.285,length(vec2(abs(p.x),p.y)-vec2(.55,-.25))+bord))*face;
        float vn=(p.y+.03)/.124, rn=length(vec2(p.x/(.09*(1.-.13*vn)),vn));
        gPli=exp(-pow((rn-1.08)/.12,2.))*step(.5,vP.z); float gNez=1.-smoothstep(.93,1.13,rn);
        diffuseColor.rgb=mix(diffuseColor.rgb,vec3(.90,.195,.185)*(.94+.12*tache),gJoue*.84);
        diffuseColor.rgb=mix(diffuseColor.rgb,vec3(.88,.225,.17)*(.94+.12*tache),gNez*.88);
        diffuseColor.rgb*=1.-vec3(.16,.30,.34)*exp(-pow((rn-1.1)/.13,2.))*step(.5,vP.z);            // le nez posé sur la joue
        float app=exp(-pow(length(p-uAppui.xy)/uAppui.z,2.)*1.2)*clamp(uAppui.w*6.,0.,1.)*face;
        diffuseColor.rgb=mix(diffuseColor.rgb,vec3(.93,.29,.21),app*.32);
        rougir(diffuseColor.rgb,vP);
        // l'ombre au pied des couches : tout autour, et plus longue à l'opposé de la lumière
        float o=0.; vec2 w=vec2(.026,0.); mat2 tour=mat2(.5,.866,-.866,.5);
        for(int i=0;i<6;i++){ vec4 l=couche(p+w), l2=couche(p+w*2.2); o+=smoothstep(.06,.5,max(l.r,l.g))*.11+smoothstep(.06,.5,max(l2.r,l2.g))*.06; w=tour*w; }
        for(int i=1;i<4;i++){ vec4 l=couche(p+vec2(-.024,.034)*float(i)); o+=smoothstep(.06,.5,max(l.r,l.g))*.12; }
        diffuseColor.rgb*=mix(vec3(1.),vec3(.52,.30,.28),clamp(o,0.,1.)*.85*face);
        // la saleté, son voile autour et son ombre de contact
        if(c.a>.01){ float hs=boulettes(p,c.a), hv=boulettes(p+vec2(-.011,.015),c.a); gSale=smoothstep(.0002,.0092,hs);
          diffuseColor.rgb*=mix(vec3(1.),vec3(.70,.50,.40),smoothstep(.05,.8,c.a)*.55);
          diffuseColor.rgb*=1.-vec3(.30,.38,.42)*smoothstep(0.,.014,hv)*(1.-gSale);
          diffuseColor.rgb=mix(diffuseColor.rgb,mix(vec3(.200,.086,.044),vec3(.150,.062,.030),smoothstep(.009,.020,hs))*(.8+.4*br(vP*26.)),gSale*.93); }
        gEclat*=1.-.55*gSale;
        diffuseColor.rgb*=mix(vec3(1.),vec3(1.02,.93,.89),gEclat);` : ''}`)
      .replace('#include <roughnessmap_fragment>', '#include <roughnessmap_fragment>\nroughnessFactor=mix(mix(.60,.42,gEclat),.72,gSale);')
      .replace('#include <normal_fragment_maps>', /* glsl */`{ const float e=.005; float b0=bosses(vP); vec3 g=vec3(bosses(vP+vec3(e,0,0))-b0,bosses(vP+vec3(0,e,0))-b0,bosses(vP+vec3(0,0,e))-b0)/e;
        float px=length(fwidth(vP.xy)); vec3 fin=vec3(sillons(${v ? 'vP.xy' : 'vP.xy*vec2(1.,1.)'},1.-smoothstep(.0085,.0165,px)),0.)*.18*smoothstep(.0,.35,${v ? 'vP.z' : '.2'});
        vec3 film=g*.45;
        ${v ? /* glsl */`
        vec2 p=vP.xy; float av=smoothstep(-.02,.06,vP.z);
        { vec2 q=p-uAppui.xy; float l=length(q)+1e-4, r=l/uAppui.z; vec2 creux=q/l*(3.2*r*exp(-1.6*r*r)-4.2*(r-1.35)*exp(-5.*(r-1.35)*(r-1.35)))*1.5*uAppui.w/uAppui.z*av; g.xy+=creux; film.xy+=creux; }
        float a=couche(p).a; if(a>.02){ const float s=.0045; float h0=boulettes(p,a); vec2 gs=vec2(boulettes(p+vec2(s,0),couche(p+vec2(s,0)).a)-h0,boulettes(p+vec2(0,s),couche(p+vec2(0,s)).a)-h0)/s*av; g.xy+=gs; film.xy+=gs; fin*=1.-gSale; }
        // le film d'eau : il arrondit la pâte, ondule, s'épaissit au bord et se brise en petits grains de lumière
        if(gEclat>.01){ const float s=.012; vec2 gb=vec2(couche(p+vec2(s,0)).b-couche(p-vec2(s,0)).b,couche(p+vec2(0,s)).b-couche(p-vec2(0,s)).b)/(2.*s); film.xy+=gb*.012*av;
          film+=(vec3(br(vP*9.),br(vP*9.+11.),br(vP*9.+23.))-.5)*.07;
          vec3 f=BIAIS*vP*150.; film+=(vec3(br(f),br(f+7.),br(f+19.))-.5)*.05*(1.-smoothstep(.003,.011,px)); }` : ''}
        gFilm=film; vec3 lisse=normal; normal=normalize(lisse-normalMatrix*(g*mix(1.,.6,gEclat)+fin*mix(1.,.4,gEclat))); gFilm=normalize(lisse-normalMatrix*film); }`)
      .replace('#include <clearcoat_normal_fragment_maps>', 'clearcoatNormal=normalize(mix(normal,gFilm,smoothstep(0.,.4,gEclat)));')
      .replace('#include <lights_physical_fragment>', '#include <lights_physical_fragment>\nmaterial.clearcoat=mix(.10,1.,gEclat)*(1.-.5*gSale); material.clearcoatRoughness=mix(.48,.26,gEclat);')
      // La lumière entre dans la pâte et ressort plus rouge, au bord de l'ombre et sur le contour.
      .replace('#include <lights_fragment_end>', /* glsl */`#include <lights_fragment_end>
        { float nv=clamp(dot(normal,geometryViewDir),0.,1.); vec3 chair=vec3(1.,.27,.13)*(1.-gSale);
        #if NUM_DIR_LIGHTS > 0
          float nl=dot(normal,directionalLights[0].direction), passe=smoothstep(-.55,.45,nl)*(1.-smoothstep(.0,.75,nl));
          reflectedLight.directDiffuse+=directionalLights[0].color*diffuseColor.rgb*chair*passe*.085;
          // le reflet large de la fenêtre dans le film d'eau, franc au milieu, en paillettes au bord
          if(gEclat>.01){ vec3 L=directionalLights[0].direction, R=reflect(-geometryViewDir,clearcoatNormal), A=normalize(cross(L,vec3(.25,1.,0.))), B=cross(A,L);
            vec3 f=BIAIS*vP*185.; float net=1.-smoothstep(.004,.013,length(fwidth(vP.xy)));
            vec2 q=vec2(dot(R,A),dot(R,B)); float d=pow(pow(abs(q.x)/.115,3.)+pow(abs(q.y)/.08,3.),.3333);
            float vitre=mix(1.-smoothstep(.75,1.35,d),smoothstep(0.,.12,br(f)-mix(-.12,1.02,smoothstep(.6,1.9,d))),net*.8)*step(0.,dot(R,L)), halo=exp(-dot(q,q)*12.)*max(0.,dot(R,L));
            reflectedLight.directSpecular+=directionalLights[0].color*(vitre*1.7+halo*.05)*gEclat*(1.-gSale)*(1.-gPli); }
        #endif
          reflectedLight.indirectDiffuse+=diffuseColor.rgb*chair*(pow(1.-nv,2.2)*.26+.03); }`);
  };
  m.customProgramCacheKey = () => 'visage' + v + !!o.vertexColors;
  return m;
}
/** La peau du visage, qui lit les couches : mousse, masque, éclat mouillé, saleté. */
export const peau = couches => matierePeau(couches);
/** La même pâte sans les couches, pour ce qui n'est pas soigné. */
export const chair = o => matierePeau(null, o);

// --- Oreilles et cou.
function tresse(f, nu, nv, retourne) {                        // grille fermée sur u, normales recousues
  const p = [], c = [], ix = [], w = nu + 1;
  for (let j = 0; j <= nv; j++) for (let i = 0; i <= nu; i++) { const q = f((i % nu) / nu, j / nv); p.push(q[0], q[1], q[2]); c.push(...(q[3] ?? [1, 1, 1])); }
  for (let j = 0; j < nv; j++) for (let i = 0; i < nu; i++) { const a = j * w + i, b = a + 1, d = a + w, e = d + 1; retourne ? ix.push(a, b, e, a, e, d) : ix.push(a, e, b, a, d, e); }
  const g = new T.BufferGeometry(); g.setAttribute('position', new T.Float32BufferAttribute(p, 3)); g.setAttribute('color', new T.Float32BufferAttribute(c, 3)); g.setIndex(ix); g.computeVertexNormals();
  const n = g.attributes.normal, s = new T.Vector3(), r = new T.Vector3();
  for (let j = 0; j <= nv; j++) { const a = j * w, b = a + nu; s.fromBufferAttribute(n, a).add(r.fromBufferAttribute(n, b)).normalize(); n.setXYZ(a, s.x, s.y, s.z); n.setXYZ(b, s.x, s.y, s.z); }
  for (const j of [0, nv]) { s.set(0, 0, 0); for (let i = 0; i < nu; i++) s.add(r.fromBufferAttribute(n, (j ? j - 1 : 1) * w + i)); s.normalize(); if (hypot(p[j * w * 3] - p[(j * w + 1) * 3], p[j * w * 3 + 1] - p[(j * w + 1) * 3 + 1]) < 1e-5) for (let i = 0; i <= nu; i++) n.setXYZ(j * w + i, s.x, s.y, s.z); }
  return g;
}
// Coupe de l'oreille, du fond du creux jusqu'au dos en passant par l'ourlet : [écart au centre, avancée].
const COUPE = new T.SplineCurve([[0, -.075], [.2, -.074], [.4, -.06], [.54, -.015], [.66, .052], [.79, .083], [.92, .062], [1, 0], [.94, -.07], [.7, -.12], [.35, -.135], [0, -.14]].map(p => new T.Vector2(...p)));
function oreille(cote) {
  const q = new T.Vector2(), ct = cos(.3), st = sin(.3);
  return tresse((u, v) => {
    COUPE.getPoint(v, q); const a = u * 2 * PI, c = cos(a), s = sin(a), r = max(0, q.x), creux = 1 - doux(.42, .72, r), dedans = v < .5 ? creux : 0;
    const large = .245 * (1 + .08 * s) * (1 + .02 * sin(a * 3 + 1)), haut = .315 * (1 - .05 * s * s * s);
    let x = c * r * large - (v < .5 ? .035 * (1 - r) : 0), y = s * r * haut + .012 * c * r, z = q.y * (1 + .12 * s) + .01 * sin(a * 2 + 1) * r;
    if (v < .5) z += .03 * exp(-(((r - .3) / .13) ** 2)) * exp(-(((c + .15) / .5) ** 2)) * (s > 0 ? 1 : .4);        // le petit pli du dedans
    const X = 1.045 + x * ct + z * st, Z = -.03 - x * st + z * ct; return [cote * X, -.035 + y + .03 * x, Z, [1 - .1 * dedans, 1 - .42 * dedans, 1 - .46 * dedans]];
  }, 72, 64, cote < 0);
}
const COU = new T.SplineCurve([[.31, -.8], [.285, -.92], [.275, -1.02], [.285, -1.13], [.33, -1.25], [.42, -1.38], [.5, -1.46]].map(p => new T.Vector2(...p)));
/** Les deux oreilles et le cou, en un groupe à poser dans la tête. */
export function tetePlus() {
  const m = chair({ vertexColors: true }), tout = new T.Group(), q = new T.Vector2(), pose = g => { const o = new T.Mesh(g, m); o.castShadow = o.receiveShadow = true; tout.add(o); };
  pose(oreille(1)); pose(oreille(-1));
  pose(tresse((u, v) => { COU.getPoint(v, q); const a = u * 2 * PI, o = doux(-1.12, -.86, q.y); return [q.x * sin(a), q.y, -.1 + q.x * .94 * cos(a), [1 - .12 * o, 1 - .32 * o, 1 - .36 * o]]; }, 64, 36, true));
  return tout;
}
