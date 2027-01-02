// Lire un fichier rangé par plier.mjs : chaque bloc garde les écarts entre deux éléments voisins, colonne par colonne.
// Rien ne se perd, les octets rendus sont ceux d'avant le rangement. Les anciens fichiers se lisent aussi.
// Ce fichier est copié tel quel dans chaque jeu qui s'en sert ; pli.test.mjs vérifie que les copies sont identiques.
const nom = t => new TextDecoder().decode(t.subarray(0, 7));
export function deployer(src, n, pas, dst, ou) {
  if (!pas) { dst.set(src.subarray(0, n), ou); return; }
  const fin = n - n % pas; let k = 0;
  for (let c = 0; c < pas; c++) for (let i = c, a = 0; i < fin; i += pas) dst[ou + i] = a = (a + src[k++]) & 255;
  for (let i = fin; i < n; i++) dst[ou + i] = src[i];
}
/** reponse : celle de fetch. place(taille) donne le tableau où écrire ; sans lui, un tableau neuf. avancer(part, reçus, total) suit le réseau.
    plafond : taille dépliée acceptée. Rend le tableau rempli. */
export async function deplier(reponse, { place = n => new Uint8Array(n), avancer = () => {}, plafond = 512 * 1024 * 1024 } = {}) {
  const total = Number(reponse.headers.get('content-length')), flux = reponse.body.getReader(); let recu = 0, reste = new Uint8Array(0), vide = false;
  const puiser = async () => { const { value, done } = await flux.read(); if (done) { vide = true; return null; } recu += value.length; avancer(Math.min(1, recu / (total || recu)), recu, total); return value; };
  const assurer = async n => { while (reste.length < n && !vide) { const v = await puiser(); if (!v) break; const a = new Uint8Array(reste.length + v.length); a.set(reste); a.set(v, reste.length); reste = a; } return reste.length >= n; };
  const court = () => Error('Un fichier du jeu est incomplet. Recharge la page.');
  const range = await assurer(16) && nom(reste) === 'JPPLI01', ancien = !range && nom(reste) === 'JPZLIB1', gzip = reste[0] === 31 && reste[1] === 139;
  if (!range && !ancien && !gzip) { const l = [reste]; for (let v; (v = await puiser());) l.push(v); return new Uint8Array(await new Blob(l).arrayBuffer()); }
  let taille = 0, bloc = 0, pas = null;
  if (!gzip) {
    taille = Number(new DataView(reste.buffer, reste.byteOffset).getBigUint64(8, true)); if (taille > plafond) throw Error('Un fichier du jeu est plus grand que prévu.');
    let debut = 16;
    if (range) {
      if (!await assurer(24)) throw court(); const v = new DataView(reste.buffer, reste.byteOffset), n = v.getUint32(20, true); bloc = v.getUint32(16, true);
      if (bloc < 1024 || bloc > 1 << 24 || n !== Math.ceil(taille / bloc) || !await assurer(24 + n)) throw court(); pas = reste.slice(24, 24 + n); debut = 24 + n;
    }
    reste = reste.subarray(debut);
  }
  let premier = reste;
  const comprime = new ReadableStream({ async pull(s) { if (premier) { const p = premier; premier = null; if (p.length) { s.enqueue(p); return; } } const v = await puiser(); if (v) s.enqueue(v); else s.close(); }, cancel: r => flux.cancel(r) });
  const sortie = comprime.pipeThrough(new DecompressionStream(gzip ? 'gzip' : 'deflate'));
  if (gzip) return new Uint8Array(await new Response(sortie).arrayBuffer());
  const lecteur = sortie.getReader(), dst = place(taille), plein = range ? new Uint8Array(bloc) : null; let ecrit = 0, dans = 0, rang = 0;
  for (;;) {
    const { value, done } = await lecteur.read(); if (done) break;
    if (ecrit + dans + value.length > taille) throw Error('Un fichier du jeu est plus grand que prévu.');
    if (!range) { dst.set(value, ecrit); ecrit += value.length; continue; }
    for (let i = 0; i < value.length;) {
      const but = Math.min(bloc, taille - ecrit), n = Math.min(but - dans, value.length - i); plein.set(value.subarray(i, i + n), dans); dans += n; i += n;
      if (dans === but) { deployer(plein, but, pas[rang++], dst, ecrit); ecrit += but; dans = 0; }
    }
  }
  if (ecrit !== taille) throw court(); return dst;
}
