// Le regard : yeux, sourcils, bouche, et ce qui les fait vivre. Chaque trait est un boudin de pâte recalculé sur la peau,
// chaque mouvement passe par un ressort. Les humeurs s'additionnent, aucune n'est une pose toute faite.
import * as T from 'three';
import { mergeGeometries } from 'three/addons/utils/BufferGeometryUtils.js';
import { pate, appui } from './matiere.js';
import { surface } from './visage.js';

const { sin, cos, PI, abs, exp, sqrt, max, min, tanh, random } = Math, hypot = (a, b, c = 0) => sqrt(a * a + b * b + c * c);   // Math.hypot est dix fois plus lent
const mix = (a, b, k) => a + (b - a) * k, borne = (v, a = 0, b = 1) => min(b, max(a, v)), doux = (a, b, v) => { const k = borne((v - a) / (b - a)); return k * k * (3 - 2 * k); };
const CACAO = '#4a2621', LEVRE = '#d8574f', BAUME = '#e0246f', OX = .385, OY = .1;

// La hauteur de la peau, relevée une fois pour toutes là où vivent les traits : la recalculer à chaque image coûte cher.
const PAS = .0125, X0 = -.7, Y0 = -.7, NX = 113, NY = 105; let carte = null;
function relief(x, y) {
  if (!carte) { carte = new Float32Array(NX * NY); for (let j = 0; j < NY; j++) for (let i = 0; i < NX; i++) carte[j * NX + i] = surface(X0 + i * PAS, Y0 + j * PAS); }
  const u = borne((x - X0) / PAS, 0, NX - 1.001), v = borne((y - Y0) / PAS, 0, NY - 1.001), i = u | 0, j = v | 0, k = j * NX + i, a = u - i, b = v - j;
  return (carte[k] * (1 - a) + carte[k + 1] * a) * (1 - b) + (carte[k + NX] * (1 - a) + carte[k + NX + 1] * a) * b;
}

// --- Un ressort : fréquence en battements par seconde, amorti (1 = sans rebond).
class Ressort {
  constructor(v, f = 2, z = .8) { this.v = this.but = v; this.vit = 0; this.f = f; this.z = z; }
  pas(h) { const w = 2 * PI * this.f; this.vit += (w * w * (this.but - this.v) - 2 * this.z * w * this.vit) * h; this.v += this.vit * h; }
}

// Le même creux que APPUI dans matiere.js, pour poser un œil entier sur la peau pressée.
const creux = { x: 0, y: 0, z: 0 };
function presser(x, y) {
  const a = appui.uAppui.value, t = appui.uTire.value, vx = x - a.x + 1e-4, vy = y - a.y + 1e-4, l = hypot(vx, vy), r = l / a.z, f = exp(-r * r * 1.6), b = exp(-((r - 1.35) ** 2) * 5), g = exp(-r * r * .7), k = a.w * .35 * b / l;
  creux.x = vx * k + t.x * g; creux.y = vy * k + t.y * g; creux.z = a.w * (-f + .42 * b); return creux;
}

// --- Un trait de pâte, bouts bien ronds : ligne de x-w à x+w, creusée de `d` au milieu, tournée de `r`.
const CORPS = 22, BOUT = 5, TOUR = 14, RANGS = CORPS + 1 + 2 * BOUT, tableau = (n, f) => Float64Array.from({ length: n }, (_, i) => f(i));
const CT = tableau(TOUR, i => cos(i / TOUR * 2 * PI)), ST = tableau(TOUR, i => sin(i / TOUR * 2 * PI)), SI = tableau(CORPS + 1, i => sin(PI * (i / CORPS - .5))), CO = tableau(CORPS + 1, i => max(0, cos(PI * (i / CORPS - .5)))), SB = tableau(BOUT + 1, i => sin(i / BOUT * PI * .498)), CB = tableau(BOUT + 1, i => cos(i / BOUT * PI * .498));
class Trait {
  constructor(matiere, gras) {                                   // gras(t) : épaisseur relative de -1 à 1
    this.x = 0; this.y = 0; this.w = .1; this.d = 0; this.r = 0; this.e = .03; this.rond = 0; this.haut = .008; this.vu = new Float32Array(8);
    this.gras = Float32Array.from({ length: CORPS + 1 }, (_, i) => gras(sin(PI * (i / CORPS - .5))));
    this.P = new Float32Array((CORPS + 1) * 3); this.N = new Float32Array((CORPS + 1) * 3); this.vu[0] = 99;
    const g = this.geo = new T.BufferGeometry(), ix = [];
    for (let j = 0; j < RANGS - 1; j++) for (let i = 0; i < TOUR; i++) { const a = j * TOUR + i, b = j * TOUR + (i + 1) % TOUR, c = a + TOUR, e = b + TOUR; ix.push(a, e, b, a, c, e); }
    this.pos = new T.BufferAttribute(new Float32Array(RANGS * TOUR * 3), 3).setUsage(T.DynamicDrawUsage); this.nor = new T.BufferAttribute(new Float32Array(RANGS * TOUR * 3), 3).setUsage(T.DynamicDrawUsage);
    g.setAttribute('position', this.pos); g.setAttribute('normal', this.nor); g.setIndex(ix);
    this.mesh = new T.Mesh(g, matiere); this.mesh.receiveShadow = true; this.mesh.frustumCulled = false;
  }
  poser() {
    const v = this.vu, { x, y, w, d, r, e, rond, haut, P, N } = this;
    if (abs(v[0] - x) + abs(v[1] - y) + abs(v[2] - w) + abs(v[3] - d) + abs(v[4] - r) + abs(v[5] - e) + abs(v[6] - rond) + abs(v[7] - haut) < 2e-4) return false;
    v[0] = x; v[1] = y; v[2] = w; v[3] = d; v[4] = r; v[5] = e; v[6] = rond; v[7] = haut;
    const cr = cos(r), sr = sin(r), h = .012;
    for (let i = 0; i <= CORPS; i++) {
      const t = SI[i], c = CO[i], u = t * w, b = -d * mix(c * c, c, rond), X = x + u * cr - b * sr, Y = y + u * sr + b * cr, z = relief(X, Y);
      let nx = z - relief(X + h, Y), ny = z - relief(X, Y + h); const l = 1 / hypot(nx, ny, h); nx *= l; ny *= l; const k = i * 3;
      N[k] = nx; N[k + 1] = ny; N[k + 2] = h * l; P[k] = X + nx * haut; P[k + 1] = Y + ny * haut; P[k + 2] = z + N[k + 2] * haut;
    }
    const p = this.pos.array, n = this.nor.array;
    for (let j = 0; j < RANGS; j++) {
      const bas = j < BOUT, fin = j > BOUT + CORPS, i = bas ? 0 : fin ? CORPS : j - BOUT, f = bas ? BOUT - j : fin ? j - BOUT - CORPS : 0, s = (bas ? -1 : 1) * SB[f], q = CB[f], k = i * 3, a = max(0, i - 1) * 3, b = min(CORPS, i + 1) * 3, R = e * this.gras[i];
      let tx = P[b] - P[a], ty = P[b + 1] - P[a + 1], tz = P[b + 2] - P[a + 2]; const l = 1 / (hypot(tx, ty, tz) || 1); tx *= l; ty *= l; tz *= l;
      let nx = N[k], ny = N[k + 1], nz = N[k + 2]; const o = nx * tx + ny * ty + nz * tz; nx -= o * tx; ny -= o * ty; nz -= o * tz; const m = 1 / hypot(nx, ny, nz); nx *= m; ny *= m; nz *= m;
      const bx = ty * nz - tz * ny, by = tz * nx - tx * nz, bz = tx * ny - ty * nx;
      for (let g = 0; g < TOUR; g++) {
        const ca = CT[g] * q, sa = ST[g] * q, w3 = (j * TOUR + g) * 3, ax = bx * ca + nx * sa + tx * s, ay = by * ca + ny * sa + ty * s, az = bz * ca + nz * sa + tz * s;
        n[w3] = ax; n[w3 + 1] = ay; n[w3 + 2] = az; p[w3] = P[k] + ax * R; p[w3 + 1] = P[k + 1] + ay * R; p[w3 + 2] = P[k + 2] + az * R;
      }
    }
    this.pos.needsUpdate = this.nor.needsUpdate = true; return true;
  }
}

// Le dedans de la bouche, tendu entre les deux lèvres : sombre en haut, langue en bas.
const LANGUE = 5;
function dedans() {
  const n = CORPS + 1, g = new T.BufferGeometry(), ix = [], c = new Float32Array(n * LANGUE * 3), a = new T.Color('#4d0f1c'), b = new T.Color('#d4566a'), m = new T.Color();
  for (let j = 0; j < LANGUE; j++) for (let i = 0; i < n; i++) { m.copy(a).lerp(b, doux(.35, .85, j / (LANGUE - 1))).toArray(c, (j * n + i) * 3); if (j && i) { const q = j * n + i; ix.push(q - n - 1, q - 1, q, q - n - 1, q, q - n); } }
  g.setAttribute('position', new T.BufferAttribute(new Float32Array(n * LANGUE * 3), 3).setUsage(T.DynamicDrawUsage)); g.setAttribute('normal', new T.BufferAttribute(new Float32Array(n * LANGUE * 3).map((_, i) => i % 3 === 2 ? 1 : 0), 3)); g.setAttribute('color', new T.BufferAttribute(c, 3)); g.setIndex(ix);
  const o = new T.Mesh(g, pate('#ffffff', { suit: true, grain: .3, vertexColors: true, roughness: .45, sheen: 0 })); o.frustumCulled = false; o.visible = false; return o;
}

// L'œil ouvert : un galet sombre, brun chaud en bas, deux éclats. Un seul maillage par œil et un pour ses éclats.
function yeux() {
  const g = new T.SphereGeometry(1, 40, 28), p = g.attributes.position, c = new Float32Array(p.count * 3), a = new T.Color('#160a0b'), b = new T.Color('#6b3220'), m = new T.Color();
  for (let i = 0; i < p.count; i++) m.copy(a).lerp(b, doux(.1, .95, -p.getY(i)) * .85 * doux(-.2, .6, p.getZ(i))).toArray(c, i * 3); g.setAttribute('color', new T.BufferAttribute(c, 3));
  const e1 = new T.SphereGeometry(1, 16, 12).scale(.27, .235, .1).translate(-.3, .4, .87), e2 = new T.SphereGeometry(1, 12, 8).scale(.12, .1, .07).translate(.32, -.34, .89), e = mergeGeometries([e1, e2]);
  return { g, e, m: new T.MeshPhysicalMaterial({ vertexColors: true, roughness: .16, clearcoat: 1, clearcoatRoughness: .06 }), me: new T.MeshBasicMaterial({ color: '#fff6ec' }) };
}

const pose = { x: 0, y: 0, z: 0 };
export const inclinaison = () => pose;                           // à ajouter à la rotation de la tête

export function creerRegard(ctx) {
  const noir = pate(CACAO, { suit: true, roughness: .4, clearcoat: .5, grain: .3 }), levre = pate(LEVRE, { suit: true, roughness: .42, clearcoat: .3, grain: .3 }), pli = pate('#eba380', { suit: true, roughness: .6, grain: .3 });
  const g = new T.Group(); g.name = 'regard'; ctx.tete.add(g);
  const Y = yeux(), plein = t => .84 + .16 * (1 - t * t), cotes = [-1, 1].map(c => {
    const oeil = new T.Mesh(Y.g, Y.m), eclat = new T.Mesh(Y.e, Y.me), arc = new Trait(noir, plein), sourcil = new Trait(noir, t => .8 + .2 * (1 - t * t) - .1 * t * c), ride = new Trait(pli, t => .55 + .45 * (1 - t * t));
    oeil.receiveShadow = true; oeil.add(eclat); g.add(oeil, arc.mesh, sourcil.mesh, ride.mesh);
    return { c, oeil, eclat, arc, sourcil, ride, couvert: false, ferme: new Ressort(0, 3, .85), gx: new Ressort(0, 6, .78), gy: new Ressort(0, 6, .78), haut: new Ressort(0, 2.6, .55), penche: new Ressort(0, 2.4, .65), retard: 0 };
  });
  const haute = new Trait(levre, plein), basse = new Trait(levre, plein), gorge = dedans(); g.add(gorge, haute.mesh, basse.mesh);
  const R = { sourire: new Ressort(.35, 1.7, .72), large: new Ressort(0, 2.2, .62), ouvre: new Ressort(0, 4, .6), rond: new Ressort(0, 3, .9), cote: new Ressort(0, 2, .6), avance: new Ressort(0, 3, .6), nez: new Ressort(0, 3, .55), rx: new Ressort(0, 1.15, .62), ry: new Ressort(0, 1.05, .66), rz: new Ressort(0, .95, .62) };
  const ressorts = [...Object.values(R), ...cotes.flatMap(o => [o.ferme, o.gx, o.gy, o.haut, o.penche])];
  const rose = new T.Color(LEVRE), vif = new T.Color(BAUME);

  // --- humeurs, de 0 à 1, et leurs minuteries en secondes
  let calme = 0, ravi = 0, surprise = 0, rire = 0, bisou = 0, baume = 0, lasse = 0;
  let clin = 9, prochain = 2.4, double = false, garde = 0, contact = false, depuis = 0, pose0x = 0, pose0y = 0, chatouille = 0, ri = false, sens = 1;
  let plie = false, fx = 0, fy = 0, fixe = 0, immobile = 0, ax = 0, ay = 0, souffle = 0, phase = 0, battement = 0, fatigue = 0;
  const cligner = () => { if (clin > .35) clin = 0; };
  function rigoler(x) { if (chatouille > 0) return; chatouille = 2.6; rire = 1; battement = 0; sens = Math.sign(x) || 1; }
  function surprendre() { if (surprise > .1 || rire > .5) return; garde = 0; surprise = 1; R.rx.vit -= .32; }
  function ravir() { ravi = 1; surprise = min(surprise, .25); garde = 0; prochain = 1.9; R.rz.vit += .22 * sens; }
  // Petits élans du rire : la tête et la bouche reçoivent des poussées de plus en plus faibles.
  const ELANS = [0, .19, .37, .56, .78];

  function humeurs(dt, e, outil) {
    const v = min(1.5, e.vitesse || 0), touche = !!e.contact, main = ctx.outils?.main, nappe = main?.nappe, tenue = !!(main?.tient && nappe?.etat);
    if (touche && !contact) { depuis = 0; pose0x = e.p.x; pose0y = e.p.y; ri = false; R.ry.vit += .16 * tanh(e.p.x * 1.5); R.rx.vit -= .12 * tanh(e.p.y); }
    if (!touche && contact) garde = .3 + .9 * calme + .3 * random();
    contact = touche; if (touche) depuis += dt; else garde = max(0, garde - dt); chatouille = max(0, chatouille - dt);
    calme += ((touche ? 1 : cotes[0].couvert && cotes[1].couvert ? .9 : 0) - calme) * dt / (touche ? 3.2 + v * 2 : 11);
    ravi = max(0, ravi - dt / 5.5); surprise = max(0, surprise - dt / 1.25); rire = max(0, rire - dt / 1.15); bisou = max(0, bisou - dt / 1.3);
    // un doigt qui s'enfonce dans la joue et y reste
    if (touche && !outil && !tenue && !ri && depuis > .1 && depuis < .8 && hypot(abs(e.p.x) - .55, e.p.y + .25) < .3 && hypot(e.p.x - pose0x, e.p.y - pose0y) < .1) { ri = true; rigoler(e.p.x); }
    if (rire > 0) { const av = battement; battement += dt; for (let i = 0; i < ELANS.length; i++) if (av <= ELANS[i] && battement > ELANS[i]) { const f = 1 - i * .17; R.rx.vit -= .30 * f; R.ouvre.vit += 1.0 * f; R.rz.vit += .16 * f * sens * (i % 2 ? -1 : 1); } }
    // la nappe du masque se lève sous les doigts ; 'arrache' arrive par reagir quand elle est partie
    if (tenue && !plie && nappe.course > .16) { plie = true; surprendre(); } else if (!tenue) plie = false;
  }

  function regarder(dt, e) {                                     // les yeux sautent d'un point à l'autre, puis glissent avec l'outil
    const loin = abs(e.p.x) > 3.4 || abs(e.p.y) > 3, bouge = hypot(e.p.x - ax, e.p.y - ay); ax = e.p.x; ay = e.p.y; immobile = bouge > .004 ? 0 : immobile + dt; fixe += dt;
    const absent = loin || immobile > 3.5 || ravi > .35, tx = absent ? 0 : e.p.x, ty = absent ? .05 : e.p.y, ecart = hypot(tx - fx, ty - fy);
    if (ecart > .3 && fixe > .16) { fx = tx; fy = ty; fixe = 0; if (ecart > 1.1 && random() < .5) cligner(); } else if (absent && fixe > 1.4 + random() * 90 * dt) { fx = (random() - .5) * .35; fy = .05 + (random() - .5) * .22; fixe = 0; } else if (!absent) { const k = 1 - exp(-dt * 9); fx += (tx - fx) * k; fy += (ty - fy) * k; }
    const pres = absent ? 0 : exp(-(fx * fx + (fy + .03) ** 2) * 3);   // tout près du nez, les yeux se rejoignent un peu
    for (const o of cotes) { o.gx.but = tanh(fx * .95) - o.c * .42 * pres; o.gy.but = tanh((fy - OY) * .9); }
  }

  function temps(t, dt, e) {
    if (!(dt > 0)) return; const outil = ctx.enMain === 'main' ? null : ctx.enMain ?? null; humeurs(dt, e, outil); regarder(dt, e);
    // souffle : on inspire plus vite qu'on n'expire, plus lentement quand on s'apaise
    phase = (phase + dt / mix(3.7, 5.6, calme)) % 1; souffle = phase < .4 ? .5 - .5 * cos(PI * phase / .4) : .5 + .5 * cos(PI * (phase - .4) / .6);
    // la mousse qui s'approche du nez ; elle s'y habitue
    const dn = hypot(e.p.x, e.p.y + .03), chat = outil === 'mousse' ? 1 - doux(.2, .52, dn) : 0; lasse += ((chat > .3 ? 1 : 0) - lasse) * dt / (chat > .3 ? 2.6 : 3.5); const nez = chat * (1 - .6 * lasse);
    // clignements
    prochain -= dt; clin += dt; if (prochain < 0) { if (!ctx.fige) cligner(); double = !double && random() < .18; prochain = double ? .32 : 2.2 + random() * 3.8 + calme; }
    const lent = 1 + .7 * calme, cl = clin / lent, paupiere = cl < .07 ? doux(0, .07, cl) : cl < .11 ? 1 : 1 - doux(.11, .29, cl);
    const etonne = doux(0, .35, surprise), hilare = doux(0, .3, rire), content = doux(0, .3, ravi), baiser = bisou > 0 ? sin(PI * borne((1 - bisou) / .62)) * (bisou > .38 ? 1 : 0) : 0, fatigueBut = calme * .22; fatigue += (fatigueBut - fatigue) * dt * .8;
    const clos = (contact && depuis > .05) || garde > 0;

    for (const o of cotes) {
      const pareil = o.couvert || hilare > .5 || (clos && etonne < .3 && content < .5) || baiser > .3, but = pareil ? 1 : max(fatigue * (1 - etonne) * (1 - content), nez * (o.c > 0 ? .5 : .4)) - .06 * etonne;
      // un œil se rouvre toujours un rien avant l'autre
      if (but < o.ferme.but - .3) { o.retard += dt; if (o.retard > (o.c * sens > 0 ? .09 : 0)) o.ferme.but = but; } else { o.ferme.but = but; o.retard = 0; }
      o.ferme.f = but > .9 ? (hilare > .5 ? 4.5 : 2.7) : etonne > .2 ? 5 : 1.9;
      o.haut.but = .062 * etonne + .026 * content + .02 * hilare - .012 * calme - .032 * nez + .016 * o.gy.v * (1 - o.ferme.v) + .012 * baiser + .003 * souffle;
      o.penche.but = .10 * calme + .07 * etonne - .20 * nez + .05 * hilare;   // + : la pointe intérieure monte
    }
    R.sourire.but = .34 + .26 * calme + .62 * content + .5 * hilare - .42 * etonne * (1 - content) - .34 * nez; R.large.but = .35 * calme * .5 + 1 * content + .75 * hilare - 1.25 * etonne * (1 - content) - .55 * nez - 2.0 * baiser;
    R.ouvre.but = .62 * hilare + .55 * etonne * (1 - content) + .52 * content * doux(.45, .8, ravi); R.rond.but = max(etonne * (1 - content), baiser); R.cote.but = nez * .02 * (e.p.x > 0 ? -1 : 1) + .012 * hilare * sens; R.avance.but = baiser; R.nez.but = nez + .2 * hilare;

    // la tête suit les yeux, plus tard et bien moins ; sous la main, elle s'y pose
    const eveil = 1 - borne(cotes[0].ferme.v), gx = (cotes[0].gx.v + cotes[1].gx.v) / 2, gy = (cotes[0].gy.v + cotes[1].gy.v) / 2, px = contact ? tanh(e.p.x * 1.4) : 0, py = contact ? tanh(e.p.y) : 0;
    R.ry.but = .075 * gx * eveil + .03 * px - .05 * nez * (e.p.x > 0 ? 1 : -1); R.rx.but = -.05 * gy * eveil - .02 * py + .03 * calme * (1 - eveil) - .045 * nez - .05 * etonne - .012 * souffle - .015 * hilare + .02 * baiser; R.rz.but = -.045 * px * calme - .02 * gx * eveil + .035 * content * sens + .025 * nez;

    const n = Math.ceil(min(dt, .1) / .008), h = min(dt, .1) / n; for (let k = 0; k < n; k++) for (let i = 0; i < ressorts.length; i++) ressorts[i].pas(h);
    pose.x = borne(R.rx.v, -.15, .13); pose.y = borne(R.ry.v, -.15, .15); pose.z = borne(R.rz.v, -.1, .1);
    if (appui.uNez) appui.uNez.value = R.nez.v;
    dessiner(paupiere, content, hilare);
  }

  function dessiner(paupiere, content, hilare) {
    const nez = R.nez.v;
    for (const o of cotes) {
      const c = o.c, f = min(1.15, max(o.ferme.v, paupiere)), k = doux(0, .62, f), a = doux(.58, 1, f), ouvert = 1 - k, gx = o.gx.v * .043 * ouvert, gy = o.gy.v * .036 * ouvert, x = c * OX + gx, y = OY + gy - .012 * k, grand = 1 + .07 * content - .1 * min(0, f);
      o.oeil.visible = f < .68; o.eclat.visible = f < .5;
      if (o.oeil.visible) {
        const z = relief(x, y), d = .03, nx = relief(x - d, y) - relief(x + d, y), ny = relief(x, y - d) - relief(x, y + d), q = presser(x, y);
        o.oeil.position.set(x + q.x, y + q.y, z + q.z - .008); o.oeil.rotation.set(-Math.atan2(ny, 2 * d) * .8, Math.atan2(nx, 2 * d) * .8, 0);
        o.oeil.scale.set(mix(.074, .086, k) * grand, mix(.094, .027, k) * grand, mix(.05, .036, k)); o.eclat.position.set(-o.gx.v * .1, -o.gy.v * .08, 0); o.eclat.scale.setScalar(1 + .12 * content);
      }
      const arc = o.arc; arc.mesh.visible = f > .6 && !(o.couvert && o.ferme.v > .93);
      if (arc.mesh.visible) { arc.x = c * (OX + .002); arc.w = mix(.061, .108, a); arc.d = .068 * a + .05 * max(0, f - 1) + .016 * hilare; arc.y = mix(OY - .012, OY + .032, a) + .016 * hilare; arc.r = c * (.02 - .1 * nez); arc.e = mix(.026, .034, a); arc.haut = .01; arc.rond = .45; arc.poser(); }
      const s = o.sourcil; s.x = c * (.39 - .022 * max(0, nez)); s.y = .345 + o.haut.v; s.w = .098; s.d = -.029 - .16 * max(0, o.haut.v) + .012 * max(0, nez); s.r = -c * (.05 + o.penche.v); s.e = .032; s.haut = .012; s.poser();
      const r = o.ride; r.mesh.visible = nez > .24; if (r.mesh.visible) { r.x = c * .115; r.y = .115; r.w = .04; r.r = c * .75; r.d = -.008; r.e = .018 * doux(.2, .7, nez); r.haut = -.005; r.poser(); }
    }
    const s = R.sourire.v, o = max(0, R.ouvre.v) * .085, b = R.avance.v, w = max(.034, .102 + .034 * R.large.v), rond = borne(R.rond.v), d = (.026 + .056 * s) * (1 - .8 * rond), ep = .0215 * (1 + .85 * baume) * (1 + .35 * max(0, b)) * (1 - .22 * borne(o / .05) * (1 - rond)), part = borne(o / .03), yc = -.412 + d * .55 + .01 * rond;
    const y1 = yc + (o * .5) * rond, haut = .006 + .03 * max(0, b) + .004 * baume;
    haute.x = basse.x = R.cote.v; haute.y = basse.y = y1; haute.w = basse.w = w; haute.rond = basse.rond = part * mix(.55, 1, rond); haute.r = basse.r = R.cote.v * 2.2; haute.e = basse.e = ep; haute.haut = basse.haut = haut;
    haute.d = mix(d, d * .42, part * (1 - rond)) - o * .5 * rond - baume * .011 * (1 - part) ; basse.d = d + o * mix(1, .5, rond) + baume * .011 * (1 - part);
    const bouge = haute.poser() | basse.poser(); basse.mesh.visible = part > .02 || baume > .02; gorge.visible = o > .004;
    if (gorge.visible && bouge) { const p = gorge.geometry.attributes.position, q = p.array, A = haute.P, B = basse.P, n = (CORPS + 1) * 3; for (let j = 0; j < LANGUE; j++) { const k = j / (LANGUE - 1); for (let i = 0; i < n; i++) q[j * n + i] = mix(A[i], B[i], k); } p.needsUpdate = true; }
  }

  temps(0, .001, { p: { x: 9, y: 9 }, vitesse: 0, contact: false });
  return {
    g, temps, inclinaison, ravir,
    respiration: () => souffle,                                  // 0 vide, 1 plein
    humeur: () => ({ calme, ravi, surprise, rire, bisou }),   // pour l'établi seulement
    couvrir(cote, b) { const o = cotes[cote < 0 ? 0 : 1]; o.couvert = !!b; if (!b) garde = max(garde, .45); },
    levres(k) { baume = borne(k); levre.color.copy(rose).lerp(vif, baume); levre.roughness = mix(.42, .15, baume); levre.clearcoat = mix(.3, 1, baume); levre.clearcoatRoughness = mix(.55, .1, baume); },
    reagir(id, e) {
      if (id === 'rire') rigoler(e?.p?.x ?? 1); else if (id === 'decolle') surprendre(); else if (id === 'arrache' || id === 'fini' || id === 'ravi') ravir();
      else if (id === 'levres') { bisou = 1; } else if (id === 'cligner') cligner();
    },
  };
}
