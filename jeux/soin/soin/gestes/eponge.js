// L'éponge humide : elle s'écrase, emporte mousse et saleté en un passage, laisse un film d'eau et des gouttes qui glissent.
import * as T from 'three';
import { mergeVertices } from 'three/addons/utils/BufferGeometryUtils.js';
import { pate } from '../matiere.js';

const { sin, cos, PI, abs, exp, sqrt, max, min, pow, hypot, random, cbrt } = Math;
const RAYON = .3, HAUT = .4;

// Le bourrelet : la mousse du croissant de devant est relue là où elle était avant le mouvement, donc elle voyage avec
// l'éponge. Sur une peau sans mousse, rien n'est poussé.
export const passes = {
  eponge: /* glsl */`
    float rp=length(p), bord=smoothstep(.55,.85,rp);                       // au tour du visage la peau fuit : l'empreinte s'allonge vers le bord
    float dd=d-.62*bord*max(0.,dot(v,p/max(rp,1e-4)))+(br(vec3(p*13.,7.))-.5)*uR*.1, s=1.-smoothstep(uR*.86,uR*.97,dd), r0=t.r;
    t.a=max(0.,t.a-s*uForce*(.018+2.4*smoothstep(.08,.35,r0))); if(t.a<.12) t.a*=1.-s*uForce;
    t.r=mix(t.r,min(t.r,2.*pow(smoothstep(.86,1.45,dd/uR),1.7)),uForce); t.g*=1.-s*uForce*.7; if(t.g<.03)t.g=0.; if(t.r<.04)t.r=0.;
    vec2 q=p-uB; float av=dot(q,uDir)/max(length(q),1e-4), dq=length(q)/uR, pas=length(ab);
    float bosse=.36+.3*br(vec3(q*15.,4.)), croissant=smoothstep(.5,.88,av)*smoothstep(.94,1.12,dq)*(1.-smoothstep(1.16,1.42,dq))*(1.-smoothstep(.74,.92,rp));
    float pousse=max(r0,texture2D(uT,vUv-ab/2.6).r*exp(-pas*.7));
    t.r=max(t.r,min(pousse,bosse*croissant)*step(1e-5,pas));
    t.b=max(t.b,s*(.58+.3*br(vec3(p*5.,3.))));`,
  // Autour de l'éponge, un reste trop mince pour faire une boule s'arrondit, fond et disparaît. Les gros paquets ne bougent pas.
  epongeFond: /* glsl */`if(t.r>0.){ vec2 h=vec2(.012,0.)/2.6, H=vec2(.075,.053)/2.6;
    float l=.25*(texture2D(uT,vUv+h.xy).r+texture2D(uT,vUv-h.xy).r+texture2D(uT,vUv+h.yx).r+texture2D(uT,vUv-h.yx).r);
    float large=.125*(texture2D(uT,vUv+vec2(H.x,0.)).r+texture2D(uT,vUv-vec2(H.x,0.)).r+texture2D(uT,vUv+vec2(0.,H.x)).r+texture2D(uT,vUv-vec2(0.,H.x)).r+texture2D(uT,vUv+H.yy).r+texture2D(uT,vUv-H.yy).r+texture2D(uT,vUv+vec2(H.y,-H.y)).r+texture2D(uT,vUv+vec2(-H.y,H.y)).r);
    float mince=smoothstep(.36,.2,large)*(1.-smoothstep(uR*.8,uR,d))*uForce;
    t.r=max(0.,mix(t.r,l,mince)-mince*.22); if(t.r<.05) t.r=0.; }`,
};

// --- La forme : un coussin dodu, puis des trous enfoncés un par un, bord ourlé et fond sombre.
function geoEponge() {
  const A = .315, B = HAUT / 2, C = .255, E = 2.3, P = [];
  let g = new T.BoxGeometry(2, 2, 2, 84, 46, 66); g.deleteAttribute('uv'); g.deleteAttribute('normal'); g = mergeVertices(g, 1e-4);
  const p = g.attributes.position, n = p.count, coul = new Float32Array(n * 3).fill(1);
  for (let i = 0; i < n; i++) {
    const x = p.getX(i), y = p.getY(i), z = p.getZ(i), k = pow(pow(abs(x), E) + pow(abs(y), E) + pow(abs(z), E), -1 / E);
    let X = x * k * A, Y = y * k * B, Z = z * k * C; const mou = 1 + .035 * sin(X * 11 + 1) * cos(Z * 13) + .03 * sin(Y * 17 + X * 9);
    Z *= (1 - .05 * exp(-((X / .11) ** 2))) * mou; X *= mou; Y *= 1 + .05 * sin(X * 9 + .6) * cos(Z * 10); p.setXYZ(i, X, Y, Z);
  }
  g.computeVertexNormals(); const N = g.attributes.normal;
  let graine = 7; const h = () => (graine = (graine * 16807) % 2147483647) / 2147483647, trous = [];
  for (const [combien, r0, r1] of [[13, .036, .047], [34, .022, .03], [80, .0135, .019]]) for (let k = 0, essai = 0; k < combien && essai < 3000; essai++) {
    const i = h() * n | 0, r = r0 + (r1 - r0) * h(), x = p.getX(i), y = p.getY(i), z = p.getZ(i);
    if (trous.some(t => hypot(t.x - x, t.y - y, t.z - z) < (t.r + r) * 1.22)) continue;
    trous.push({ x, y, z, r, nx: N.getX(i), ny: N.getY(i), nz: N.getZ(i), al: .8 + .4 * h() }); k++;
  }
  for (let i = 0; i < n; i++) P.push(p.getX(i), p.getY(i), p.getZ(i));
  for (const t of trous) for (let i = 0; i < n; i++) {
    const dx = P[i * 3] - t.x, dy = P[i * 3 + 1] - t.y, dz = P[i * 3 + 2] - t.z; if (abs(dx) + abs(dy) + abs(dz) > t.r * 3.2) continue;
    const u = hypot(dx * t.al, dy, dz) / t.r; if (u > 1.7) continue;
    const creux = u < 1 ? pow(1 - u * u, .62) : 0, v = -t.r * 1.35 * creux + t.r * .13 * exp(-(((u - 1.13) / .2) ** 2)), a = 1 - .66 * pow(creux, .7);
    p.setXYZ(i, p.getX(i) + t.nx * v, p.getY(i) + t.ny * v, p.getZ(i) + t.nz * v); coul[i * 3] *= a * a; coul[i * 3 + 1] *= a; coul[i * 3 + 2] *= a;
  }
  g.setAttribute('color', new T.BufferAttribute(coul, 3)); g.computeVertexNormals(); g.translate(0, B - .008, 0); return g;
}

// --- L'eau : des perles bombées, claires, sombres au bord du côté de la lampe et lumineuses à l'opposé.
function matiereGoutte() {
  const m = new T.MeshPhysicalMaterial({ color: '#ffd9c4', roughness: .13, clearcoat: 1, clearcoatRoughness: .05, transparent: true, depthWrite: false });
  m.onBeforeCompile = h => {
    h.vertexShader = h.vertexShader.replace('#include <common>', '#include <common>\nattribute float aPoire;')
      .replace('#include <begin_vertex>', '#include <begin_vertex>\ntransformed.x*=1.-aPoire*smoothstep(-.3,1.,position.y);');
    h.fragmentShader = h.fragmentShader.replace('#include <opaque_fragment>', /* glsl */`{
      float bordG=1.-clamp(dot(normal,normalize(vViewPosition)),0.,1.), cote=dot(normal.xy,normalize(vec2(.55,-.8)));
      float foyer=smoothstep(.1,.75,cote)*(1.-smoothstep(.72,1.,bordG)), cerne=smoothstep(.22,.85,bordG), eclatG=max(max(totalSpecular.r,totalSpecular.g),totalSpecular.b);
      vec3 jour=reflectedLight.indirectDiffuse/max(diffuseColor.rgb,vec3(.05));
      vec3 fond=mix(vec3(.60,.20,.14)*jour*1.4,vec3(1.,.84,.70)*jour*3.2,clamp(foyer*1.2,0.,1.));
      float voile=clamp(.15+.6*cerne*(1.-.5*foyer)+.72*foyer,0.,1.), reflet=smoothstep(.945,.975,dot(normal,normalize(vec3(-.42,.52,.74))))+.55*smoothstep(.985,.993,dot(normal,normalize(vec3(.5,-.45,.74)))), brille=clamp(eclatG*1.6+reflet*.92,0.,1.);
      outgoingLight=mix(fond,max(max(outgoingLight,totalSpecular*1.5),vec3(1.,.96,.92)*jour*4.*reflet),brille); diffuseColor.a=max(voile,brille); }
      #include <opaque_fragment>`);
  };
  m.customProgramCacheKey = () => 'goutte-eau'; return m;
}

const MAX = 44, PEAU = 1, PEND = 2, TOMBE = 3, BUE = 4;
function creerGouttes(ctx) {
  const geo = new T.SphereGeometry(1, 26, 18), poire = new T.InstancedBufferAttribute(new Float32Array(MAX), 1).setUsage(T.DynamicDrawUsage); geo.setAttribute('aPoire', poire);
  const o = new T.InstancedMesh(geo, matiereGoutte(), MAX); o.instanceMatrix.setUsage(T.DynamicDrawUsage); o.count = 0; o.frustumCulled = false; o.renderOrder = 3; ctx.tete.add(o);
  const F = () => new Float32Array(MAX), x = F(), y = F(), z = F(), r = F(), but = F(), v = F(), age = F(), vie = F(), ph = F(), tx = F(), ty = F(), et = new Uint8Array(MAX);
  const M = o.instanceMatrix.array, a = new T.Vector2(), b = new T.Vector2(); let tour = 0, nx = 0, ny = 0, nz = 1;
  const peau = (X, Y) => { const e = .02, s = ctx.surface; nx = s(X - e, Y) - s(X + e, Y); ny = s(X, Y - e) - s(X, Y + e); nz = 2 * e; const l = hypot(nx, ny, nz); nx /= l; ny /= l; nz /= l; return s(X, Y); };
  const naitre = (X, Y, R) => {
    if (peau(X, Y) < .3 || nz < .3 || hypot((abs(X) - .385) / .2, (Y - .12) / .13) < 1 || hypot(X / .19, (Y + .41) / .09) < 1) return;
    for (let i = 0; i < MAX; i++) if (!et[i]) { et[i] = PEAU; x[i] = tx[i] = X; y[i] = ty[i] = Y; r[i] = .004; but[i] = R; v[i] = age[i] = 0; vie[i] = 14 + random() * 12; ph[i] = random() * 6.3; return; }
  };
  const poser = (k, i, ux, uy, uz, px, py, pz, larg, long, haut, p) => {     // ux : axe de la chute, retourné ; px : hors de la peau
    const j = k * 16, sx = uy * pz - uz * py, sy = uz * px - ux * pz, sz = ux * py - uy * px;
    M[j] = sx * larg; M[j + 1] = sy * larg; M[j + 2] = sz * larg; M[j + 3] = 0; M[j + 4] = ux * long; M[j + 5] = uy * long; M[j + 6] = uz * long; M[j + 7] = 0;
    M[j + 8] = px * haut; M[j + 9] = py * haut; M[j + 10] = pz * haut; M[j + 11] = 0; M[j + 12] = x[i]; M[j + 13] = y[i]; M[j + 14] = z[i]; M[j + 15] = 1; poire.array[k] = p;
  };
  function temps(dt, e, essuie) {
    let k = 0;
    for (let i = 0; i < MAX; i++) if (et[i] === PEAU) for (let j = i + 1; j < MAX; j++) if (et[j] === PEAU && hypot(x[i] - x[j], y[i] - y[j]) < (r[i] + r[j]) * .82) {   // deux perles qui se touchent n'en font qu'une
      const g = but[i] >= but[j] ? i : j, p = g === i ? j : i; but[g] = min(.095, cbrt(but[g] ** 3 + but[p] ** 3)); vie[g] = max(vie[g], age[g] + 8); et[p] = 0;
    }
    for (let i = 0; i < MAX; i++) {
      if (!et[i]) continue; age[i] += dt; const R = r[i];
      if (et[i] === TOMBE) {
        v[i] += 4.2 * dt; y[i] -= v[i] * dt; if (y[i] < -1.38) r[i] -= dt * .22; if (r[i] < .006) { et[i] = 0; continue; }
        const l = min(.55, v[i] * .28); poser(k++, i, 0, 1, 0, 0, 0, 1, R * (1 - l * .3), R * (1 + l), R * (1 - l * .3), min(.6, l * 1.2)); continue;
      }
      if (et[i] === PEND) {                                                  // elle gonfle sous le menton, s'étire, lâche
        const t = min(1, (age[i] - vie[i]) / .75), l = t * t * .7; z[i] += dt * .03; if (t >= 1) { et[i] = TOMBE; v[i] = .1; ctx.son.jouer('goutte', { x: x[i], force: .22, hauteur: 1.25 - R * 5 }); }
        poser(k++, i, 0, 1, 0, 0, 0, 1, R * (1 - l * .12), R * (.9 + l), R * (.75 + .2 * t), .1 + l * .6); y[i] -= dt * t * .07; continue;
      }
      if (essuie && et[i] === PEAU && age[i] > .25 && hypot(x[i] - e.p.x, y[i] - e.p.y) < .24) et[i] = BUE;
      if (et[i] === BUE || age[i] > vie[i]) { r[i] -= dt * (et[i] === BUE ? .4 : .012); if (r[i] < .005) { et[i] = 0; continue; } } else r[i] += (but[i] - R) * min(1, dt * 7);
      const h = peau(x[i], y[i]), pente = sqrt(max(0, 1 - ny * ny)), lourd = max(0, but[i] - .036) / .034, elan = .35 + .65 * max(0, sin(age[i] * .9 + ph[i]));
      v[i] += (min(.3, lourd * .15 * pente * elan * min(1, age[i] * 1.2)) - v[i]) * min(1, dt * 3);
      let dx = ny * nx, dy = ny * ny - 1; const cx = abs(x[i]) - .385, oeil = hypot(cx / .24, (y[i] - .13) / .17); if (oeil < 1) dx += (cx > 0 ? 1 : -1) * (x[i] > 0 ? 1 : -1) * (1 - oeil) * 2.2;
      const by = hypot(x[i] / .23, (y[i] + .41) / .12); if (by < 1) dx += (x[i] >= 0 ? 1 : -1) * (1 - by) * 2.2;
      dx += .16 * sin(y[i] * 16 + ph[i]); x[i] += dx * v[i] * dt; y[i] += dy * v[i] * dt; z[i] = h - R * .08;
      if (et[i] === PEAU && (y[i] < -.9 || nz < .24 || h < .25)) { et[i] = PEND; vie[i] = age[i]; z[i] = h + R * .3; but[i] = R; }
      const l = pente || 1, ux = -ny * nx / l, uy = (1 - ny * ny) / l, uz = -ny * nz / l, e2 = min(.6, v[i] * 3.2); poser(k++, i, ux, uy, uz, nx, ny, nz, R * (1 - e2 * .14), R * (1 + e2 * .55), R * .8, e2 * .75);
    }
    o.count = k; if (k) { o.instanceMatrix.needsUpdate = poire.needsUpdate = true; }
    // La trace mouillée d'une goutte, une seule par image : le coût ne dépend pas de leur nombre.
    for (let n = 0; n < MAX; n++) { tour = (tour + 1) % MAX; const i = tour; if (et[i] === PEAU && hypot(x[i] - tx[i], y[i] - ty[i]) > r[i] * .8) { a.set(tx[i], ty[i]); b.set(x[i], y[i]); ctx.couches.passer('eclat', a, b, r[i] * 1.15, .7); tx[i] = x[i]; ty[i] = y[i]; break; } }
  }
  return { naitre, temps, vider() { et.fill(0); o.count = 0; } };
}

export function creer(ctx) {
  const g = new T.Group(), corps = new T.Group(), uColle = { value: 0 }, m = pate('#3fb0ab', { roughness: .7, clearcoat: .22, vertexColors: true, sheenColor: new T.Color('#8fe0d6') });
  const base = m.onBeforeCompile; m.onBeforeCompile = (h, r) => {                // sous l'appui, le coussin épouse l'arrondi et son ventre déborde
    base.call(m, h, r); h.uniforms.uColle = uColle;
    h.vertexShader = h.vertexShader.replace('#include <common>', '#include <common>\nuniform float uColle;')
      .replace('#include <beginnormal_vertex>', '#include <beginnormal_vertex>\nobjectNormal.xz+=1.1*uColle*position.xz*objectNormal.y;')
      .replace('#include <project_vertex>', `{ float hE=(transformed.y-.12)/.1; transformed.xz*=1.+.16*uColle*exp(-hE*hE); transformed.y-=.55*uColle*dot(transformed.xz,transformed.xz); }\n#include <project_vertex>`);
  }; m.customProgramCacheKey = () => 'eponge';
  const o = new T.Mesh(geoEponge(), m); o.castShadow = o.receiveShadow = true; o.matrixAutoUpdate = false; corps.add(o); g.add(corps);
  const gouttes = creerGouttes(ctx), Y = new T.Vector3(0, 1, 0), N = new T.Vector3(), q = new T.Quaternion(), inv = new T.Quaternion(), vrille = new T.Quaternion().setFromAxisAngle(Y, .3), droit = new T.Quaternion();
  let ec = 0, vec = 0, px = 0, vx = 0, pz = 0, vz = 0, chemin = 0, immobile = 0, fond = 0, pair = false; const la = new T.Vector2(); let avant = false;
  const semer = (e, n, loin) => { for (let i = 0; i < n; i++) { const a = random() * 2 * PI, d = RAYON * (loin + random() * .3); gouttes.naitre(e.p.x + cos(a) * d, e.p.y + sin(a) * d, .028 + random() * random() * .04); } };
  return {
    id: 'eponge', g, rayon: RAYON, incline: [PI / 2 - .25, 0, .2], repos: [-1.12, 0, 0], haut: HAUT, son: 'eponge', appui: .06,
    appuyer(e) { vec += 3; chemin = immobile = 0; semer(e, 3, 1.02); },
    glisser(e) {
      const l = hypot(e.p.x - e.avant.x, e.p.y - e.avant.y); immobile = l > 5e-4 ? 0 : immobile + e.dt; if (immobile > .5) return;
      ctx.couches.passer('eponge', e.avant, e.p, RAYON, 1 - exp(-e.dt * 26 - l * 7), e.dir);
      if ((chemin += l) > .27) { chemin = 0; const w = (random() - .5) * 1.5 * RAYON, d = RAYON * (1.05 + random() * .4); gouttes.naitre(e.p.x - e.dir.x * d - e.dir.y * w, e.p.y - e.dir.y * d + e.dir.x * w, .03 + random() * random() * .042); }
    },
    lacher(e) { vec -= 2.2; if (e.sur) semer(e, 2, .3); },
    temps(dt, tenu, e) {
      const c = tenu && e.contact, v = c ? min(.42, e.vitesse * .2) : 0; if (tenu !== avant) { vec += tenu ? -1.6 : 1.8; avant = tenu; }
      const lx = cos(.3) * e.dir.x + sin(.3) * e.dir.y, lz = sin(.3) * e.dir.x - cos(.3) * e.dir.y;   // direction du geste dans le repère de l'éponge
      for (let i = 0, h = dt / 2; i < 2; i++) { vec += ((c ? .36 + v * .12 : 0) - ec) * 300 * h - vec * 15 * h; ec += vec * h; vx += (lx * v - px) * 260 * h - vx * 14 * h; px += vx * h; vz += (lz * v - pz) * 260 * h - vz * 14 * h; pz += vz * h; }
      ec = min(.55, max(-.22, ec)); const s = 1 + ec * .36, t = 1 - ec;
      o.matrix.set(s, px, 0, 0, 0, t, 0, 0, 0, pz, s, 0, 0, 0, 0, 1); o.matrixWorldNeedsUpdate = true; uColle.value = max(0, ec) * 2.6;
      if (tenu && e.sur && g.parent) {                                            // tenue à plat sur la peau, même sur la joue
        const k = .02, f = ctx.surface; N.set(f(e.p.x - k, e.p.y) - f(e.p.x + k, e.p.y), f(e.p.x, e.p.y - k) - f(e.p.x, e.p.y + k), 2 * k).normalize(); N.z = max(N.z, .45); N.normalize();
        q.setFromUnitVectors(Y, N).multiply(vrille).premultiply(inv.copy(g.parent.quaternion).invert()); corps.quaternion.slerp(q, min(1, dt * 14));
      } else corps.quaternion.slerp(droit, min(1, dt * 9));
      if (c) { fond = 1.6; la.copy(e.p); } else fond -= dt;
      if (fond > 0 && ((pair = !pair) || !c)) ctx.couches.passer('epongeFond', la, la, .85, 1 - exp(-dt * (c ? 14 : 9)));
      gouttes.temps(dt, e, c);
    },
    vider() { gouttes.vider(); fond = 0; },
  };
}
