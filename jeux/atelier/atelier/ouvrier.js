// Toute la matière se calcule ici : chocs, casse, feu et son. La page envoie des gestes et reçoit ce qui se voit.
import atelier from "./atelier.mjs";
import { geometrie, tailler, serrer } from "./trancher.js";
const AVANCE = 5760;
const NOMS = ["poses", "corps", "tirages", "volutes", "braises", "filets", "foyers", "lampes", "eclats", "gerbes", "departs", "balles", "coupes", "objets"];
let m, voie, ordre = [], objets = [], faits = new Map, neuf = [], plan = null, scene = 0;
const texte = s => { const o = new TextEncoder().encode(s + "\0"), p = m._malloc(o.length); m.HEAPU8.set(o, p); return p; };
const tables = (p, noms, entiers = []) => { const r = {}; noms.forEach((nom, i) => { const a = m.HEAPU32[(p >> 2) + 2 * i], n = m.HEAPU32[(p >> 2) + 2 * i + 1]; r[nom] = (entiers.includes(nom) ? m.HEAPU32 : m.HEAPF32).slice(a >> 2, (a >> 2) + n); }); return r; };
// La forme d'un morceau tranché se taille dans celle de son parent, lui-même entier ou déjà tranché.
function forme(c, lignes) { const g = c[0]; if (faits.has(g)) return faits.get(g); const o = objets[c[2]], p = lignes.get(c[1]), x = tailler(p ? forme(p, lignes) : geometrie(o, c[3]), [c[4], c[5], c[6]], c[7], c[8], o.dedans(c[3])); faits.set(g, x); return x; }
let quoiEst = new Map;
function rendre(duree, faitsAlors = []) {
  const im = tables(m._at_image(), NOMS, ["tirages"]), lignes = new Map, sacs = [], tailles = []; quoiEst.clear(); for (let i = 0; i < im.objets.length; i += 16) quoiEst.set(im.objets[i], ordre[im.objets[i + 1]]); for (let i = 0; i < im.coupes.length; i += 16) lignes.set(im.coupes[i], im.coupes.subarray(i, i + 16));
  for (const [g, c] of lignes) if (c[9] >= 0 && !neuf[g]) { neuf[g] = true; const t = serrer(forme(c, lignes), objets[c[2]]); tailles.push({ grain: g, objet: c[2], ...t }); sacs.push(t.sommets.buffer, t.indices.buffer); }
  postMessage({ image: im, tailles, faits: faitsAlors, heure: m._at_heure(), eveilles: m._at_eveilles(), scene, tenu: !!m._at_tenu(), duree }, [...sacs, ...Object.values(im).map(x => x.buffer)]);
}
function fondre(reste) { let n = Math.min(AVANCE - reste, 4096); if (n < 128) return; n &= ~127; const p = m._at_rendre(n) >> 2, q = m._at_droite() >> 2, g = m.HEAPF32.slice(p, p + n), d = m.HEAPF32.slice(q, q + n); voie.postMessage([g, d], [g.buffer, d.buffer]); }
async function ouvrir(liste) {
  let recu = 0; const r = await fetch("./atelier.paquet"); if (!r.ok) throw Error("atelier.paquet " + r.status);
  const compte = new TransformStream({ transform(x, c) { recu += x.length; postMessage({ recu }); c.enqueue(x); } });
  const [o, mod] = await Promise.all([new Response(r.body.pipeThrough(compte).pipeThrough(new DecompressionStream("gzip"))).arrayBuffer(), atelier()]); m = mod; const n = new DataView(o).getUint32(0, true); let i = 4 + n;
  const fiches = {}, rends = [], images = []; for (const [nom, t] of JSON.parse(new TextDecoder().decode(new Uint8Array(o, 4, n)))) { const f = new Uint8Array(o.slice(i, i += t)); if (nom.startsWith("images.")) { images.push(f.buffer); rends.push(f.buffer); continue; }
    const l = ("r/" + nom).split("/"), x = fiches[l[2]] ??= {}; for (let j = 1; j < l.length; j++) try { m.FS.mkdir("/" + l.slice(0, j).join("/")); } catch {} if (nom.endsWith("vue.bin")) { x.octets = f; continue; } m.FS.writeFile("/r/" + nom, f); x[nom.endsWith("vue.json") ? "vue" : "fiche"] = JSON.parse(new TextDecoder().decode(f)); }
  if (!m._at_ouvrir(texte("/r"), texte(liste.join(" ")))) throw Error(m.UTF8ToString(m._at_erreur()));
  for (let n; n = m.UTF8ToString(m._at_objet(ordre.length));) ordre.push(n); const lieu = tables(m._at_lieu(), ["grilles", "pres", "loin", "pousse", "places", "murs", "faces"], ["faces"]);
  objets = ordre.map(n => { const x = fiches[n], mat = x.fiche.matieres.map(q => q.id), p = x.vue.p; return { octets: x.octets, sommets: x.vue.sommets, p0: p[0], p1: p[1], morceaux: x.fiche.morceaux, rang: Object.fromEntries(mat.map((q, i) => [q, i])), dedans(k) { const q = this.morceaux[k], g = q.maillage?.groupes.find(g => g.matiere.startsWith("cass")); return this.rang[g ? g.matiere : q.matiere]; } }; });
  const sacs = ordre.map(n => fiches[n].octets.slice()); postMessage({ ouvert: true, lieu, images, fiches: Object.fromEntries(ordre.map((o, i) => [o, { vue: fiches[o].vue, octets: sacs[i] }])) }, [...rends, ...sacs.map(x => x.buffer), ...Object.values(lieu).map(x => x.buffer)]); rendre(0);
}
const un = a => { const l = Math.hypot(...a) || 1; return a.map(x => x / l); }, point = (a, b) => a[0] * b[0] + a[1] * b[1] + a[2] * b[2];
// Chaque geste part de l'œil `o` le long de `d`. Il rend ce qu'il a touché.
function geste({ quoi, o, d, d2, force = .5, sauf }) {
  // La main glisse sur un plan incliné : vers le haut de l'écran, l'objet monte et s'éloigne. Si le curseur montre un autre objet, il va vers lui.
  if (quoi === "tenir") {
    if (!plan) return null; const c = point(d, plan.n), t = c > -.05 ? plan.l * 1.7 : Math.max(plan.l * .45, Math.min(plan.l * 1.7, point(plan.p.map((x, i) => x - o[i]), plan.n) / c)), ecart = Math.min(1, Math.max(0, (Math.acos(Math.min(1, point(d, plan.d))) - .04) / .08));
    const la = ecart ? m._at_derriere(plan.e, ...o, ...d, plan.l * 2.2) : -1; plan.k += ((la > 0 ? ecart : 0) - plan.k) * .3; if (la > 0) plan.la = la; const q = t + ((plan.la ?? t) - t) * plan.k; m._at_tenir(...o.map((x, i) => x + d[i] * q)); return null;
  }
  if (quoi === "pousser") { if (plan) { plan.p = plan.p.map((x, i) => x - plan.n[i] * force); } return null; }
  if (quoi === "lacher") { m._at_lacher(); plan = null; return null; }
  if (quoi === "couper") return { quoi, touche: m._at_couper(...o, ...d, ...d2, 120) };
  const g = m._at_viser(...o, ...d), l = m._at_distance(), sol = -o[1] / d[1], t = g >= 0 ? l : d[1] < -.01 ? sol : 0, p = o.map((x, i) => x + d[i] * t), e = m._at_exemplaire(g); if (g < 0 && !t) return { quoi, touche: 0 };
  if (quoi === "attraper") { if (g < 0 || sauf?.includes(quoiEst.get(e))) return { quoi, touche: 0 }; plan = { n: un([-d[0], 1, -d[2]]), p, l, d, e, k: 0 }; m._at_attraper(g, ...p); }
  if (quoi === "frapper") { if (g < 0) return { quoi, touche: 0 }; m._at_cogner(g, ...p, ...d, .3 + force * .9, 3 + 15 * force); }
  if (quoi === "tirer") { const b = o.map((x, i) => x + d[i] * .15); m._at_tirer(...b, ...d, 2); }
  if (quoi === "allumer") m._at_allumer(...p.map((x, i) => x - (g >= 0 ? d[i] * .012 : 0)));
  if (quoi === "exploser") m._at_exploser(p[0], Math.max(p[1], .02), p[2], 6e4 * 15 ** force);
  if (quoi === "effacer" && g >= 0) m._at_effacer(g);
  return { quoi, touche: g >= 0 ? 1 : 0, e, p };
}
onmessage = async ({ data: k }) => {
  try {
    if (k.ouvrir) return await ouvrir(k.ouvrir);
    if (k.voie) { voie = k.voie; m._at_son(1); voie.onmessage = x => fondre(x.data); fondre(0); }
    if (k.volume !== undefined) m._at_volume(k.volume);
    if (k.scene) { m._at_vider(); faits.clear(); neuf = []; plan = null; scene = k.numero; for (const [n, x, y, z, a = 0] of k.scene) if (m._at_poser(ordre.indexOf(n), x, y, z, a, 0) < 0) throw Error(n + " : pas de place"); m._at_remettre(); postMessage({ neuve: scene }); rendre(0); }
    if (k.poser) { const [n, x, y, z, a] = k.poser; m._at_poser(ordre.indexOf(n), x, y, z, a, 1); }
    if (k.gravite !== undefined) m._at_gravite(k.gravite);
    if (k.dt !== undefined) { const t = performance.now(), f = []; m._at_regard(...k.regard); for (const g of k.gestes) { const r = geste(g); if (r) f.push(r); } m._at_avancer(k.dt, k.allure); rendre(performance.now() - t, f); }
  } catch (x) { postMessage({ erreur: String(x?.message ?? x) }); }
};
