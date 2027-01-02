// Toute la partie se calcule ici : la physique, les soldats et le son. La page ne fait que demander et dessiner.
import convoi from "./convoi.mjs";
const AVANCE = 5760;
const NOMS = ["poses", "corps", "tirages", "volutes", "braises", "filets", "foyers", "lampes", "eclats", "gerbes", "departs", "balles"];
let m, c, voie;
const texte = s => { const o = new TextEncoder().encode(s + "\0"), p = m._malloc(o.length); m.HEAPU8.set(o, p); return p; };
const tables = (p, noms, entiers = []) => { const r = {}; noms.forEach((nom, i) => { const a = m.HEAPU32[(p >> 2) + 2 * i], n = m.HEAPU32[(p >> 2) + 2 * i + 1]; r[nom] = (entiers.includes(nom) ? m.HEAPU32 : m.HEAPF32).slice(a >> 2, (a >> 2) + n); }); return r; };
function rendre(duree) { const im = tables(m._cv_image(), NOMS, ["tirages"]); postMessage({ image: im, ecran: m.UTF8ToString(m._cv_ecran()), duree }, Object.values(im).map(x => x.buffer)); }
function fondre(reste) { let n = Math.min(AVANCE - reste, 4096); if (n < 128) return; n &= ~127; const p = m._cv_rendre(n) >> 2, q = m._cv_droite() >> 2, g = m.HEAPF32.slice(p, p + n), d = m.HEAPF32.slice(q, q + n); voie.postMessage([g, d], [g.buffer, d.buffer]); }
async function ouvrir(k) {
  let recu = 0; const paquet = async nom => {
    const r = await fetch("./" + nom); if (!r.ok) throw Error(nom + " " + r.status);
    const compte = new TransformStream({ transform(x, c) { recu += x.length; postMessage({ recu }); c.enqueue(x); } });
    const o = await new Response(r.body.pipeThrough(compte).pipeThrough(new DecompressionStream("gzip"))).arrayBuffer(), n = new DataView(o).getUint32(0, true); let i = 4 + n;
    return JSON.parse(new TextDecoder().decode(new Uint8Array(o, 4, n))).map(([nom, t]) => [nom, new Uint8Array(o.slice(i, i += t))]);
  }, reglage = async n => { const r = await fetch("./" + n); if (!r.ok) throw Error(n + " " + r.status); return [n, new Uint8Array(await r.arrayBuffer())]; };
  const [mod, lots, grand, ...regles] = await Promise.all([convoi(), paquet("convoi.paquet"), k.taille === "entiere" ? paquet("grand.paquet") : [], ...["episode/convoi.json", "episode/joueur.json"].map(reglage)]); m = mod; const tout = [...regles, ...lots, ...grand], noms = tout.map(x => x[0]), f = tout.map(x => x[1]), fiches = {}, rends = [], images = [];
  noms.forEach((nom, i) => { if (nom.startsWith("images.")) { images.push(f[i].buffer); rends.push(f[i].buffer); return; } const l = ("r/" + nom).split("/"); for (let j = 1; j < l.length; j++) try { m.FS.mkdir("/" + l.slice(0, j).join("/")); } catch {} m.FS.writeFile("/r/" + nom, f[i]); if (nom.endsWith("vue.json")) (fiches[l[2]] ??= {}).vue = JSON.parse(new TextDecoder().decode(f[i])); if (nom.endsWith("vue.bin")) { (fiches[l[2]] ??= {}).octets = f[i]; rends.push(f[i].buffer); } });
  c = m._malloc(80); if (!m._cv_ouvrir(texte("/r"), texte(k.taille))) throw Error(m.UTF8ToString(m._cv_erreur()));
  noms.forEach(n => { try { m.FS.unlink("/r/" + n); } catch {} });
  const ordre = []; for (let n; n = m.UTF8ToString(m._cv_objet(ordre.length));) ordre.push(n); const lieu = tables(m._cv_lieu(), ["grilles", "pres", "loin", "pousse", "places", "murs", "faces"], ["faces"]);
  postMessage({ ouvert: true, lieu, images, fiches: Object.fromEntries(ordre.map(o => [o, fiches[o]])) }, [...rends, ...Object.values(lieu).map(x => x.buffer)]); rendre(0);
}
onmessage = async e => {
  const k = e.data;
  try {
    if (k.taille) return await ouvrir(k);
    if (k.voie) { voie = k.voie; m._cv_son(1); voie.onmessage = x => fondre(x.data); fondre(0); }
    if (k.volume !== undefined) m._cv_volume(k.volume);
    if (k.rejouer) { m._cv_rejouer(k.rejouer); rendre(0); }
    if (k.c) { m.HEAPF32.set(k.c, c >> 2); const t = performance.now(); m._cv_avancer(k.dt, c); if (!k.muet) rendre(performance.now() - t); }
  } catch (x) { postMessage({ erreur: String(x?.message ?? x) }); }
};
