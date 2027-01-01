import * as T from 'three';
import { mets, FUCHSIA } from '../formes.js';
import { pate, COTE } from '../matiere.js';
// Le pli de la nappe, importé par le masque : uniforms `plis`, texte `PLIER`.
// uMasque : la nappe à lire pour le masque (la peau dessous se dégage pendant que la nappe se soulève).
let vues = null, copie = null;
export const plis = { uDep: { value: null }, uVif: { value: 0 }, uPince: { value: new T.Vector4(0, 0, .5, 0) }, uChute: { value: new T.Vector4() }, uMasque: { get value() { return copie ?? vues?.texture.value ?? null; }, set value(v) {} } };
export const PLIER = /* glsl */`
uniform sampler2D uDep; uniform float uVif; uniform vec4 uPince; uniform vec4 uChute; varying float vLeve;
vec4 depl(vec2 q){                                            // déplacement de la nappe, lissé entre les points du tissu
  vec2 c=(q/2.6+.5)*64.-.5, i=floor(c), f=c-i, g=1.-f, w0=g*g*g/6., w1=(4.-6.*f*f+3.*f*f*f)/6., w3=f*f*f/6., w2=1.-w0-w1-w3, a=w0+w1, b=w2+w3;
  vec2 h=(i-.5+w1/a)/64., k=(i+1.5+w3/b)/64.;
  vec4 r=a.y*(a.x*texture2D(uDep,h)+b.x*texture2D(uDep,vec2(k.x,h.y)))+b.y*(a.x*texture2D(uDep,vec2(h.x,k.y))+b.x*texture2D(uDep,k));
  vec2 v=q-uPince.xy; float l=length(v)+1e-4, t=atan(v.y,v.x);  // plis qui partent des doigts
  r.z+=uPince.w*(sin(t*7.+l*3.)*.6+sin(t*12.-l*5.+1.)*.4)*smoothstep(.04,.2,l)*exp(-l*l/(uPince.z*uPince.z))*smoothstep(0.,.05,length(r.xyz));
  return r;
}
void plier(inout vec3 p, inout vec3 n, vec2 q){
  vLeve=0.; if(uVif<.5) return;
  const float e=.014; vec4 d=depl(q); vec3 dx=(depl(q+vec2(e,0.)).xyz-d.xyz)/e, dy=(depl(q+vec2(0.,e)).xyz-d.xyz)/e;
  float z=max(n.z,.2); vec3 m=cross(vec3(1.,0.,-n.x/z)+dx,vec3(0.,1.,-n.y/z)+dy);
  n=normalize(mix(n,m/max(length(m),1e-4),smoothstep(0.,.03,length(d.xyz)+.05*length(dx)+.05*length(dy)))+1e-5);
  p+=d.xyz; vLeve=clamp(d.a,0.,1.);
}`;
export const passes = {};

// ---------------------------------------------------------------------------------------------------------------------
// La nappe est un vrai tissu de caoutchouc : une grille de points posée sur la peau, collée point par point.
const N = 64, NN = N * N, PAS = COTE / N, ISO = .13, clamp = (v, a, b) => v < a ? a : v > b ? b : v, lisse = (a, b, v) => { v = clamp((v - a) / (b - a), 0, 1); return v * v * (3 - 2 * v); };
const abs = Math.abs, sqrt = Math.sqrt, exp = Math.exp;
const S1 = .011, S2 = .022;                                    // tension où le front file, et surplus qu'il faut pour le décider
const REPOS = 0, TENU = 1, RETOUR = 2, PEND = 3, CHUTE = 4;

export class Nappe {
  constructor(surface) {
    const f = () => new Float32Array(NN); this.surface = surface;
    for (const k of ['x', 'y', 'z', 'ax', 'ay', 'az', 'sx', 'sy', 'sz', 'leve', 'dur', 'ox', 'oy', 'oz']) this[k] = f();
    this.haut = f(); for (let k = 0; k < NN; k++) { this.sx[k] = ((k % N) + .5) * PAS - COTE / 2; this.sy[k] = ((k / N | 0) + .5) * PAS - COTE / 2; this.haut[k] = this.sz[k] = surface(this.sx[k], this.sy[k]); }
    this.vif = new Uint8Array(NN); this.colle = new Uint8Array(NN); this.pris = new Uint8Array(NN); this.liste = new Int16Array(NN); this.n = 0;
    this.la = new Int16Array(NN * 6); this.lb = new Int16Array(NN * 6); this.lr = new Float32Array(NN * 6); this.lk = new Float32Array(NN * 6); this.nl = 0;
    this.act = new Int16Array(NN * 6); this.na = 0; this.pres = new Uint8Array(NN); this.tour = 0;
    this.bord = new Int16Array(NN); this.nb = 0; this.rang = new Uint8Array(NN); this.demi = new Uint16Array(NN * 4); this.etat = REPOS; this.g = 0; this.main = new T.Vector3(); this.bout = new T.Vector3();
  }
  // Choisit le morceau de masque sous (px,py) dans la carte `m` ; rend faux s'il n'y a rien.
  prendre(m, px, py) {
    let g = -1, best = .15; for (let k = 0; k < NN; k++) if (m[k * 4] > ISO * 255) { const d = Math.hypot(this.sx[k] - px, this.sy[k] - py); if (d < best) { best = d; g = k; } } if (g < 0) return false;
    this.vif.fill(0); this.colle.fill(0); this.pris.fill(0); this.leve.fill(0); this.rang.fill(0); this.ox.fill(0); this.oy.fill(0); this.oz.fill(0); this.n = 0; const L = this.liste; L[this.n++] = g; this.vif[g] = 1;
    for (let h = 0; h < this.n; h++) { const k = L[h], i = k % N, j = k / N | 0; for (let b = -1; b < 2; b++) for (let a = -1; a < 2; a++) { const u = i + a, v = j + b, q = v * N + u; if (u >= 0 && v >= 0 && u < N && v < N && !this.vif[q] && m[q * 4] > ISO * 255) { this.vif[q] = 1; L[this.n++] = q; } } }
    // on attrape le bord le plus proche s'il y en a un sous les doigts
    let be = .27; for (let h = 0; h < this.n; h++) { const k = L[h]; if (this.vif[k - 1] && this.vif[k + 1] && this.vif[k - N] && this.vif[k + N]) continue; const d = Math.hypot(this.sx[k] - px, this.sy[k] - py), oeil = Math.hypot((abs(this.sx[k]) - .385) / .33, (this.sy[k] - .2) / .36) < 1 || Math.hypot(this.sx[k] / .27, (this.sy[k] + .4) / .2) < 1; if (d + (oeil ? .12 : 0) < be) { be = d + (oeil ? .12 : 0); g = k; } }
    this.nl = 0; const lien = (a, b, k) => { if (!this.vif[b]) return; const q = this.nl++; this.la[q] = a; this.lb[q] = b; this.lk[q] = k; this.lr[q] = Math.hypot(this.sx[a] - this.sx[b], this.sy[a] - this.sy[b], this.sz[a] - this.sz[b]); };
    for (let h = 0; h < this.n; h++) { const k = L[h], i = k % N, j = k / N | 0; this.colle[k] = 1; this.x[k] = this.ax[k] = this.sx[k]; this.y[k] = this.ay[k] = this.sy[k]; this.z[k] = this.az[k] = this.sz[k]; this.dur[k] = .72 + .56 * (.5 + .5 * Math.sin(i * .61 + 1.7 * Math.sin(j * .43)) * Math.cos(j * .53 + i * .17));
      if (i < N - 1) lien(k, k + 1, 1); if (j < N - 1) lien(k, k + N, 1); if (i < N - 1 && j < N - 1) lien(k, k + N + 1, .55); if (i && j < N - 1) lien(k, k + N - 1, .55); if (i < N - 2) lien(k, k + 2, .22); if (j < N - 2) lien(k, k + 2 * N, .22); }
    this.nb = 0; for (let r = 1; r < 4; r++) { const d0 = this.nb; for (let k = N * 2; k < NN - N * 2; k++) { if (this.vif[k] || this.rang[k]) continue; for (const o of VOISINS) if ((this.vif[k + o] || (this.rang[k + o] && this.rang[k + o] < r))) { this.bord[this.nb++] = k; this.rang[k] = r; break; } } if (d0 === this.nb) break; }
    this.total = this.colles = this.n; this.saisir(g); return true;
  }
  saisir(g) {                                                 // serre le point g entre les doigts
    this.g = g; this.pris.fill(0); for (let h = 0; h < this.n; h++) { const k = this.liste[h]; if (Math.hypot(this.sx[k] - this.sx[g], this.sy[k] - this.sy[g]) < PAS * 1.5) this.pris[k] = 1; }
    this.main.set(this.x[g], this.y[g], this.z[g]); this.bout.copy(this.main); this.etat = TENU; this.age = 0; this.course = 0; this.glisse = 0; this.verrou = .05; this.effort = 0; this.sursaut = 0; this.neuf = 0; this.fin = false; this.ouvert = false;
  }
  hauteur(x, y) { const u = clamp((x + COTE / 2) / PAS - .5, 0, N - 1.001), v = clamp((y + COTE / 2) / PAS - .5, 0, N - 1.001), i = u | 0, j = v | 0, a = u - i, b = v - j, k = j * N + i, H = this.haut; return (H[k] * (1 - a) + H[k + 1] * a) * (1 - b) + (H[k + N] * (1 - a) + H[k + N + 1] * a) * b; }
  // Seuls les liens proches de la partie levée travaillent : loin du front, la nappe ne bouge pas.
  trier() {
    const { pres, liste, n, colle, pris, vif } = this; pres.fill(0); for (let q = 0; q < n; q++) { const k = liste[q]; if (!colle[k] || pris[k]) pres[k] = 7; }
    for (let r = 6; r > 0; r--) for (let q = 0; q < n; q++) { const k = liste[q]; if (!pres[k] && (pres[k + 1] > r || pres[k - 1] > r || pres[k + N] > r || pres[k - N] > r)) pres[k] = r; }
    this.na = 0; for (let c = 0; c < this.nl; c++) if (pres[this.la[c]] || pres[this.lb[c]]) this.act[this.na++] = c; this.tri = this.colles;
  }
  pas(h) {
    if (this.tri !== this.colles || this.age === 0) this.trier();
    const { x, y, z, ax, ay, az, sx, sy, sz, colle, pris, liste, n, la, lb, lr, lk, act, na, pres, etat } = this, M = this.main, g = this.g, tient = etat === TENU || etat === PEND; this.age += h;
    const frein = etat === RETOUR ? .90 : etat === CHUTE ? .996 : etat === PEND ? .988 : .962, poids = (etat === CHUTE ? 11 : etat === PEND ? 7 : etat === RETOUR ? .4 : 2.2) * h * h, rappel = etat === RETOUR ? .004 + .11 * lisse(.05, .8, this.age) : 0;
    for (let q = 0; q < n; q++) { const k = liste[q]; if (tient && pris[k]) { ax[k] = x[k]; ay[k] = y[k]; az[k] = z[k]; x[k] = M.x + (sx[k] - sx[g]) * .7; y[k] = M.y + (sy[k] - sy[g]) * .7; z[k] = M.z; continue; }
      if (colle[k]) continue; let vx = (x[k] - ax[k]) * frein, vy = (y[k] - ay[k]) * frein, vz = (z[k] - az[k]) * frein; const v = sqrt(vx * vx + vy * vy + vz * vz); if (v > .09) { const c = .09 / v; vx *= c; vy *= c; vz *= c; }
      ax[k] = x[k]; ay[k] = y[k]; az[k] = z[k]; x[k] += vx; y[k] += vy - poids; z[k] += vz; if (rappel) { x[k] += (sx[k] - x[k]) * rappel; y[k] += (sy[k] - y[k]) * rappel; z[k] += (sz[k] - z[k]) * rappel; } }
    const retrait = etat === RETOUR ? 1 : etat === TENU ? .86 : .8;
    for (let it = 0; it < 7; it++) {
      for (let r = 0; r < na; r++) { const c = act[it & 1 ? na - 1 - r : r], a = la[c], b = lb[c], fa = tient && pris[a] ? 0 : colle[a] ? .45 : 1, fb = tient && pris[b] ? 0 : colle[b] ? .45 : 1, s = fa + fb; if (!s) continue;
        const dx = x[b] - x[a], dy = y[b] - y[a], dz = z[b] - z[a], l = sqrt(dx * dx + dy * dy + dz * dz) + 1e-6, l0 = lr[c] * (colle[a] || colle[b] ? 1 : retrait), e = l / l0 - 1, k = lk[c] * (e < 0 ? .22 : e > .55 ? .95 : .42) * (l - l0) / l / s;
        x[a] += dx * k * fa; y[a] += dy * k * fa; z[a] += dz * k * fa; x[b] -= dx * k * fb; y[b] -= dy * k * fb; z[b] -= dz * k * fb; }
      for (let q = 0; q < n; q++) { const k = liste[q]; if (!pres[k] || !colle[k] || (tient && pris[k])) continue; x[k] += (sx[k] - x[k]) * .3; y[k] += (sy[k] - y[k]) * .3; z[k] += (sz[k] - z[k]) * .3; }
    }
    // la peau et le comptoir arrêtent la nappe
    for (let q = 0; q < n; q++) { const k = liste[q]; if (tient && pris[k]) continue; if (colle[k]) { if (!pres[k]) continue; const m = this.hauteur(x[k], y[k]); if (z[k] < m && this.bouge(k)) z[k] += Math.min(m - z[k], .03); continue; }
      if (etat === CHUTE || y[k] < -.95) { const m = 2.3 * lisse(-.85, -1.6, y[k]); if (z[k] < m) { z[k] += Math.min(m - z[k], .05); } if (etat === CHUTE) continue; }
      if (abs(x[k]) < 1.25 && y[k] > -1.2 && y[k] < 1.25) { const m = this.hauteur(x[k], y[k]) + (etat === RETOUR ? .02 : .1); if (m > .1 && z[k] < m) { z[k] += Math.min(m - z[k], .035) * .7; ax[k] += (x[k] - ax[k]) * .15; ay[k] += (y[k] - ay[k]) * .15; } } }
    if (etat === TENU) this.decoller(h); else if (etat === RETOUR) this.recoller();
  }
  bouge(k) { return abs(this.x[k] - this.sx[k]) + abs(this.y[k] - this.sy[k]) + abs(this.z[k] - this.sz[k]) > 1e-4; }
  voisinLibre(k) { const c = this.colle, v = this.vif; return (v[k - 1] && !c[k - 1]) || (v[k + 1] && !c[k + 1]) || (v[k - N] && !c[k - N]) || (v[k + N] && !c[k + N]); }
  // Le front cède par petits à-coups : il tient, la tension monte, il file un instant, puis il se rattrape.
  decoller(h) {
    const { x, y, z, sx, sy, sz, colle, pris, pres, liste, n, dur } = this; this.glisse -= h; this.verrou -= h; this.calme = (this.calme ?? 0) + h; let fort = 0, nd = 0; const D = this.demi2 ??= new Int16Array(NN), use = 1 - .7 * lisse(.2, .62, 1 - this.colles / this.total);
    const seuil = (this.glisse > 0 ? S1 : this.verrou > 0 ? .1 : S1 + S2 * exp(-this.calme * 1.6)) * use;
    for (let q = 0; q < n; q++) { const k = liste[q]; if (!pres[k] || !colle[k]) continue; const t = sqrt((x[k] - sx[k]) ** 2 + (y[k] - sy[k]) ** 2 + (z[k] - sz[k]) ** 2); if (pris[k]) { if (this.course > .1) D[nd++] = k; continue; } if (t > fort) fort = t; if (t > seuil * dur[k] && this.voisinLibre(k)) D[nd++] = k; }
    this.effort += (clamp(fort / .05, 0, 1) - this.effort) * .15;
    if (nd) { if (this.glisse <= 0) { this.glisse = .05 + Math.random() * .07; this.verrou = this.glisse + .04 + Math.random() * .09; this.sursaut = 1; } this.calme = 0; for (let i = 0; i < nd; i++) this.liberer(D[i]); }
    if (this.course > .4 && this.colles < this.total * .36 || (this.course > .16 && this.colles <= 6)) this.arracher();
  }
  liberer(k) { if (!this.colle[k]) return; this.colle[k] = 0; this.colles--; this.neuf = 14; this.ax[k] = this.x[k]; this.ay[k] = this.y[k]; this.az[k] = this.z[k]; }
  arracher() { const M = this.main; for (let q = 0; q < this.n; q++) { const k = this.liste[q]; if (this.colle[k]) { this.liberer(k); const dx = M.x - this.x[k], dy = M.y - this.y[k], l = Math.hypot(dx, dy) + .1; this.ax[k] -= dx / l * .035; this.ay[k] -= dy / l * .035; this.az[k] -= .03; } } this.etat = PEND; this.age = 0; this.fin = true; }
  recoller() { const { x, y, z, sx, sy, sz, colle, liste, n } = this; const tol = .02 + .25 * lisse(.5, 1.3, this.age); for (let q = 0; q < n; q++) { const k = liste[q]; if (colle[k]) continue; const t = abs(x[k] - sx[k]) + abs(y[k] - sy[k]) + abs(z[k] - sz[k]); if (t < tol && (this.age > .9 || !this.toutLibre(k))) { colle[k] = 1; this.colles++; } } }
  toutLibre(k) { const c = this.colle; return !(c[k - 1] || c[k + 1] || c[k - N] || c[k + N]); }
  // Écrit les déplacements pour la carte graphique, prolongés au-delà du bord.
  ecrire(dt, donnees) {
    const { x, y, z, sx, sy, sz, ox, oy, oz, leve, colle, vif, rang, liste, n, bord, nb } = this, k1 = Math.min(1, dt * 16);
    for (let q = 0; q < n; q++) { const k = liste[q]; ox[k] = x[k] - sx[k]; oy[k] = y[k] - sy[k]; oz[k] = z[k] - sz[k]; leve[k] += ((colle[k] ? 0 : 1) - leve[k]) * k1; }
    for (let q = 0; q < nb; q++) { const k = bord[q], r = rang[k]; let a = 0, b = 0, c = 0, l = 0, w = 0; for (let i = 0; i < 8; i++) { const o = VOISINS[i], p = k + o; if (!(vif[p] || (rang[p] && rang[p] < r))) continue; const p2 = p + o, bon = p2 >= 0 && p2 < NN && (vif[p2] || (rang[p2] && rang[p2] < r)), e = bon ? .85 : 0, m = bon ? 1 : .25; a += m * (ox[p] + e * (ox[p] - ox[p2])); b += m * (oy[p] + e * (oy[p] - oy[p2])); c += m * (oz[p] + e * (oz[p] - oz[p2])); l += m * leve[p]; w += m; } if (w) { ox[k] = a / w; oy[k] = b / w; oz[k] = c / w; leve[k] = l / w; } }
    const H = T.DataUtils.toHalfFloat, ec = k => { const i = k * 4; donnees[i] = H(ox[k]); donnees[i + 1] = H(oy[k]); donnees[i + 2] = H(oz[k]); donnees[i + 3] = H(leve[k]); };
    for (let q = 0; q < n; q++) ec(liste[q]); for (let q = 0; q < nb; q++) ec(bord[q]);
    const g = this.g; let a = 0, b = 0, c = 0; for (let j = -1; j < 2; j++) for (let i = -1; i < 2; i++) { const p = g + j * N + i, w = (i ? 1 : 4) * (j ? 1 : 4) / 36; a += w * ox[p]; b += w * oy[p]; c += w * oz[p]; } this.bout.set(sx[g] + a, sy[g] + b, sz[g] + c); // là où la nappe est vraiment dessinée
  }
}
const VOISINS = [1, -1, N, -N, N + 1, N - 1, -N + 1, -N - 1];

// Petites passes à part : relever où il y a du masque, dégager la peau, la recouvrir.
class Passes {
  constructor(ctx, dep) {
    this.c = ctx.couches; this.rendu = ctx.rendu; const n = this.c.a.width, o = { type: T.HalfFloatType, minFilter: T.LinearFilter, magFilter: T.LinearFilter, depthBuffer: false };
    this.copie = new T.WebGLRenderTarget(n, n, o); this.petit = new T.WebGLRenderTarget(N, N, { depthBuffer: false, minFilter: T.NearestFilter, magFilter: T.NearestFilter }); this.carte = new Uint8Array(NN * 4);
    this.u = { uT: { value: null }, uD: { value: dep }, uF: { value: null } }; const mat = f => new T.ShaderMaterial({ uniforms: this.u, vertexShader: 'varying vec2 vUv; void main(){ vUv=uv; gl_Position=vec4(position.xy,0.,1.); }', fragmentShader: 'precision highp float; varying vec2 vUv; uniform sampler2D uT,uD,uF; void main(){' + f + '}', depthTest: false, depthWrite: false, blending: T.NoBlending });
    this.m = { copier: mat('gl_FragColor=texture2D(uT,vUv);'), relever: mat(`float g=0.; for(int j=0;j<4;j++) for(int i=0;i<4;i++) g=max(g,texture2D(uT,vUv+(vec2(float(i),float(j))-1.5)/${(N * 4).toFixed(1)}).g); gl_FragColor=vec4(g,0.,0.,1.);`),
      degager: mat('vec4 t=texture2D(uT,vUv); float l=smoothstep(.25,.8,texture2D(uD,vUv).a), f=texture2D(uF,vUv).g; t.g*=1.-l; t.b=max(t.b,l*smoothstep(.06,.3,f)); t.a*=1.-l*step(.1,f); gl_FragColor=t;'), recouvrir: mat('vec4 t=texture2D(uT,vUv); t.g=max(t.g,texture2D(uF,vUv).g); gl_FragColor=t;') };
    this.plan = new T.Mesh(new T.PlaneGeometry(2, 2), this.m.copier); this.scene = new T.Scene(); this.scene.add(this.plan); this.cam = new T.OrthographicCamera(-1, 1, 1, -1, 0, 1);
  }
  vers(nom, cible) { const r = this.rendu, av = r.getRenderTarget(); this.u.uT.value = this.c.a.texture; this.u.uF.value = this.copie.texture; this.plan.material = this.m[nom]; r.setRenderTarget(cible); r.render(this.scene, this.cam); r.setRenderTarget(av); }
  sur(nom) { const c = this.c; this.vers(nom, c.b); [c.a, c.b] = [c.b, c.a]; c.texture.value = c.a.texture; }
  relever() { this.vers('relever', this.petit); this.rendu.readRenderTargetPixels(this.petit, 0, 0, N, N, this.carte); return this.carte; }
}

// ---------------------------------------------------------------------------------------------------------------------
// La main : une seule masse de pâte, fondue par calcul, qui pince ; manche tricotée en vraies mailles.
const cap = (p, a, b, r0, r1) => { const x = p[0] - a[0], y = p[1] - a[1], z = p[2] - a[2], u = b[0] - a[0], v = b[1] - a[1], w = b[2] - a[2], t = clamp((x * u + y * v + z * w) / (u * u + v * v + w * w), 0, 1); return Math.hypot(x - u * t, y - v * t, z - w * t) - r0 - (r1 - r0) * t; };
const fond = (a, b, k) => { const h = Math.max(k - abs(a - b), 0) / k; return Math.min(a, b) - h * h * k * .25; };
const JI = [.44, .05, .02], JP = [.36, -.33, .0];             // racines de l'index et du pouce
const index = p => fond(cap(p, [.015, .078, .045], [.22, .135, .075], .078, .092), cap(p, [.22, .135, .075], JI, .092, .108), .03);
const pouce = p => fond(cap(p, [.012, -.072, -.028], [.17, -.135, .0], .082, .092), cap(p, [.17, -.135, .0], JP, .092, .125), .03);
const reste = p => {
  let f = cap(p, [.47, -.165, .12], [.255, -.235, .175], .1, .094); f = fond(f, cap(p, [.475, -.325, .12], [.275, -.385, .165], .098, .09), .022); f = fond(f, cap(p, [.46, -.475, .095], [.3, -.525, .13], .088, .08), .022);
  let d = cap(p, [.47, -.12, -.04], [.45, -.52, -.05], .2, .195); d = fond(d, cap(p, [.45, -.5, -.05], [.47, -1.05, -.04], .185, .165), .14); return fond(f, d, .06);
};
const forme = p => fond(fond(index(p), reste(p), .07), pouce(p), .05);
function surfaceDe(f, lo, hi, e) {                            // maillage lisse d'une forme donnée par sa distance
  const nx = Math.ceil((hi[0] - lo[0]) / e), ny = Math.ceil((hi[1] - lo[1]) / e), nz = Math.ceil((hi[2] - lo[2]) / e), V = new Float32Array(nx * ny * nz), id = new Int32Array(nx * ny * nz).fill(-1), P = [], I = [], S = [1, nx, nx * ny], p = [0, 0, 0];
  for (let k = 0, q = 0; k < nz; k++) for (let j = 0; j < ny; j++) for (let i = 0; i < nx; i++, q++) { p[0] = lo[0] + i * e; p[1] = lo[1] + j * e; p[2] = lo[2] + k * e; V[q] = f(p); }
  for (let k = 0; k < nz - 1; k++) for (let j = 0; j < ny - 1; j++) for (let i = 0; i < nx - 1; i++) { const q = i + j * nx + k * nx * ny; let c = 0, X = 0, Y = 0, Z = 0;
    for (let a = 0; a < 8; a++) for (let b = 0; b < 3; b++) if (!(a >> b & 1)) { const o = a | 1 << b, u = V[q + (a & 1) + (a >> 1 & 1) * nx + (a >> 2) * S[2]], v = V[q + (o & 1) + (o >> 1 & 1) * nx + (o >> 2) * S[2]]; if ((u < 0) !== (v < 0)) { const t = u / (u - v); X += (a & 1) + (b === 0 ? t : 0); Y += (a >> 1 & 1) + (b === 1 ? t : 0); Z += (a >> 2) + (b === 2 ? t : 0); c++; } }
    if (c) { id[q] = P.length / 3; P.push(lo[0] + (i + X / c) * e, lo[1] + (j + Y / c) * e, lo[2] + (k + Z / c) * e); } }
  for (let k = 1; k < nz - 1; k++) for (let j = 1; j < ny - 1; j++) for (let i = 1; i < nx - 1; i++) { const q = i + j * nx + k * nx * ny; for (let b = 0; b < 3; b++) { const u = V[q] < 0, v = V[q + S[b]] < 0; if (u === v) continue; const s = S[(b + 1) % 3], t = S[(b + 2) % 3], A = id[q - s - t], B = id[q - t], C = id[q], D = id[q - s]; if (u) I.push(A, B, C, A, C, D); else I.push(A, C, B, A, D, C); } }
  const nor = new Float32Array(P.length), h = .004; for (let i = 0; i < P.length; i += 3) { const a = [P[i], P[i + 1], P[i + 2]], d = f(a); let l = 0; for (let b = 0; b < 3; b++) { const c = [...a]; c[b] += h; const m = [...a]; m[b] -= h; nor[i + b] = f(c) - f(m); l += nor[i + b] ** 2; } l = sqrt(l) + 1e-9; for (let b = 0; b < 3; b++) { nor[i + b] /= l; P[i + b] -= nor[i + b] * d; } }
  const g = new T.BufferGeometry(); g.setAttribute('position', new T.Float32BufferAttribute(P, 3)); g.setAttribute('normal', new T.BufferAttribute(nor, 3)); g.setIndex(I); return g;
}
function manche() {
  const nu = 256, nv = 330, P = [], C = [], I = [], col = 16, h = 2.75, bosse = (v, a, b) => { const t = clamp((v - a) / (b - a), 0, 1); return Math.pow(Math.max(0, 1 - (2 * t - 1) ** 2), .42); };
  for (let j = 0; j <= nv; j++) for (let i = 0; i <= nu; i++) { const a = i / nu * 2 * Math.PI, t = j / nv, s = t * h;
    let r = s < .36 ? .165 + .135 * bosse(s, 0, .38) : 0; r = Math.max(r, s > .2 ? .245 + .05 * lisse(.3, 2.4, s) : 0); r *= s > .3 ? 1 + .03 * Math.sin(s * 9 + 2 * Math.cos(a)) : 1;
    const q = a / (2 * Math.PI) * col, c = q - Math.floor(q) - .5, w = s * 9.2 + abs(c) * 1.25, l = w - Math.floor(w) - .5, m = sqrt(Math.max(0, 1 - 3.3 * l * l)) * lisse(0, .14, abs(c)) * lisse(.5, .37, abs(c)); r += .03 * m - .012;
    const cx = .47 + .04 * s + .035 * s * s, cz = -.04 + .05 * s; P.push(cx + r * Math.cos(a), -.66 - s, cz + r * Math.sin(a)); const o = .62 + .38 * m; C.push(o, o, o); }
  const w = nu + 1; for (let j = 0; j < nv; j++) for (let i = 0; i < nu; i++) { const a = j * w + i, b = a + 1, c = a + w, d = c + 1; I.push(a, b, d, a, d, c); }
  const g = new T.BufferGeometry(); g.setAttribute('position', new T.Float32BufferAttribute(P, 3)); g.setAttribute('color', new T.Float32BufferAttribute(C, 3)); g.setIndex(I); g.computeVertexNormals();
  const n = g.attributes.normal; for (let j = 0; j <= nv; j++) { const a = j * w, b = a + nu, x = n.getX(a) + n.getX(b), y = n.getY(a) + n.getY(b), z = n.getZ(a) + n.getZ(b), l = Math.hypot(x, y, z) || 1; n.setXYZ(a, x / l, y / l, z / l); n.setXYZ(b, x / l, y / l, z / l); } return g;
}
export function mainDePate() {
  const g = new T.Group(), geo = surfaceDe(forme, [-.13, -1.08, -.3], [.73, .28, .34], .0145), P = geo.attributes.position, n = P.count, M = new Float32Array(n * 3), MN = new Float32Array(n * 3), C = new Float32Array(n * 3), p = [0, 0, 0], R = geo.attributes.normal, rouge = new T.Color('#ffb39a');
  for (let i = 0; i < n; i++) { // l'ouverture des doigts, et un peu de rose au bout et aux plis
    p[0] = P.getX(i); p[1] = P.getY(i); p[2] = P.getZ(i); const di = index(p), dp = pouce(p), dr = reste(p), wi = 1 / (1 + exp((di - Math.min(dr, dp)) * 60)) * lisse(.02, .3, Math.hypot(p[0] - JI[0], p[1] - JI[1])), wp = 1 / (1 + exp((dp - Math.min(dr, di)) * 60)) * lisse(.04, .32, Math.hypot(p[0] - JP[0], p[1] - JP[1]));
    const tour = (J, a) => { const x = p[0] - J[0], y = p[1] - J[1], c = Math.cos(a), s = Math.sin(a), nx = R.getX(i), ny = R.getY(i); M[i * 3] += x * c - y * s - x; M[i * 3 + 1] += x * s + y * c - y; MN[i * 3] += nx * c - ny * s - nx; MN[i * 3 + 1] += nx * s + ny * c - ny; }; tour(JI, -.42 * wi); tour(JP, .34 * wp);
    const t = clamp(.75 * exp(-((Math.hypot(p[0], p[1]) / .15) ** 2)) + .55 * exp(-(((p[0] - .24) / .07) ** 2)) * lisse(-.12, -.2, p[1]) * lisse(.1, .2, p[2]) + .35 * exp(-(((p[0] - .2) / .05) ** 2)) * lisse(.0, .1, p[1]), 0, 1); C[i * 3] = 1 + (rouge.r - 1) * t; C[i * 3 + 1] = 1 + (rouge.g - 1) * t; C[i * 3 + 2] = 1 + (rouge.b - 1) * t; }
  geo.setAttribute('color', new T.BufferAttribute(C, 3)); geo.morphTargetsRelative = true; geo.morphAttributes.position = [new T.BufferAttribute(M, 3)]; geo.morphAttributes.normal = [new T.BufferAttribute(MN, 3)];
  const peau = mets(geo, pate('#f3b590', { vertexColors: true, roughness: .55, clearcoat: .22, grain: .55 })); g.add(peau, mets(manche(), pate(FUCHSIA, { vertexColors: true, roughness: .9, clearcoat: 0, sheen: .8, sheenColor: new T.Color('#ff6fae') }))); g.userData.peau = peau; return g;
}

export function creer(ctx) {
  vues = ctx.couches; const g = mainDePate(), nappe = new Nappe(ctx.surface), dep = new T.DataTexture(nappe.demi, N, N, T.RGBAFormat, T.HalfFloatType); dep.minFilter = dep.magFilter = T.LinearFilter; dep.needsUpdate = true; plis.uDep.value = dep;
  const passe = new Passes(ctx, dep), A = ctx.appui, but = new T.Vector3(), vise = new T.Vector3(), cam = new T.Vector3(), P = new T.Vector3(), monde = new T.Vector3(), ecart = new T.Vector2(), depart = new T.Vector2(), repere = new T.Vector2(), pince = new T.Vector2(), tire = new T.Vector2(), vit = new T.Vector2(), bout = new T.Vector3(), avant = new T.Vector3(), neutre = new T.Quaternion();
  let mode = null, cote = 1, loin = 1, ouvre = 1, penche = 0, roule = 0, reste = 0, w = 0, vw = 0, tenue = false, tremble = 0, face = 1, hausse = 0;
  // Le point du rayon de la souris à la hauteur zH : les doigts restent sous le curseur même quand la nappe monte.
  const surRayon = (e, zH, o) => { cam.copy(ctx.cam.position); ctx.tete.worldToLocal(cam); P.set(e.p.x, e.p.y, e.sur ? ctx.surface(e.p.x, e.p.y) : .75); return o.copy(P).sub(cam).multiplyScalar((cam.z - zH) / (cam.z - P.z)).add(cam); };
  const finir = () => { nappe.etat = REPOS; copie = null; plis.uVif.value = 0; plis.uPince.value.w = 0; nappe.demi.fill(0); dep.needsUpdate = true; };
  const moi = { id: 'main', g, rayon: .3, incline: [0, 0, 0], repos: [0, 0, 0], haut: 1, cachee: true, son: null, appui: .05, get tient() { return mode !== null; }, nappe,
    appuyer(e) {
      if (nappe.etat === PEND || nappe.etat === CHUTE) finir();
      let pris = false; if (nappe.etat === RETOUR) { let b = .2, q = -1; for (let i = 0; i < nappe.n; i++) { const k = nappe.liste[i], d = Math.hypot(nappe.x[k] - e.p.x, nappe.y[k] - e.p.y); if (d < b) { b = d; q = k; } } if (q >= 0) { nappe.saisir(q); pris = true; } else { passe.sur('recouvrir'); finir(); } }
      if (!pris && nappe.prendre(passe.relever(), e.p.x, e.p.y)) { passe.vers('copier', passe.copie); copie = passe.copie.texture; nappe.demi.fill(0); plis.uVif.value = 1; pris = true; }
      const neuve = loin > .6; depart.copy(e.p); repere.copy(e.p); tenue = true;
      if (pris) { mode = 'masque'; ecart.set(nappe.main.x - e.p.x, nappe.main.y - e.p.y); but.copy(nappe.main); plis.uPince.value.set(nappe.sx[nappe.g], nappe.sy[nappe.g], .5, 0); if (neuve) cote = nappe.main.x < -.02 ? -1 : 1; }
      else { mode = 'joue'; pince.copy(e.p); vit.set(0, 0); if (neuve) cote = e.p.x < 0 ? -1 : 1; }
      moi.son = pris ? 'decolle' : null; moi.appui = pris ? 0 : .07;
    },
    glisser(e) { suivre(e); }, glisserDehors(e) { suivre(e); },
    lacher() { tenue = false; if (mode === 'masque') { if (nappe.etat === TENU) { if (nappe.colles < nappe.total * .46 && nappe.course > .4) nappe.arracher(); else { nappe.etat = RETOUR; nappe.age = 0; mode = null; } } } else mode = null; moi.son = null; moi.appui = 0; },
    vider() { finir(); mode = null; moi.son = null; loin = 1; tire.set(0, 0); w = vw = 0; A.uTire.value.set(0, 0); },
    temps(dt, tenu, e) { if (nappe.etat) tissu(dt, e); joue(dt, e); poser(dt, e); },
  };
  function suivre(e) {
    if (mode !== 'masque' || nappe.etat !== TENU && nappe.etat !== PEND) return;
    nappe.course = Math.max(nappe.course, Math.hypot(e.p.x - depart.x, e.p.y - depart.y)); const c = nappe.course, k = exp(-c * 3.2), z0 = nappe.sz[nappe.g] + .02;
    surRayon(e, z0 + (Math.max(1.24, z0 + .3) - z0) * lisse(0, .95, c), but); but.x += ecart.x * k; but.y += ecart.y * k;
    const dx = e.p.x - repere.x, dy = e.p.y - repere.y, l = Math.hypot(dx, dy); if (l > .3) repere.set(e.p.x - dx / l * .3, e.p.y - dy / l * .3); if (dx * cote < -.17) cote = -cote; // les doigts pointent toujours vers la nappe, le bras du côté où l'on tire
    if (l > .15) hausse += (clamp(dy / l, 0, 1) - hausse) * .12;
  }
  function tissu(dt, e) {
    const M = nappe.main, etat = nappe.etat, nb = Math.min(6, Math.max(1, Math.round(dt * 120))), h = 1 / 120;
    if (etat === PEND) { if (nappe.fin) { nappe.fin = false; moi.son = null; tremble = 1; P.set(clamp(M.x, -.5, .5), clamp(M.y, -.5, .4), .9); ctx.son.jouer('arrache', { x: M.x, force: 1 }); ctx.ambiance.eclats?.(P, 12); ctx.regard.reagir?.('arrache', e); } if (nappe.age > 1.25 || (!tenue && nappe.age > .6)) { nappe.etat = CHUTE; nappe.age = 0; mode = null; } }
    for (let i = 0; i < nb; i++) {                            // la main résiste avec la nappe, puis bondit quand elle cède
      if (nappe.etat === TENU || nappe.etat === PEND) { const r = nappe.etat === PEND ? 9 : 26 - 17 * nappe.effort; vise.copy(but); if (nappe.etat === PEND) { vise.y += .16 * lisse(0, .3, nappe.age); vise.z = Math.max(vise.z, 1.3); } if (nappe.sursaut > 0) nappe.sursaut *= .8; const f = Math.min(1, h * r * (1 + nappe.sursaut * 1.2)); M.lerp(vise, f); }
      nappe.pas(h);
    }
    if (nappe.etat === RETOUR && (nappe.colles === nappe.n && nappe.age > .3 || nappe.age > 2.4)) { nappe.repos2 = (nappe.repos2 ?? 0) + dt; if (nappe.repos2 > .25) { nappe.repos2 = 0; passe.sur('recouvrir'); finir(); return; } }
    if (nappe.etat === CHUTE) { let haut = -9; for (let q = 0; q < nappe.n; q++) { const y = nappe.y[nappe.liste[q]]; if (y > haut) haut = y; } if (haut < -3 || nappe.age > 1.8) { passe.sur('degager'); finir(); return; } }
    nappe.ecrire(dt, nappe.demi); dep.needsUpdate = true; if (nappe.neuf > 0) { nappe.neuf--; reste = 1; passe.sur('degager'); }
    const pw = plis.uPince.value, cible = nappe.etat === TENU ? .045 * lisse(.03, .3, nappe.course) * (.5 + .5 * nappe.effort) : nappe.etat === PEND ? .03 : 0; pw.w += (cible - pw.w) * Math.min(1, dt * 10); pw.z = .42 + .3 * lisse(.2, 1, nappe.course);
  }
  // Sans masque : presser, puis étirer ; la joue revient en rebondissant.
  function joue(dt, e) {
    const a = A.uAppui.value, t = A.uTire.value, pas = Math.min(4, Math.max(1, Math.ceil(dt * 120))), h = dt / pas;
    if (mode === 'joue') { const dx = e.p.x - pince.x, dy = e.p.y - pince.y, l = Math.hypot(dx, dy) + 1e-5, f = .2 * Math.tanh(l / .32) / l, q = Math.min(1, dt * 18), wz = .075 - .15 * lisse(.04, .3, l); tire.x += (dx * f - tire.x) * q; tire.y += (dy * f - tire.y) * q; w += (wz - w) * Math.min(1, dt * 14); vit.set(0, 0); vw = 0; reste = 2; }
    else if (reste === 2) { for (let i = 0; i < pas; i++) { vit.x += (-tire.x * 420 - vit.x * 9) * h; vit.y += (-tire.y * 420 - vit.y * 9) * h; tire.x += vit.x * h; tire.y += vit.y * h; vw += (-w * 360 - vw * 9) * h; w += vw * h; } if (Math.hypot(tire.x, tire.y) + abs(w) < .0015 && vit.length() + abs(vw) < .03) { tire.set(0, 0); w = 0; reste = 0; } if (ctx.enMain && e.contact) { reste = 0; t.set(0, 0); tire.set(0, 0); w = 0; return; } } else return;
    a.x = pince.x; a.y = pince.y; a.z = .36; a.w = w; t.copy(tire);
  }
  function poser(dt, e) {
    const actif = mode !== null; loin += ((actif ? 0 : 1) - loin) * Math.min(1, dt * (actif ? 20 : 5)); if (loin > .985 && !actif) { loin = 1; ouvre = 1; moi.boite.visible = false; return; }
    if (mode === 'masque') bout.copy(nappe.bout); else if (mode === 'joue') { bout.set(pince.x + tire.x, pince.y + tire.y, ctx.surface(pince.x, pince.y) - w + .015); }
    const vx = (bout.x - avant.x) / Math.max(dt, .004), vy = (bout.y - avant.y) / Math.max(dt, .004); avant.copy(bout); penche += (clamp(-vx * .1, -.35, .35) - penche) * Math.min(1, dt * 7); roule += (clamp(vy * .07, -.25, .25) - roule) * Math.min(1, dt * 7); tremble *= exp(-dt * 3);
    if (loin > .8) { face = cote; hausse = 0; } face += (cote - face) * Math.min(1, dt * 20); if (mode !== 'masque') hausse *= exp(-dt * 4);
    ouvre += ((actif ? 0 : 1) - ouvre) * Math.min(1, dt * (actif ? 26 : 16)); g.userData.peau.morphTargetInfluences[0] = ouvre;
    monde.copy(bout); ctx.tete.localToWorld(monde); const l2 = loin * loin; monde.x += cote * .7 * l2; monde.y -= 3.1 * l2; monde.z += .5 * loin * (1 - loin) * 2;
    const b = moi.boite; b.visible = true; b.position.copy(monde); b.quaternion.copy(neutre); g.scale.set(abs(face) < .2 ? .2 * cote : face, 1, 1); g.rotation.set(-.12 + roule, cote * -.12, penche + face * .85 * hausse + cote * (.06 + .12 * clamp(cote * bout.x, -1, 1)) + tremble * .05 * Math.sin(nappe.age * 34));
  }
  return moi;
}
