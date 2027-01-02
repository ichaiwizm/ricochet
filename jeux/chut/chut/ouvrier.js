// Le son de la maison se calcule ici, loin de l'image : chaque pas, chaque porte, sans un seul enregistrement.
import chut from "./chut.mjs";
const AVANCE = 3072, m = await chut(); m._ch_son(); const a = m._malloc(40); let voie;
const fondre = reste => { for (let n = Math.min(Math.ceil((AVANCE - reste) / 64) * 64, 4096); n > 0; n = 0) { const p = m._ch_rendre(n) / 4, q = m._ch_droite() / 4, g = m.HEAPF32.slice(p, p + n), d = m.HEAPF32.slice(q, q + n); voie.postMessage([g, d], [g.buffer, d.buffer]); } };
const traiter = k => {
  if (k.voie) { voie = k.voie; voie.onmessage = e => fondre(e.data); fondre(0); }
  if (k.volume !== undefined) m._ch_volume(k.volume);
  if (k.taire) m._ch_taire();
  if (k.a) { const n = m.lengthBytesUTF8(k.l) + 1, p = m._malloc(n); m.stringToUTF8(k.l, p, n); m.HEAPF32.set(k.a, a / 4); m._ch_ecouter(a, p, k.dt, k.pause); m._free(p); }
};
onmessage = e => traiter(e.data); postMessage("pret");
