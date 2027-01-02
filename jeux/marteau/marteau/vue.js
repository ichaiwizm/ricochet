// L'établi à l'image : objets posés par la simulation, formes nées des coups, lumière de la fenêtre.
import * as T from "three";
import { communs, habiller } from "./ombres.js";
import { Tirage } from "./tirage.js";
import { deplier } from "./pli.js";
const SEULE_FACE = new Set(["marteau", "etabli", "planche", "billot", "enclume", "rabot"]);
async function charger(nom, avancer) { const r = await fetch(nom); if (!r.ok) throw Error(nom + " : " + r.status); return (await deplier(r, { avancer })).buffer; }
export class Vue {
  constructor(toile, finesse) {
    this.finesse = finesse; const r = this.r = new T.WebGLRenderer({ canvas: toile, antialias: false, powerPreference: "high-performance" });
    r.toneMapping = T.NoToneMapping; r.outputColorSpace = T.LinearSRGBColorSpace; r.shadowMap.enabled = true; r.shadowMap.type = T.BasicShadowMap; r.info.autoReset = true;
    this.scene = new T.Scene; this.cam = new T.PerspectiveCamera(22.62, 1, .03, 12); this.pieces = new Map; this.formes = new Map; this.matieres = new Map; this.marques = new Map; this.formePiece = new Map;
  }
  async ouvrir(avancer) {
    // avancer(quoi, part) : chaque morceau dit la part déjà reçue.
    const [monde, petites, lot, ciel] = await Promise.all([fetch("etabli/vue.json").then(r => r.json()), fetch("etabli/petites.json").then(r => r.json()), charger("etabli/maillages.bin", x => avancer("maillages", x)), charger("etabli/ciel.bin", x => avancer("ciel", x))]); this.monde = monde;
    this.lumiere(ciel); let place = 0; const d = new Map;
    for (const o of monde.objets) { d.set(o.nom, [o, place]); place += o.octets; }
    const charge = new T.ImageBitmapLoader(); charge.setOptions({ imageOrientation: "none", premultiplyAlpha: "none", colorSpaceConversion: "none" }); const images = new Map, reduites = new Set(petites); let n = 0, faites = 0; this.attendues = []; this.charge = charge;
    const image = (nom, couleur) => { if (!images.has(nom)) { ++n; images.set(nom, charge.loadAsync("etabli/" + nom + (reduites.has(nom) ? "-petite" : "") + ".webp").then(b => { const t = new T.Texture(b); t.flipY = false; t.wrapS = t.wrapT = T.RepeatWrapping; t.anisotropy = 8; t.colorSpace = couleur ? T.SRGBColorSpace : T.NoColorSpace; t.needsUpdate = true; if (reduites.has(nom)) this.attendues.push([nom, t]); avancer("images", ++faites / n); return t; })); } return images.get(nom); };
    for (const s of monde.ordre) { const [o] = d.get(s); for (const nom of Object.keys(o.matieres)) this.matieres.set(s + "/" + nom, null); }
    await Promise.all([...this.matieres.keys()].map(async cle => {
      const [s, nom] = cle.split("/"), m = d.get(s)[0].matieres[nom], verre = m.genre === "verre", i = m.images && "etabli/" && s + "/" + m.images;
      const [map, normalMap, carte] = i ? await Promise.all([image(i + "_couleur", true), image(i + "_normale"), image(i + "_mat")]) : [this.blanc, this.plat, this.lisse];
      const o = { map, normalMap, envMapIntensity: 1, side: SEULE_FACE.has(s) ? T.FrontSide : T.DoubleSide };
      const mat = verre ? new T.MeshPhysicalMaterial({ ...o, ior: 1.52, transparent: true, depthWrite: false, blending: T.CustomBlending, blendSrc: T.OneFactor, blendDst: T.OneMinusSrcAlphaFactor, premultipliedAlpha: false })
        : m.vernis > 0 ? new T.MeshPhysicalMaterial({ ...o, clearcoat: m.vernis, clearcoatRoughness: m.rugosite_vernis ?? .12 }) : new T.MeshStandardMaterial(o);
      if (!verre) mat.shadowSide = T.DoubleSide; mat.userData = { carte, vernis: m.vernis, verre }; habiller(mat, { carte, vernis: m.vernis, verre, finesse: this.finesse }); this.matieres.set(cle, mat);
    }));
    let id = 0; for (const s of monde.ordre) { const [o, p] = d.get(s); for (const f of this.maillages(o, lot, p)) this.formes.set(id++, { geo: f.geo, lots: [s + "/" + f.matiere], nom: f.nom }); }
    this.livrees = id;
  }
  /** Les grandes images remplacent les petites une à une, pendant qu'on joue déjà. Une image absente laisse la petite en place. */
  async completer() {
    const file = this.attendues.splice(0), suite = async () => {
      for (let x; (x = file.shift());) {
        const b = await this.charge.loadAsync("etabli/" + x[0] + ".webp").catch(() => null); if (!b) continue;
        await new Promise(requestAnimationFrame); const t = x[1]; t.dispose(); t.image = b; t.needsUpdate = true;
      }
    };
    await Promise.all([suite(), suite(), suite()]); this.complet = true;
  }
  maillages(o, lot, p) {
    const n = o.sommets, H = new Uint16Array(lot, p, n * 12), S = new Int16Array(lot, p, n * 12), O = new Int8Array(lot, p, n * 24), pos = new Float32Array(n * 3), nor = new Float32Array(n * 3), tan = new Float32Array(n * 4), uv = new Float32Array(n * 2), [a, b] = o.p, [c, e] = o.uv;
    for (let i = 0; i < n; ++i) { for (let k = 0; k < 3; ++k) { pos[i * 3 + k] = a[k] + (b[k] - a[k]) * H[i * 12 + k] / 65535; nor[i * 3 + k] = S[i * 12 + 4 + k] / 32767; tan[i * 4 + k] = O[i * 24 + 16 + k] / 127; } tan[i * 4 + 3] = 1; uv[i * 2] = c[0] + (e[0] - c[0]) * H[i * 12 + 10] / 65535; uv[i * 2 + 1] = c[1] + (e[1] - c[1]) * H[i * 12 + 11] / 65535; }
    const A = { position: new T.BufferAttribute(pos, 3), normal: new T.BufferAttribute(nor, 3), tangent: new T.BufferAttribute(tan, 4), uv: new T.BufferAttribute(uv, 2) };
    const q = p + n * 24, idx = new T.BufferAttribute(o.court ? new Uint16Array(lot, q, o.indices) : new Uint32Array(lot.slice(q, q + o.indices * 4)), 1);
    return o.formes.map(f => {
      const geo = new T.BufferGeometry; for (const k in A) geo.setAttribute(k, A[k]); geo.setIndex(new T.BufferAttribute(idx.array.slice(f.debut, f.debut + f.nombre), 1));
      const boite = new T.Box3, x = new T.Vector3; for (let i = f.debut; i < f.debut + f.nombre; i += 3) boite.expandByPoint(x.fromBufferAttribute(A.position, idx.array[i])); geo.boundingBox = boite; geo.boundingSphere = boite.getBoundingSphere(new T.Sphere); geo.boundingSphere.radius *= 1.02;
      return { ...f, geo };
    });
  }
  lumiere(ciel) {
    const point = (...c) => { const t = new T.DataTexture(new Uint8Array(c), 1, 1); t.needsUpdate = true; return t; }; this.blanc = point(255, 255, 255, 255); this.blanc.colorSpace = T.SRGBColorSpace; this.plat = point(128, 128, 255, 255); this.lisse = point(6, 0, 0, 255);
    const { lumiere: L, sonde, blanc, expo } = this.monde, F = L.fenetre;
    const q = new Uint32Array(ciel), demi = new Uint16Array(q.length * 4), H = T.DataUtils.toHalfFloat; for (let i = 0; i < q.length; ++i) { const x = q[i], k = 2 ** ((x >>> 27) - 24); demi[i * 4] = H((x & 511) * k); demi[i * 4 + 1] = H((x >>> 9 & 511) * k); demi[i * 4 + 2] = H((x >>> 18 & 511) * k); demi[i * 4 + 3] = 15360; }
    const t = new T.DataTexture(demi, 1024, 512, T.RGBAFormat, T.HalfFloatType, T.EquirectangularReflectionMapping, T.RepeatWrapping, T.ClampToEdgeWrapping, T.LinearFilter, T.LinearFilter); t.needsUpdate = true;
    // Les reflets viennent de la pièce et de sa fenêtre, vues du milieu de l'établi.
    const s = new T.Scene; s.background = t; const f = new T.Mesh(new T.PlaneGeometry(Math.abs(F.u[2]) * 2, F.v[1] * 2), new T.MeshBasicMaterial({ color: new T.Color(...F.eclat.map(x => x / L.force)), side: T.DoubleSide })); f.position.set(...F.centre); f.rotation.y = Math.PI / 2; s.add(f);
    const croisee = new T.MeshBasicMaterial({ color: 0x1b1712 }); for (const [w, h] of [[.03, 1.2], [1.14, .03]]) { const b = new T.Mesh(new T.PlaneGeometry(w, h), croisee); b.position.set(F.centre[0] + .004, F.centre[1], F.centre[2]); b.rotation.y = Math.PI / 2; s.add(b); }
    const g = new T.PMREMGenerator(this.r); this.scene.environment = g.fromScene(s, 0, .05, 20, { position: new T.Vector3(0, .05, -.05) }).texture; this.scene.environmentIntensity = L.force; t.dispose();
    communs.uSonde.value = Array.from({ length: 9 }, (_, i) => new T.Vector3(...sonde.slice(i * 3, i * 3 + 3)));
    const l = this.lampe = new T.SpotLight(new T.Color(F.eclat[0] / 7, F.eclat[1] / 7, F.eclat[2] / 7), 7 * 4 * Math.abs(F.u[2]) * F.v[1] * .82, 0, .82, .25, 2); l.position.set(...F.centre); l.target.position.set(.06, 0, -.12); l.castShadow = true;
    l.shadow.mapSize.set(2048, 2048); l.shadow.camera.near = .35; l.shadow.camera.far = 3; l.shadow.bias = 0; this.scene.add(l, l.target); l.updateMatrixWorld(); l.target.updateMatrixWorld();
    communs.uFen.value = new T.Vector4(.35, 3, Math.tan(.82), .34); communs.uLampe.value = l.shadow.camera.matrixWorldInverse;
    this.scene.background = new T.Color(.05, .045, .04); this.tirage = new Tirage(this.r, blanc, expo);
  }
  taille(l, h, part) { this.r.setPixelRatio(1); const a = Math.round(l * part), b = Math.round(h * part); this.r.setSize(a, b, false); this.tirage.taille(a, b); this.cam.aspect = l / h; this.cam.updateProjectionMatrix(); }
  recevoir(k) {
    for (const f of k.formes) {
      const t = new T.InterleavedBuffer(f.sommets, 12), geo = new T.BufferGeometry, A = (n, o) => new T.InterleavedBufferAttribute(t, n, o); geo.setAttribute("position", A(3, 0)); geo.setAttribute("normal", A(3, 3)); geo.setAttribute("uv", A(2, 6));
      const tan = new Float32Array(t.count * 4); for (let i = 0; i < t.count; ++i) { tan[i * 4] = f.sommets[i * 12 + 8]; tan[i * 4 + 1] = f.sommets[i * 12 + 9]; tan[i * 4 + 2] = f.sommets[i * 12 + 10]; tan[i * 4 + 3] = 1; } geo.setAttribute("tangent", new T.BufferAttribute(tan, 4));
      geo.setIndex(new T.BufferAttribute(f.indices, 1)); f.lots.forEach(([a, n], i) => geo.addGroup(a, n, i)); geo.computeBoundingSphere();
      this.formes.get(f.id)?.geo.dispose(); this.formes.set(f.id, { geo, lots: f.lots.map(l => l[2]), neuve: f.version });
    }
    for (const r of k.reliefs) this.graver(r);
    this.avant = this.apres || k.poses; this.apres = k.poses;
    const vus = new Set;
    for (let i = 0, p = k.poses; i < p.length; i += 10) {
      const id = p[i], f = this.formes.get(p[i + 1]); if (!p[i + 2] || !f) continue; vus.add(id); let o = this.pieces.get(id);
      if (!o || o.userData.geo !== f.geo) {
        if (o) this.scene.remove(o); const mats = f.lots.map(l => this.mat(l, id)); o = new T.Mesh(f.geo, mats.length > 1 || f.neuve ? mats : mats[0]); o.userData.geo = f.geo; o.castShadow = !mats[0].userData.verre && !/^(sciure|mur-fenetre)\//.test(f.lots[0]); o.receiveShadow = true; o.matrixAutoUpdate = false; this.pieces.set(id, o); this.scene.add(o);
      }
      o.position.set(p[i + 3], p[i + 4], p[i + 5]); o.quaternion.set(p[i + 6], p[i + 7], p[i + 8], p[i + 9]); o.updateMatrix(); o.visible = true; this.formePiece.set(id, p[i + 1]);
    }
    for (const [id, o] of this.pieces) if (!vus.has(id)) { this.scene.remove(o); this.pieces.delete(id); }
  }
  mat(cle, id) { const m = this.marques.get(id), base = this.matieres.get(cle) || this.matieres.get(cle.split("/")[0] + "/" + cle.split("/")[0]) || [...this.matieres.values()][0]; if (!m) return base; if (!m.mats.has(cle)) { const n = base.clone(); habiller(n, { ...base.userData, marques: m.u, finesse: this.finesse }); m.mats.set(cle, n); } return m.mats.get(cle); }
  graver({ rang, l, creux, ecrase }) {
    const id = l[0], [L, H] = [l[2], l[3]]; let m = this.marques.get(id);
    if (!m) { const vide = new T.DataTexture(new Uint16Array(2), 1, 1, T.RGFormat, T.HalfFloatType); vide.needsUpdate = true; const v = k => ({ value: Array.from({ length: 4 }, () => new T[k]) });
      m = { mats: new Map, rangs: [], u: { uNb: { value: 0 }, uMo: v("Vector4"), uMu: v("Vector4"), uMv: v("Vector4"), uMn: v("Vector3"), uMc: { value: [vide, vide, vide, vide] }, uOeilO: { value: new T.Vector3 }, uVersVue: { value: new T.Matrix3 } } }; this.marques.set(id, m); const o = this.pieces.get(id); if (o) { this.scene.remove(o); this.pieces.delete(id); } }
    let i = m.rangs.indexOf(rang); if (i < 0) { if (m.rangs.length >= 4) return; i = m.rangs.push(rang) - 1; m.u.uNb.value = i + 1; }
    let t = m.u.uMc.value[i]; const neuf = t.image.width !== L || t.image.height !== H; if (neuf) { t = new T.DataTexture(new Uint16Array(L * H * 2), L, H, T.RGFormat, T.HalfFloatType); t.magFilter = t.minFilter = T.LinearFilter; m.u.uMc.value[i] = t; }
    const a = t.image.data, c = T.DataUtils.toHalfFloat; for (let k = 0; k < L * H; ++k) if (creux[k] || ecrase[k] || a[k * 2] || a[k * 2 + 1]) { a[k * 2] = creux[k] ? c(creux[k]) : 0; a[k * 2 + 1] = ecrase[k] ? c(ecrase[k] / 255) : 0; } t.needsUpdate = true;
    const o = new T.Vector3(l[5], l[6], l[7]), u = new T.Vector3(l[8], l[9], l[10]), v = new T.Vector3(l[11], l[12], l[13]), n = u.clone().cross(v), b = this.pieces.get(id)?.geometry || this.formes.get(this.formePiece.get(id))?.geo; if (b?.boundingSphere && n.dot(o.clone().sub(b.boundingSphere.center)) < 0) n.negate();
    m.u.uMo.value[i].set(o.x, o.y, o.z, l[4]); m.u.uMu.value[i].set(u.x, u.y, u.z, L); m.u.uMv.value[i].set(v.x, v.y, v.z, H); m.u.uMn.value[i].copy(n);
  }
  dessiner(v, net, temps) {
    const c = this.cam, m = new T.Matrix4; c.position.set(...v.oeil); m.makeBasis(new T.Vector3(...v.droite), new T.Vector3(...v.haut), new T.Vector3(...v.avant).negate()); c.quaternion.setFromRotationMatrix(m); c.updateMatrixWorld();
    for (const [id, k] of this.marques) { const o = this.pieces.get(id); if (!o) continue; o.updateMatrixWorld(true); k.u.uOeilO.value.copy(c.position).applyMatrix4(m.copy(o.matrixWorld).invert()); k.u.uVersVue.value.setFromMatrix4(m.multiplyMatrices(c.matrixWorldInverse, o.matrixWorld)); }
    this.tirage.rendre(this.scene, c, net, temps);
  }
  neuf() { for (const o of this.pieces.values()) this.scene.remove(o); this.pieces.clear(); this.marques.clear(); for (const [id, f] of this.formes) if (f.neuve) { f.geo.dispose(); this.formes.delete(id); } }
}
