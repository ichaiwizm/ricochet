/* Dessine tous les Plans et leurs éclats en quelques appels. Après `ajouter`, toutes les poses sont dans le repère du MONDE.

   assemblage(scene) → {
     ajouter(plan, {p, q}) → poignee        l'immeuble entier, tout de suite
     bouger(poignee, id, p, q)              pièce ou éclat ; n'alloue rien, copie les valeurs
     remplacer(poignee, id, eclats[])       la pièce (ou l'éclat) laisse place à ses éclats ; [] la fait disparaître
     pencher(poignee, d, s, hauteur)        pièces jamais bougées : décalées de d + (s[0], s[1]) × (y / hauteur)²
     remettre(poignee)                      immeuble intact à sa pose de départ, sans rien rebâtir
     retirer(poignee), vider(), avancer(), etat() → chiffres, liberer() }
   Une pièce remplacée reste visible jusqu'à ce que ses éclats soient bâtis, une à quelques images plus tard.

   Comment : les sommets dorment dans des pages communes et portent le numéro de leur pièce ; la pose de chaque pièce est
   deux points d'une petite image lue par la carte graphique. Détacher, bouger ou cacher ne coûte que l'écriture de huit
   nombres, sans appel de dessin de plus. Safari n'a donc pas à émuler les dessins multiples de BatchedMesh. */
import * as THREE from 'three';
import { commune } from './matiere.js';
import { Sac, batirEclat, batirPiece, dehors, habit } from './formes-pieces.js';

// Dans une page, les triangles qui portent ombre descendent depuis MILIEU, les autres montent : chaque passe lit une seule plage.
const SOMMETS = 65535, MILIEU = 3 * 16384, INDICES = MILIEU + 3 * 36864, LARGE = 512, PAR_RANG = LARGE / 2, TABLE = 256, MS = 4;
// Le tour des papiers collés se dessine à part, et seulement à moins de PRES mètres : plus loin il fait un pixel ou deux (champ de 46°).
const FLANCS = 3 * 32768, PRES = 30, CHAMP = Math.tan(23 * Math.PI / 180);

/* ---------- Les poses : une image de huit nombres par pièce. Les 256 premières places disent le penchant des immeubles ---------- */
// place de pièce : x y z, état (0 cachée, 1 libre, 1 + k suit l'immeuble k) ; quaternion. Place d'immeuble : d, 1/hauteur ; s, y du sol.
const LIRE = `
uniform highp sampler2D uPoses; uniform bool uIncline; attribute float place;   // numéro de pièce × 16 + numéro de matière
int numeroPiece() { return int(place / 16.0); }
vec3 tourner(vec4 q, vec3 v) { return v + 2.0 * cross(q.xyz, cross(q.xyz, v) + q.w * v); }
vec4 lirePose(int n, int k) { return texelFetch(uPoses, ivec2((n % ${PAR_RANG}) * 2 + k, n / ${PAR_RANG}), 0); }`;
const PLACER = `
{ int n = numeroPiece(); vec4 a = lirePose(n, 0);
  transformed = a.w < 0.5 ? a.xyz : a.xyz + tourner(lirePose(n, 1), transformed);
  if (uIncline && a.w > 1.5) { int k = int(a.w - 0.5); vec4 d = lirePose(k, 0), s = lirePose(k, 1); float h = max(0.0, transformed.y - s.z) * d.w; transformed += d.xyz + vec3(s.x, 0.0, s.y) * h * h; } }`;
function poses() {
  const u = { value: null }; let T, sale, envoi, neuve, libres, haut = TABLE, plein, version = 0;
  function image(rangs) {
    const avant = T; T = new Float32Array(rangs * LARGE * 4); if (avant) T.set(avant);
    sale = new Uint8Array(rangs); envoi = new Uint8Array(rangs); neuve = true; plein = rangs * PAR_RANG; u.value?.dispose();
    const t = u.value = new THREE.DataTexture(T, LARGE, rangs, THREE.RGBAFormat, THREE.FloatType); t.onUpdate = () => { envoi.fill(0); neuve = false; }; t.needsUpdate = true;
    plages = Array.from({ length: rangs }, () => ({ start: 0, count: 0 }));
  }
  let plages; libres = []; image(64);
  return {
    u, prendre() { if (libres.length) return libres.pop(); if (haut === plein) image(plein / PAR_RANG * 2); return haut++; },
    rendre(n) { this.etat(n, 0); libres.push(n); },
    etat(n, e) {
      const o = n * 8 + 3;
      if (T[o] === e) return;
      T[o] = e; sale[n / PAR_RANG | 0] = 1;
    },
    lire: n => T[n * 8 + 3],
    ecrire(n, p, q) {
      const o = n * 8, f = Math.fround;
      if (T[o] === f(p[0]) && T[o + 1] === f(p[1]) && T[o + 2] === f(p[2]) &&
          T[o + 4] === f(q[0]) && T[o + 5] === f(q[1]) && T[o + 6] === f(q[2]) && T[o + 7] === f(q[3])) return;
      T[o] = p[0]; T[o + 1] = p[1]; T[o + 2] = p[2];
      T[o + 4] = q[0]; T[o + 5] = q[1]; T[o + 6] = q[2]; T[o + 7] = q[3];
      sale[n / PAR_RANG | 0] = 1;
    },
    pencher(k, x, y, z, inverse, dx, dz, sol) {
      const o = k * 8, f = Math.fround;
      if (T[o] === f(x) && T[o + 1] === f(y) && T[o + 2] === f(z) && T[o + 3] === f(inverse) &&
          T[o + 4] === f(dx) && T[o + 5] === f(dz) && T[o + 6] === f(sol)) return;
      T[o] = x; T[o + 1] = y; T[o + 2] = z; T[o + 3] = inverse;
      T[o + 4] = dx; T[o + 5] = dz; T[o + 6] = sol; sale[k / PAR_RANG | 0] = 1;
    },
    get version() { return version; },
    envoyer() {
      if (!sale.includes(1)) return;
      let n = 0; for (let i = 0; i < sale.length; i++) { if (sale[i]) { envoi[i] = 1; sale[i] = 0; } n += envoi[i]; }
      ++version;
      const t = u.value, l = t.updateRanges; l.length = 0;
      if (!neuve && n < 40) for (let i = 0; i < envoi.length; i++) if (envoi[i]) { const g = plages[i]; g.start = i * LARGE * 4; g.count = LARGE * 4; l.push(g); }
      t.needsUpdate = true;
    },
    occupees: () => haut - TABLE - libres.length, liberer() { u.value.dispose(); },
  };
}

/* ---------- Une page : un appel de dessin, des places rendues puis reprises ---------- */
/** Places libres d'un tableau, triées, recollées quand deux voisines se libèrent. */
class Reserve {
  constructor(n) { this.n = n; this.d = [0]; this.t = [n]; }
  prendre(n) { for (let i = 0; i < this.d.length; i++) if (this.t[i] >= n) { const o = this.d[i]; if (this.t[i] === n) { this.d.splice(i, 1); this.t.splice(i, 1); } else { this.d[i] += n; this.t[i] -= n; } return o; } return -1; }
  rendre(o, n) {
    let a = 0, b = this.d.length; while (a < b) { const m = a + b >> 1; if (this.d[m] < o) a = m + 1; else b = m; }
    const av = a > 0 && this.d[a - 1] + this.t[a - 1] === o, ap = a < this.d.length && o + n === this.d[a];
    if (av && ap) { this.t[a - 1] += n + this.t[a]; this.d.splice(a, 1); this.t.splice(a, 1); } else if (av) this.t[a - 1] += n; else if (ap) { this.d[a] = o; this.t[a] += n; } else { this.d.splice(a, 0, o); this.t.splice(a, 0, n); }
  }
  /** Première place au-delà de laquelle tout est libre. */
  get fin() { const i = this.d.length - 1; return i >= 0 && this.d[i] + this.t[i] === this.n ? this.d[i] : this.n; }
  get vide() { return this.t[0] === this.n; }
}
const FICHE = [['position', Float32Array, 3], ['normal', Int8Array, 4, true], ['uv', Float32Array, 2], ['color', Uint8Array, 4, true], ['place', Float32Array, 1]];
// Le dessin du soleil lit toujours les faces d’origine, y compris derrière la caméra.
// À droite de MILIEU, la caméra peut réunir les plages visibles dans le même tampon.
// Les éclats n’empruntent jamais ce chemin.
// Sur une pièce intacte, le sens de chaque triangle reste le même. Conserver assez de marge
// pour tout un cube autour de l’œil évite de refaire le tri à chaque pas ou rotation.
// La normale vient du contour réel et non de la teinte ou de la normale du papier froissé.
const MARGE = 3;
function plansDesFaces(sac, monde) {
  const plans = new Float32Array((sac.faces.n + sac.bords.n) / 3 * 4);
  let k = 0;
  for (const { t, n } of [sac.faces, sac.bords]) for (let i = 0; i < n; i += 3, k += 4) {
    const a = 3 * t[i], b = 3 * t[i + 1], c = 3 * t[i + 2];
    const x = monde[a], y = monde[a + 1], z = monde[a + 2];
    const u = monde[b] - x, v = monde[b + 1] - y, w = monde[b + 2] - z;
    const r = monde[c] - x, s = monde[c + 1] - y, h = monde[c + 2] - z;
    const nx = v * h - w * s, ny = w * r - u * h, nz = u * s - v * r;
    const poids = Math.abs(nx) + Math.abs(ny) + Math.abs(nz);
    // Garder les triangles presque plats et ceux vus de profil, même aux limites des arrondis.
    if (poids < 1e-7) continue;
    const U = u - r, V = v - s, W = w - h;
    const longueur = Math.sqrt(Math.max(u*u + v*v + w*w, r*r + s*s + h*h, U*U + V*V + W*W));
    plans[k] = nx / longueur; plans[k + 1] = ny / longueur; plans[k + 2] = nz / longueur;
    plans[k + 3] = (nx * x + ny * y + nz * z - (MARGE + 1) * poids) / longueur;
  }
  return plans;
}
function retenir(I, debut, fin, dest, n, plans, k, zone, seuil) {
  if (!zone) {
    if (n + fin - debut > dest.length) return -1;
    for (let i = debut; i < fin; i++) dest[n++] = I[i];
  } else {
    const { x, y, z } = zone;
    for (let i = debut; i < fin; i += 3, k += 4) {
      if (plans[k] * x + plans[k + 1] * y + plans[k + 2] * z + seuil < plans[k + 3]) continue;
      if (n + 3 > dest.length) return -1;
      dest[n++] = I[i]; dest[n++] = I[i + 1]; dest[n++] = I[i + 2];
    }
  }
  return n;
}
function seuilDeProfil({min, max}, oeil, pas) {
  const x = Math.max(oeil.x - min.x, max.x - oeil.x) + MARGE;
  const y = Math.max(oeil.y - min.y, max.y - oeil.y) + MARGE;
  const z = Math.max(oeil.z - min.z, max.z - oeil.z) + MARGE;
  return pas * (x * x + y * y + z * z);
}
class Cadre {
  constructor() {
    this.zone = new THREE.Vector3(); this.precision = 0; this.dos = false;
    this.pieces = new Set(); this.plages = []; this.reclasser = true; this.sale = true;
    this.bords = null; this.compte = -1; this.faces = 0;
  }
  classer() {
    const plages = this.plages; plages.length = 0;
    for (const e of this.pieces) {
      if (e.no) plages.push({ e, bord: false, debut: MILIEU - e.o - e.no, fin: MILIEU - e.o, plan: 0 });
      if (e.nb) plages.push({ e, bord: true, debut: e.b, fin: e.b + e.nb, plan: e.no / 3 * 4 });
    }
    // Conserver l’ordre exact des triangles, même après réemploi des places libérées.
    plages.sort((a, b) => a.bord - b.bord || a.debut - b.debut);
    this.reclasser = false;
  }
  preparer(page, oeil, pas) {
    if (!this.sale) return;
    this.precision = pas; this.zone.copy(oeil);
    const zone = pas ? this.zone : null;
    this.sale = false;
    if (this.reclasser) this.classer();
    const I = page.g.index.array;
    this.dos = !!zone && this.plages.some(({ e }) => e.immeuble.visible && e.immeuble.immobile);
    const filtrer = this.dos || this.plages.some(({ e }) => !e.immeuble.visible);
    if (filtrer) {
      this.bords ??= I.slice(MILIEU);
      let n = MILIEU, dernier, seuil; this.faces = 0;
      for (const { e, bord, debut, fin, plan } of this.plages) {
        const a = e.immeuble;
        if (!a.visible) continue;
        if (zone && dernier !== a) { dernier = a; seuil = seuilDeProfil(a.boite, oeil, pas); }
        const source = bord ? this.bords : I;
        n = retenir(source, debut, fin, I, n, e.plans, plan, a.immobile ? zone : null, seuil);
        if (n === -1) break;
        if (!bord) this.faces = n - MILIEU;
      }
      if (n !== -1) {
        this.compte = n - MILIEU;
        if (this.compte) { page.salir(5, MILIEU, this.compte); page.envoyer(); }
        return;
      }
    }
    // Vue entière ou trop de faces pour tenir à droite. Reprendre le dessin original.
    if ((filtrer || this.compte >= 0) && this.bords) {
      I.set(this.bords.subarray(0, page.fin - MILIEU), MILIEU);
      page.salir(5, MILIEU, page.fin - MILIEU);
      page.envoyer();
    }
    this.compte = -1;
  }
}

class Page {
  constructor(scene, matieres, ville) {
    const g = this.g = new THREE.BufferGeometry(); this.v = new Reserve(SOMMETS); this.o = new Reserve(MILIEU); this.i = new Reserve(INDICES - MILIEU); this.f = new Reserve(FLANCS); this.debut = this.fin = MILIEU; this.suivis = []; this.voisins = [];
    for (const [nom, Type, n, normalise] of FICHE) { const a = new THREE.BufferAttribute(new Type(SOMMETS * n), n, normalise); g.setAttribute(nom, a); this.suivre(a); }
    const x = new THREE.BufferAttribute(new Uint16Array(INDICES), 1); g.setIndex(x); this.suivre(x); g.setDrawRange(0, 0);
    const m = this.m = new THREE.Mesh(g, matieres.vue); m.customDepthMaterial = matieres.ombre; m.castShadow = m.receiveShadow = true; m.frustumCulled = false; m.matrixAutoUpdate = false; m.raycast = () => {};
    m.onBeforeShadow = () => g.setDrawRange(this.debut, MILIEU - this.debut); m.onAfterShadow = () => g.setDrawRange(this.debut, this.fin - this.debut); m.name = 'carton'; scene.add(m);
    if (ville) {
      const cadre = this.cadre = new Cadre();
      m.onBeforeRender = () => { if (cadre.compte >= 0) g.setDrawRange(MILIEU, cadre.compte); };
      m.onAfterRender = () => g.setDrawRange(this.debut, this.fin - this.debut);
      // Seules les grandes faces opaques inscrivent leur profondeur avant de peindre.
      // Les listes sont déjà triées et les sommets restent dans le même tampon.
      const masque = this.masque = new THREE.Mesh(g, matieres.profondeur);
      masque.frustumCulled = masque.matrixAutoUpdate = masque.visible = false;
      masque.name = 'profondeur du carton'; masque.renderOrder = -10; masque.raycast = () => {};
      masque.onBeforeRender = () => {
        if (cadre.compte >= 0) g.setDrawRange(MILIEU, cadre.faces);
        else g.setDrawRange(this.debut, MILIEU - this.debut);
      };
      masque.onAfterRender = m.onAfterRender;
      scene.add(masque);
    }
    const h = this.h = new THREE.BufferGeometry(), y = new THREE.BufferAttribute(new Uint16Array(FLANCS), 1); for (const [nom] of FICHE) h.setAttribute(nom, g.attributes[nom]); h.setIndex(y.setUsage(THREE.DynamicDrawUsage)); h.setDrawRange(0, 0); this.tourne = new Uint16Array(FLANCS); this.plage = { start: 0, count: 0 }; this.refaire = false;
    const b = this.tours = new THREE.Mesh(h, matieres.vue); b.receiveShadow = true; b.frustumCulled = b.matrixAutoUpdate = b.visible = false; b.raycast = () => {}; b.name = 'tour des papiers'; scene.add(b);
  }
  /** Ne garde que les tours des immeubles proches. La liste n'est recopiée que si l'un d'eux s'approche, s'éloigne ou change. */
  approcher(camera, seuil, oeil, pas, profondeur) {
    this.cadre.preparer(this, oeil, pas);
    this.masque.visible = profondeur && this.m.visible && (this.cadre.compte >= 0 ? this.cadre.faces > 0 : this.debut < MILIEU);
    const e = camera.matrixWorld.elements, k = camera.isPerspectiveCamera ? Math.tan(camera.fov * Math.PI / 360) / CHAMP : 0;
    for (const v of this.voisins) { const d = (Math.hypot(v.x - e[12], v.z - e[14]) - v.r) * k, pres = d < seuil + (v.pres ? 3 : 0); if (pres !== v.pres) { v.pres = pres; this.refaire = true; } }
    if (!this.refaire) return; this.refaire = false;
    const x = this.h.index, l = x.updateRanges; let n = 0; for (const v of this.voisins) if (v.pres && v.de.visible) { for (let i = v.a; i < v.b; i++) x.array[n++] = this.tourne[i]; }
    this.h.setDrawRange(0, n); this.tours.visible = n > 0; if (!n) return; l.length = 0; this.plage.count = n; l.push(this.plage); x.needsUpdate = true;
  }
  suivre(a) { a.setUsage(THREE.DynamicDrawUsage); this.suivis.push({ a, bas: Infinity, haut: 0, plage: { start: 0, count: 0 } }); }
  salir(k, o, n) { const s = this.suivis[k], t = s.a.itemSize; s.bas = Math.min(s.bas, o * t); s.haut = Math.max(s.haut, (o + n) * t); }
  /** Copie le sac. Rend faux quand la page n'a plus la place. */
  poser(sac, e, place) {
    const F = sac.faces, B = sac.bords, H = sac.flancs, v = this.v.prendre(sac.nv); if (v < 0) return false;
    const o = F.n ? this.o.prendre(F.n) : 0, b = B.n ? this.i.prendre(B.n) : 0, f = H.n ? this.f.prendre(H.n) : 0;
    if (o < 0 || b < 0 || f < 0) { this.v.rendre(v, sac.nv); if (o >= 0 && F.n) this.o.rendre(o, F.n); if (b >= 0 && B.n) this.i.rendre(b, B.n); if (f >= 0 && H.n) this.f.rendre(f, H.n); return false; }
    const S = this.suivis, copie = [sac.P, sac.N, sac.U, sac.C];
    for (let k = 0; k < 4; k++) { const a = S[k].a; a.array.set(copie[k].subarray(0, sac.nv * a.itemSize), v * a.itemSize); this.salir(k, v, sac.nv); }
    const L = S[4].a.array; for (let k = 0; k < sac.nv; k++) L[v + k] = place * 16 + sac.K[k]; this.salir(4, v, sac.nv);
    const I = S[5].a.array, x = MILIEU - o - F.n, y = MILIEU + b;
    for (let k = 0; k < F.n; k++) I[x + k] = F.t[k] + v; for (let k = 0; k < B.n; k++) I[y + k] = B.t[k] + v; if (F.n) this.salir(5, x, F.n); if (B.n) this.salir(5, y, B.n);
    if (this.cadre) {
      const c = this.cadre;
      c.pieces.add(e); c.reclasser = c.sale = true; e.immeuble.pages.add(this);
      if (c.bords && B.n) c.bords.set(I.subarray(y, y + B.n), b);
    }
    if (H.n) { for (let k = 0; k < H.n; k++) this.tourne[f + k] = H.t[k] + v; this.refaire = true; } e.f = f; e.nf = H.n;
    e.page = this; e.v = v; e.nv = sac.nv; e.o = o; e.no = F.n; e.b = b; e.nb = B.n; return true;
  }
  oter(e) {
    const I = this.suivis[5].a.array, x = MILIEU - e.o - e.no, y = MILIEU + e.b; this.v.rendre(e.v, e.nv);
    if (e.no) { I.fill(0, x, x + e.no); this.salir(5, x, e.no); this.o.rendre(e.o, e.no); } if (e.nb) { I.fill(0, y, y + e.nb); this.salir(5, y, e.nb); this.i.rendre(e.b, e.nb); }
    if (this.cadre) {
      const c = this.cadre;
      c.pieces.delete(e); c.reclasser = c.sale = true;
      if (c.bords && e.nb) c.bords.fill(0, e.b, e.b + e.nb);
    }
    if (e.nf) { this.tourne.fill(0, e.f, e.f + e.nf); this.f.rendre(e.f, e.nf); this.refaire = true; } e.page = null;
  }
  envoyer() {
    for (let k = 0; k < this.suivis.length; k++) {
      const s = this.suivis[k]; if (s.haut <= s.bas) continue; const g = s.plage, l = s.a.updateRanges;   // three vide la liste une fois l'envoi fait
      if (l.length) { const fin = Math.max(g.start + g.count, s.haut); g.start = Math.min(g.start, s.bas); g.count = fin - g.start; } else { g.start = s.bas; g.count = s.haut - s.bas; l.push(g); }
      s.a.needsUpdate = true; s.bas = Infinity; s.haut = 0;
    }
    this.debut = MILIEU - this.o.fin; this.fin = MILIEU + this.i.fin; this.g.setDrawRange(this.debut, this.fin - this.debut);
  }
  liberer() { this.masque?.removeFromParent(); this.m.removeFromParent(); this.tours.removeFromParent(); this.g.dispose(); this.h.dispose(); }
}

/* ---------- Matières : celles de style/matiere.js, qui lisent en plus la pose ---------- */
function brancher(m, u, incline, avant, cle) {
  m.onBeforeCompile = (s, r) => {
    avant?.(s, r); s.uniforms.uPoses = u; s.uniforms.uIncline = incline;
    s.vertexShader = s.vertexShader.replace('attribute vec2 couche;', '#define couche vec2(mod(place, 16.0), 0.0)');   // tient dans `place`
    s.vertexShader = s.vertexShader.replace('#include <common>', '#include <common>' + LIRE).replace('#include <begin_vertex>', '#include <begin_vertex>' + PLACER)
      .replace('#include <beginnormal_vertex>', '#include <beginnormal_vertex>\nobjectNormal = tourner(lirePose(numeroPiece(), 1), objectNormal);');
  };
  m.customProgramCacheKey = () => 'poses' + cle; return m;
}
function habillage(u) {
  const c = commune({ sommets: true }), vue = c.clone(); vue.defines = { ...c.defines };
  const incline = { value: false };
  return { incline, vue: brancher(vue, u, incline, c.onBeforeCompile, c.customProgramCacheKey()),
    profondeur: brancher(new THREE.MeshDepthMaterial({ colorWrite: false }), u, incline, null, 'profondeur'),
    ombre: brancher(new THREE.MeshDepthMaterial(), u, incline, null, 'ombre') };
}

const DROIT = [0, 0, 0, 1], ICI = [0, 0, 0];
function composer(P, Q, p, q) {
  const [x, y, z, w] = Q, [a, b, c] = p, [i, j, k, l] = q, tx = 2 * (y * c - z * b), ty = 2 * (z * a - x * c), tz = 2 * (x * b - y * a);
  return { p: [P[0] + a + w * tx + y * tz - z * ty, P[1] + b + w * ty + z * tx - x * tz, P[2] + c + w * tz + x * ty - y * tx], q: [w * i + x * l + y * k - z * j, w * j - x * k + y * l + z * i, w * k + x * j - y * i + z * l, w * l - x * i - y * j - z * k] };
}

export function assemblage(scene) {
  const T = poses(), matieres = habillage(T.u), sac = new Sac(), pages = { ville: [], eclats: [] }, immeubles = new Set(), numeros = Array.from({ length: TABLE - 1 }, (_, i) => TABLE - 1 - i);
  let file = [], tete = 0;
  const page = genre => { const p = new Page(scene, matieres, genre === 'ville'); pages[genre].push(p); return p; };
  page('eclats');   // prête d'avance : le premier impact ne paie ni la page ni la mise au point du dessin

  /** Range le contenu du sac. Rend vrai s'il a fallu une page neuve. */
  function ranger(genre, e) {
    if (!sac.nv) return false; const l = pages[genre]; for (let i = l.length - 1; i >= 0; i--) if (l[i].poser(sac, e, e.place)) return false;
    if (!page(genre).poser(sac, e, e.place)) console.warn('assemblage : pièce trop lourde pour une page', sac.nv); return true;
  }
  function oublier(a, id, e) { e.page?.oter(e); T.rendre(e.place); a.parts.delete(id); }
  function menage() {
    const l = pages.ville; for (let i = l.length - 1; i >= 0; i--) if (l[i].v.vide) l.splice(i, 1)[0].liberer();
    if (!immeubles.size) for (const p of pages.eclats.splice(1)) p.liberer();
  }
  // Juste avant chaque dessin, avec sa caméra : vues multiples et photos comprises.
  const avant = scene.onBeforeRender; let vivant = true; const reglages = { pres: PRES, cadrer: true, envers: true, profondeur: true };   // distance en mètres, cadrage désactivable pour la comparaison
  const champ = new THREE.Frustum(), projection = new THREE.Matrix4();
  const point = new THREE.Vector3(), rotation = new THREE.Quaternion(), origine = new THREE.Vector3();
  const oeil = new THREE.Vector3(), precedent = new THREE.Vector3(), identite = new THREE.Matrix4();
  const taille = new THREE.Vector4();
  let mondiaux = new Float64Array(0);
  function approcher(rendu, s, camera) {
    avant.apply(this, arguments);
    if (!vivant) return;
    const vue = reglages.cadrer && camera.isPerspectiveCamera && !camera.isArrayCamera && scene.matrixWorld.equals(identite);
    if (vue) champ.setFromProjectionMatrix(projection.multiplyMatrices(camera.projectionMatrix, camera.matrixWorldInverse));
    const filtrer = vue && reglages.envers && !scene.overrideMaterial && matieres.vue.side === THREE.FrontSide &&
      camera.matrixWorld.determinant() > 0 &&
      camera.projectionMatrix.elements[0] * camera.projectionMatrix.elements[5] > 0;
    oeil.setFromMatrixPosition(camera.matrixWorld);
    // L’arrondi des positions à l’écran peut inverser un triangle très mince. Conserver
    // ceux dont la hauteur projetée peut descendre sous un dixième de pixel.
    const cadre = rendu?.getCurrentViewport?.(taille), m = camera.projectionMatrix.elements;
    const focale = cadre ? Math.min(cadre.z * m[0], cadre.w * m[5]) / 2 : 180 * m[5];
    const pas = filtrer ? 2 ** Math.ceil(Math.log2(.10 / Math.max(1, focale))) : 0;
    for (const a of immeubles) {
      const immobile = !a.incline && !a.mobiles;
      const visible = !vue || !immobile || champ.intersectsBox(a.boite);
      if (visible === a.visible && immobile === a.immobile) continue;
      a.immobile = immobile; a.visible = visible;
      for (const p of a.pages) p.cadre.sale = p.refaire = true;
    }
    // En marche, anticiper sur une seule page à la fois pour éviter de retrier toute la
    // ville d'un coup. Un saut de caméra force aussitôt tout ce qui sort de la marge.
    const avance = !precedent.equals(oeil);
    let suivante, loin = MARGE * MARGE / 4;
    for (const { cadre } of pages.ville) {
      const d = pas && cadre.dos ? oeil.distanceToSquared(cadre.zone) : 0;
      if (cadre.precision !== pas || d > MARGE * MARGE) cadre.sale = true;
      else if (avance && !cadre.sale && d > loin) { suivante = cadre; loin = d; }
    }
    if (suivante) suivante.sale = true;
    precedent.copy(oeil);
    const profondeur = !!reglages.profondeur && !scene.overrideMaterial && matieres.vue.visible &&
      matieres.vue.depthWrite && !matieres.vue.transparent && matieres.vue.side === THREE.FrontSide;
    for (const p of pages.ville) p.approcher(camera, reglages.pres, oeil, pas, profondeur);
  }
  scene.onBeforeRender = approcher;
  const suivre = a => a.k ? 1 + a.k : 1;

  function ajouter(plan, pose = {}) {
    let loin = 0; const P = pose.p ?? ICI, Q = pose.q ?? DROIT, a = { plan, parts: new Map(), k: numeros.pop() ?? 0, sol: P[1], tour: 0 }, cotes = dehors(plan);
    a.boite = new THREE.Box3(); a.pages = new Set(); a.visible = true; a.incline = false; a.mobiles = 0;
    if (a.k) T.pencher(a.k, 0, 0, 0, 0, 0, 0, a.sol);
    for (const q of plan.pieces) {
      const e = { place: T.prendre(), habit: habit(q, cotes.get(q.id)), depart: composer(P, Q, q.p, q.q ?? DROIT), eclat: false, parti: false, page: null, v: 0, nv: 0, o: 0, no: 0, b: 0, nb: 0, f: 0, nf: 0 };
      e.immeuble = a; e.mobile = false;
      sac.vider(); batirPiece(sac, q, e.habit);
      // Mesurer une fois tous les sommets, y compris l’épaisseur et les ornements.
      rotation.fromArray(e.depart.q); origine.fromArray(e.depart.p);
      if (mondiaux.length < sac.nv * 3) mondiaux = new Float64Array(sac.nv * 6);
      for (let i = 0; i < sac.nv; i++) {
        point.fromArray(sac.P, 3 * i).applyQuaternion(rotation).add(origine).toArray(mondiaux, 3 * i);
        a.boite.expandByPoint(point);
      }
      e.plans = plansDesFaces(sac, mondiaux);
      ranger('ville', e); T.ecrire(e.place, e.depart.p, e.depart.q); T.etat(e.place, suivre(a)); a.parts.set(q.id, e); loin = Math.max(loin, Math.hypot(e.depart.p[0] - P[0], e.depart.p[2] - P[2]));
      if (e.nf) { let v = e.page.voisins.at(-1); if (v?.de !== a) e.page.voisins.push(v = { de: a, x: P[0], z: P[2], r: 0, a: FLANCS, b: 0, pres: false }); v.a = Math.min(v.a, e.f); v.b = Math.max(v.b, e.f + e.nf); }
    }
    for (const p of pages.ville) for (const v of p.voisins) if (v.de === a) v.r = loin;
    a.boite.expandByScalar(.03);   // marge sur l’arrondi des positions et des quaternions GPU
    immeubles.add(a); envoyer(); return a;
  }
  function bouger(a, id, p, q) {
    const e = a.parts.get(id); if (!e) return;
    if (!e.eclat) {
      // Un morceau peut avoir quitté l’immeuble alors que sa boîte reste hors champ.
      // Le dépliage et la pose de départ peuvent différer au dernier chiffre.
      // Comparer dans la précision de la texture de poses envoyée au dessin.
      const d = e.depart, f = Math.fround;
      const mobile = f(p[0]) !== f(d.p[0]) || f(p[1]) !== f(d.p[1]) || f(p[2]) !== f(d.p[2]) ||
        f(q[0]) !== f(d.q[0]) || f(q[1]) !== f(d.q[1]) || f(q[2]) !== f(d.q[2]) || f(q[3]) !== f(d.q[3]);
      if (e.mobile !== mobile) { a.mobiles += mobile ? 1 : -1; e.mobile = mobile; }
    }
    T.ecrire(e.place, p, q); if (T.lire(e.place) > 1) T.etat(e.place, 1);
  }
  function remplacer(a, id, eclats) {
    const e = a.parts.get(id); if (!e || e.parti) return; e.parti = true; const nes = [];
    for (const x of eclats) { const n = { place: T.prendre(), habit: e.habit, depart: null, eclat: true, parti: false, page: null, v: 0, nv: 0, o: 0, no: 0, b: 0, nb: 0, f: 0, nf: 0 }; T.ecrire(n.place, x.p, x.q); T.etat(n.place, 0); a.parts.set(x.id, n); nes.push(n); }
    file.push({ a, tour: a.tour, id, e, eclats, nes });
  }
  /** Bâtit les éclats d'une pièce puis la cache, dans la même image. */
  function batir(t) {
    if (t.tour !== t.a.tour) return false; let neuve = false;
    t.nes.forEach((n, i) => { sac.vider(); batirEclat(sac, t.eclats[i], n.habit); neuve = ranger('eclats', n) || neuve; T.etat(n.place, 1); });
    if (t.e.eclat) oublier(t.a, t.id, t.e); else T.etat(t.e.place, 0);
    return neuve;
  }
  function pencher(a, d, s, hauteur) {
    a.incline = !!(d[0] || d[1] || d[2] || s[0] || s[1]);
    if (a.k) T.pencher(a.k, d[0], d[1], d[2], 1 / Math.max(hauteur, 0.01), s[0], s[1], a.sol);
  }
  function remettre(a) {
    a.tour++; a.mobiles = 0; a.incline = false; if (a.k) T.pencher(a.k, 0, 0, 0, 0, 0, 0, a.sol);
    for (const [id, e] of a.parts) if (e.eclat) oublier(a, id, e); else { e.mobile = false; T.ecrire(e.place, e.depart.p, e.depart.q); T.etat(e.place, suivre(a)); e.parti = false; }
  }
  function retirer(a) { if (!immeubles.delete(a)) return; a.tour++; for (const [id, e] of a.parts) oublier(a, id, e); for (const p of pages.ville) p.voisins = p.voisins.filter(v => v.de !== a); if (a.k) numeros.push(a.k); a.k = 0; menage(); }
  /** Signale à three les seuls morceaux qui ont changé ; il les envoie au prochain dessin. */
  function envoyer() {
    // Une ville droite ne demande aucune seconde lecture de l’immeuble pour chaque sommet.
    matieres.incline.value = false;
    for (const a of immeubles) if (a.incline) { matieres.incline.value = true; break; }
    T.envoyer();
    // Les ombres suivent les pièces pendant la chute et le dépliage, même si les sommets ne changent pas.
    for (const l of [pages.ville, pages.eclats]) for (const p of l) {
      p.m.userData.versionPose = T.version;
      p.envoyer();
    }
  }
  /** Une fois par image, avant le dessin. */
  function avancer() {
    if (tete < file.length) { const fin = performance.now() + MS; do { const t = file[tete]; file[tete++] = null; if (batir(t)) break; } while (tete < file.length && performance.now() < fin); if (tete === file.length) { file.length = 0; tete = 0; } }
    envoyer();
  }
  const triangles = l => l.reduce((n, p) => { for (const a of immeubles) for (const e of a.parts.values()) if (e.page === p) n += (e.no + e.nb + e.nf) / 3; return n; }, 0);
  return {
    ajouter, bouger, remplacer, pencher, remettre, retirer, avancer, reglages,
    get enAttente() { return tete < file.length; },
    vider() { for (const a of [...immeubles]) retirer(a); file = []; tete = 0; },
    etat: () => ({ immeubles: immeubles.size, places: T.occupees(), pages: pages.ville.length + pages.eclats.length, triangles: triangles(pages.ville), trianglesEclats: triangles(pages.eclats), attente: file.length - tete }),
    liberer() { this.vider(); vivant = false; if (scene.onBeforeRender === approcher) scene.onBeforeRender = avant; for (const p of pages.eclats.splice(0)) p.liberer(); T.liberer(); matieres.vue.dispose(); matieres.ombre.dispose(); matieres.profondeur.dispose(); },
  };
}
