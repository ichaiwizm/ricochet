// Les cheveux : des colombins de pâte brune posés un par un depuis la raie, puis lissés au pouce dans le sens de la mèche.
import * as T from 'three';
import { mergeGeometries } from 'three/addons/utils/BufferGeometryUtils.js';
import { pate } from './matiere.js';
import { surface } from './visage.js';

const { sin, cos, PI, abs, exp, sqrt, max, min, pow, round } = Math, V = (x, y, z) => new T.Vector3(x, y, z);
const BRUN = '#40201c', CENTRE = V(0, .15, -.35);

// Une mèche. Chaque noeud : x, y, z, demi-largeur, demi-épaisseur. `sillons` : [angle, dérive, creux, début, fin], angle 0 vers l'extérieur.
function meche(noeuds, o = {}) {
  const { n = 110, m = 44, sillons = [], bosse = .05, k = 0, vers, rond = [.1, .1], onde = 0, pas = 1 } = o;
  const libre = p => vers ? vers(p) : V(p.x - CENTRE.x, (p.y - CENTRE.y) * .5, p.z - CENTRE.z + .35);
  const brut = new T.CatmullRomCurve3(noeuds.map(p => V(...p)), false, 'centripetal'), noter = t => brut.getUtoTmapping(t); let c = brut;
  if (onde) { const l = c.getLength(), q = []; for (let i = 0; i <= 40; i++) { const t = i / 40, p = c.getPointAt(t), tan = c.getTangentAt(t), b = V(0, 0, 0).crossVectors(tan, libre(p)).normalize(), f = t * l / pas * 2 * PI + k, a = onde * min(1, t * 6, (1 - t) * 8); q.push(p.clone().addScaledVector(b, a * sin(f)).addScaledVector(libre(p).normalize(), a * .45 * (1 + cos(f)))); } c = new T.CatmullRomCurve3(q, false, 'centripetal'); }
  const P = c.getSpacedPoints(n), long = c.getLength(), pos = [], fil = [], ix = [], w = m + 1;
  const taille = t => { const u = noter(t) * (noeuds.length - 1), i = min(noeuds.length - 2, u | 0), f = u - i, g = f * f * (3 - 2 * f); return [3, 4].map(j => noeuds[i][j] + (noeuds[i + 1][j] - noeuds[i][j]) * g); };
  for (let j = 0; j <= n; j++) {
    const t = j / n, p = P[j], tan = c.getTangentAt(t), d = libre(p);
    const N = d.addScaledVector(tan, -d.dot(tan)).normalize(), B = V(0, 0, 0).crossVectors(tan, N);
    const a0 = min(1, t / rond[0]), a1 = min(1, (1 - t) / rond[1]), bout = sqrt(max(1e-6, 1 - (1 - a0) ** 2)) * sqrt(max(1e-6, 1 - (1 - a1) ** 2));
    let [L, E] = taille(t); L *= bout * (1 + bosse * sin(t * long * 5.6 + k)); E *= bout * (1 + bosse * .8 * sin(t * long * 5.6 + k + .9));
    for (let i = 0; i <= m; i++) {
      const a = i / m * 2 * PI, ca = cos(a), sa = sin(a); let r = 1;
      for (const [s, der, creux, de, a2] of sillons) { let q = a - s - der * t - .07 * sin(t * long * 3.1 + s * 3 + k); q -= 2 * PI * round(q / 2 / PI); r -= creux * exp(-((q / .24) ** 2)) * T.MathUtils.smoothstep(t, de, de + .16) * (1 - T.MathUtils.smoothstep(t, a2 - .2, a2)); }
      const x = Math.sign(sa) * pow(abs(sa), .88) * L * r, y = Math.sign(ca) * pow(abs(ca), .88) * E * r;
      pos.push(p.x + B.x * x + N.x * y, p.y + B.y * x + N.y * y, p.z + B.z * x + N.z * y); fil.push(sa * L, t * long, k + noeuds[0][0]);
    }
  }
  lisser(pos, w, n, P);
  for (let j = 0; j < n; j++) for (let i = 0; i < m; i++) { const a = j * w + i, b = a + 1, e = a + w, f = e + 1; ix.push(a, b, f, a, f, e); }
  return fermer(pos, fil, ix, m, n);
}
// Dans un virage serré, la pâte se tasse au lieu de se replier : on adoucit en long les seules lignes qui reculent.
function lisser(pos, w, n, P) {
  const pli = new Float32Array(pos.length / 3);
  for (let tour = 0; tour < 14; tour++) {
    let reste = 0; pli.fill(0);
    for (let j = 1; j < n - 1; j++) { const tx = P[j + 1].x - P[j].x, ty = P[j + 1].y - P[j].y, tz = P[j + 1].z - P[j].z, l2 = tx * tx + ty * ty + tz * tz;
      for (let i = 0; i < w; i++) { const a = (j * w + i) * 3, b = a + w * 3; if ((pos[b] - pos[a]) * tx + (pos[b + 1] - pos[a + 1]) * ty + (pos[b + 2] - pos[a + 2]) * tz < l2 * .22) { reste++; for (let q = -7; q <= 8; q++) for (let u = -2; u <= 2; u++) { const jj = j + q, ii = (i + u + w - 1) % (w - 1); if (jj < 2 || jj > n - 2) continue; const z = jj * w + ii, f = (1 - abs(q - .5) / 8.5) * (1 - abs(u) / 3); if (f > pli[z]) pli[z] = f; } } } }
    if (!reste) return;
    for (let j = 0; j <= n; j++) pli[j * w + w - 1] = pli[j * w];
    for (let k = 0; k < 8; k++) for (let j = 2; j <= n - 2; j++) for (let i = 0; i < w; i++) { const z = j * w + i, f = pli[z] * .5; if (f) for (let c = 0; c < 3; c++) { const a = z * 3 + c; pos[a] += f * ((pos[a - w * 3] + pos[a + w * 3]) / 2 - pos[a]); } }
  }
}
function fermer(pos, fil, ix, m, n) {                           // normales continues au raccord du tour
  const g = new T.BufferGeometry(); g.setAttribute('position', new T.Float32BufferAttribute(pos, 3)); g.setAttribute('fil', new T.Float32BufferAttribute(fil, 3)); g.setIndex(ix); g.computeVertexNormals();
  const N = g.attributes.normal, w = m + 1; for (let j = 0; j <= n; j++) { const a = j * w, b = a + m, v = V(N.getX(a) + N.getX(b), N.getY(a) + N.getY(b), N.getZ(a) + N.getZ(b)).normalize(); N.setXYZ(a, v.x, v.y, v.z); N.setXYZ(b, v.x, v.y, v.z); }
  return g;
}
// Un fond plein sous les mèches : aucun jour possible entre elles.
function fond(x, y, z, cx, cy, cz) {
  const m = 56, n = 40, pos = [], fil = [], ix = [], w = m + 1;
  for (let j = 0; j <= n; j++) for (let i = 0; i <= m; i++) { const a = i / m * 2 * PI, b = PI * (j / n - .5) * .999, px = cos(b) * sin(a), py = sin(b); pos.push(cx + x * px, cy + y * py, cz + z * cos(b) * cos(a)); fil.push(px, py, 0); }
  for (let j = 0; j < n; j++) for (let i = 0; i < m; i++) { const a = j * w + i, b = a + 1, e = a + w, f = e + 1; ix.push(a, b, f, a, f, e); }
  return fermer(pos, fil, ix, m, n);
}

// Les mèches du front suivent la peau : z est mesuré depuis elle, jamais dedans.
const front = p => V(p.x * .55, max(0, p.y) * .35, 1);
const poser = (s, l) => { let z = l.map(([x, y]) => max(.12, surface(max(.02, x * .9), min(y, 1.1) * .94))); for (let k = 0; k < 3; k++) z = z.map((v, i) => max(v * .97, (z[max(0, i - 1)] + 2 * v + z[min(z.length - 1, i + 1)]) / 4)); return l.map(([x, y, dz, L, E], i) => [s * x, y, z[i] + dz, L, E]); };

function cote(s) {                                             // s = 1 à droite, -1 à gauche ; les deux côtés ne sont pas jumeaux
  const g = s > 0, k = g ? 0 : 1.7, d = g ? 0 : .05, S = l => l.map(([x, y, z, L, E]) => [s * x, y, z, L, E]);
  // les sillons se donnent en angle vers le milieu du visage : on les retourne d'un côté sur l'autre
  const R = l => l.map(([a, b, ...r]) => [s * a, s * b, ...r]);
  return [
    // la grosse mèche qui encadre le front et finit en boule devant la tempe
    meche(poser(s, [[-.08, 1.05, .05, .17, .15], [.14, 1.09, .06, .195, .165], [.35, 1.01 + d * .4, .06, .2, .18], [.54, .86 + d * .2, .06, .185, .17], [.69, .73 + d * .4, .06, .185, .17], [.84, .575, .06, .18, .16], [.94, .42 - d * .5, .06, .155, .15], [.985, .24 - d, .06, .11, .115]]), { n: 130, m: 52, k, onde: .042, pas: .6, bosse: .03, vers: front, rond: [.12, .16], sillons: R([[.55, .35, .2, .15, .95], [-.55, .25, .17, .02, .8]]) }),
    // celle de derrière, entre le front et le bandeau
    meche(S([[.1, 1.1, .42, .1, .1], [.36, 1.09, .43, .13, .13], [.61, .94, .42, .14, .14], [.79, .73, .4, .14, .14], [.91, .5, .36, .12, .13], [.95, .32, .32, .1, .11]]), { n: 90, m: 36, k: k + 2, onde: .03, pas: .5, bosse: .03, vers: front, sillons: R([[.2, .3, .13, .1, .9], [-.7, .2, .1, .2, .9]]) }),
    // la grande masse du dehors, de la raie jusqu'à l'épaule
    meche(S([[.03, 1.47, -.42, .2, .2], [.3, 1.58, -.44, .26, .24], [.72, 1.42 + d, -.46, .29, .26], [1.04, 1.06, -.46, .29, .26], [1.17, .68, -.47, .27, .26], [1.36, .28, -.54, .29, .28], [1.55, -.1 - d, -.5, .32, .3], [1.5, -.48, -.41, .31, .29], [1.4, -.82 - d, -.44, .29, .27], [1.49, -1.18, -.46, .32, .3], [1.6, -1.55, -.5, .32, .3], [1.44, -2.0, -.58, .25, .25], [1.4, -2.25, -.6, .16, .16]]), { n: 210, m: 56, k, onde: .07, pas: .98, bosse: .035, rond: [.05, .07], sillons: R([[.45, .5, .2, .05, .6], [-.5, -.5, .19, .2, 1.05], [1.1, .4, .17, .42, 1.1], [-1.3, .3, .1, 0, .5]]) }),
    // la mèche qui sort de derrière l'oreille et passe devant
    meche(S([[1.0, .2, -.8, .2, .2], [1.12, -.12, -.6, .24, .23], [1.2, -.42, -.38, .26, .26], [1.13, -.74 - d, -.28, .25, .24], [1.0, -1.05, -.36, .24, .23], [1.12, -1.36, -.46, .27, .25], [1.2, -1.7 + d, -.62, .23, .22], [1.12, -2.05, -.68, .17, .17]]), { n: 150, m: 48, k: k + .8, onde: .055, pas: .95, bosse: .045, sillons: R([[.3, -.6, .2, .1, .95], [-.6, .5, .18, .25, 1.05], [1.2, .3, .1, .3, .9]]) }),
    // deux masses plus au fond, de la joue à la nuque
    meche(S([[.8, .1, -.75, .26, .22], [1.0, -.4, -.6, .27, .24], [.84, -.78, -.5, .26, .25], [.66, -1.12 - d, -.64, .26, .24], [.88, -1.5, -.74, .28, .24], [.8, -2.1, -.76, .2, .2]]), { n: 110, m: 40, k: k + 2.4, bosse: .045, sillons: R([[.2, .4, .15, .05, 1], [-.7, -.3, .12, .2, 1.05]]) }),
    meche(S([[.42, .0, -.9, .3, .22], [.52, -.6, -.78, .31, .22], [.4, -1.1, -.76, .31, .22], [.52, -1.6, -.8, .31, .22], [.45, -2.15, -.8, .24, .2]]), { n: 90, m: 36, k: k + 4, sillons: R([[.1, .5, .15, .05, 1], [-.8, 0, .12, .1, 1.05]]) }),
  ];
}

// Le balancement : les pointes traînent un peu derrière la tête. Les racines ne bougent jamais.
const BALANCE = /* glsl */`uniform vec3 uBal;\nvec3 balancer(vec3 p){ float h=clamp((.35-p.y)/2.4,0.,1.); h*=h; p.x+=(uBal.x+uBal.z*sin(p.y*2.2+p.x))*h; p.z+=uBal.y*h; return p; }`;

export function cheveux() {
  const g = new T.Group(), bal = { value: new T.Vector3() };
  const m = pate(BRUN, { roughness: .5, clearcoat: .2, clearcoatRoughness: .42, sheen: .25, sheenColor: new T.Color('#a85a42'), grain: .55 }), avant = m.onBeforeCompile;
  m.onBeforeCompile = (h, r) => {
    avant(h, r); h.uniforms.uBal = bal;
    h.vertexShader = h.vertexShader.replace('varying vec3 vP;', 'varying vec3 vP; attribute vec3 fil; varying vec3 vFil; varying vec3 vBx;' + BALANCE).replace('vP = position;', 'vP = position; vFil = fil; transformed = balancer(transformed);');
    // stries du peigne, fines, dans le sens de la mèche ; elles s'effacent avant de scintiller
    h.fragmentShader = h.fragmentShader.replace('varying vec3 vP;', 'varying vec3 vP; varying vec3 vFil;')
      .replace('#include <clearcoat_normal_fragment_begin>', /* glsl */`{
        float q=(vFil.x+.035*br(vec3(vFil.x*3.,vFil.y*2.6,vFil.z*9.)))*78.+vFil.z*7., net=1.-smoothstep(.7,2.,fwidth(q));
        float st=(sin(q)*.6+sin(q*2.3+1.7)*.25)*.0011*net*smoothstep(.3,.62,br(vec3(vFil.x*5.,vFil.y*2.,vFil.z*5.+3.)));
        vec3 px=dFdx(vViewPosition), py=dFdy(vViewPosition), r1=cross(py,normal), r2=cross(normal,px); float de=dot(px,r1);
        vec3 gr=sign(de)*(dFdx(st)*r1+dFdy(st)*r2); normal=normalize(abs(de)*normal+gr); }
        #include <clearcoat_normal_fragment_begin>`);
  };
  m.customProgramCacheKey = () => 'cheveux';
  const geo = mergeGeometries([fond(1.02, 1.08, .8, 0, .16, -.3), fond(1.22, 1.32, .72, 0, .2, -.72), fond(1.0, 1.1, .3, 0, -.95, -.95), ...cote(1), ...cote(-1)]), o = new T.Mesh(geo, m);
  const om = new T.MeshDepthMaterial({ depthPacking: T.RGBADepthPacking }); om.onBeforeCompile = h => { h.uniforms.uBal = bal; h.vertexShader = h.vertexShader.replace('#include <common>', '#include <common>\n' + BALANCE).replace('#include <begin_vertex>', '#include <begin_vertex>\ntransformed = balancer(transformed);'); };
  o.customDepthMaterial = om; o.castShadow = o.receiveShadow = true; g.add(o);
  // temps(t, dt, e) facultatif : un ressort mou suit l'inclinaison de la tête, plus un souffle très lent
  let x = 0, z = 0, vx = 0, vz = 0;
  g.temps = (t, dt, e) => {
    const r = g.parent?.rotation, bx = r ? 1.6 * r.z : 0, bz = r ? -1.2 * r.x : 0, pas = min(dt, .05), pousse = e?.contact ? T.MathUtils.clamp(e.dir.x * e.vitesse, -3, 3) * .12 : 0;
    vx += ((bx - x) * 14 + pousse - vx * 3.2) * pas; vz += ((bz - z) * 14 - vz * 3.2) * pas; x += vx * pas; z += vz * pas;
    bal.value.set(x, z, .012 * sin(t * .8));
  };
  return g;
}
