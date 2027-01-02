// Charger la ruelle : son moteur, sa fiche, puis ses tables dépliées dans la mémoire du moteur.
import charger from "./lecteur.mjs";
const ou="./monde/", t=cle=>window.ricochetLangue.t(cle);   // lu au moment de la panne : les essais sans page n’ont pas de langue
async function obtenir(nom) {
  const r=await fetch(ou+nom);
  if(!r.ok) throw Error(t("panne.fichier"));
  return r;
}
/// avancement : de 0 à 1, sur les octets reçus.
export async function ouvrir(avancement=()=>{}) {
  const [m, texte, accueil]=await Promise.all([charger(), obtenir("ruelle.json").then(r=>r.text()), obtenir("monde.json").then(r=>r.text())]);
  const fiche=JSON.parse(texte), poids={"sommets.bin":1, "indices.bin":1, "reste.bin":1}, recus={};
  const suivre=()=>avancement(Object.keys(poids).reduce((s, k)=>s+(recus[k]??0), 0)/Object.values(poids).reduce((a, b)=>a+b, 0));
  // Les tables arrivent serrées et se déplient au fil de la réception, droit dans la mémoire du moteur.
  async function deplier(nom, taille) {
    const r=await obtenir(nom); poids[nom]=Number(r.headers.get("content-length"))||1; const base=m._reserver(taille);
    if(!base) throw Error(t("panne.memoire"));
    const compte=new TransformStream({transform(x, c) { recus[nom]=(recus[nom]??0)+x.length; suivre(); c.enqueue(x); }});
    const flux=r.body.pipeThrough(compte).pipeThrough(new DecompressionStream("gzip")).getReader(); let n=0;
    for(;;) { const {value, done}=await flux.read(); if(done) break; if(n+value.length>taille) throw Error(t("panne.incomplet")); m.HEAPU8.set(value, base+n); n+=value.length; }
    if(n!==taille) throw Error(t("panne.incomplet"));
    return base;
  }
  const taille=d=>d.nombre*d.mot, colonnes=["p","n","c","e","uv"].map(k=>fiche.sommets[k]), fin=ds=>Math.max(...ds.map(d=>d.octet+taille(d)));
  const reste=[]; (function visiter(x) { if(x && typeof x==="object") { if("octet" in x && "mot" in x) reste.push(x); else for(const k in x) if(k!=="sommets" && k!=="indices") visiter(x[k]); } })({...fiche, sommets:0, indices:0});
  const [s, i, r]=await Promise.all([deplier("sommets.bin", fin(colonnes)), deplier("indices.bin", fin([fiche.indices])), deplier("reste.bin", fin(reste))]);

  const etaler=(source, d, Genre)=>{
    const n=taille(d), vers=m._reserver(n); m._etaler(source+d.octet, d.nombre, d.pas, d.mot, vers, d.pas*d.mot);
    const t=new Genre(m.HEAPU8.slice(vers, vers+n).buffer); m._liberer(vers); return t;
  };
  const N=fiche.sommets.nombre, vers=m._reserver(20*N); let saut=0;
  for(const d of colonnes) { m._etaler(s+d.octet, d.nombre, d.pas, d.mot, vers+saut, 20); saut+=d.pas*d.mot; }
  const points=m.HEAPU8.slice(vers, vers+20*N); m._liberer(vers); m._liberer(s);
  const indices=etaler(i, fiche.indices, Uint32Array); m._liberer(i);
  const trois=etaler(r, fiche.heure.sondes.valeurs, Uint16Array), sondes=new Uint16Array(trois.length/3*4);
  for(let a=0, b=0;a<trois.length;) { sondes[b++]=trois[a++]; sondes[b++]=trois[a++]; sondes[b++]=trois[a++]; sondes[b++]=0x3c00; }
  const fils=etaler(r, fiche.fils, Float32Array), liens=fiche.lots.filter(l=>l.corps).map(l=>etaler(r, l.corps.liens, Uint8Array));

  for(const d of ["/mondes", "/mondes/ruelle", "/mondes/commun", "/mondes/commun/sayo"]) m.FS.mkdir(d);
  m.FS.writeFile("/mondes/ruelle/monde.json", accueil);
  const mots=m.stringToNewUTF8(texte), bon=m._demarrer(mots, r); m._liberer(mots); m._liberer(r);
  if(!bon) throw Error("La ruelle ne s’ouvre pas : "+m.UTF8ToString(m._refus())+".");
  m.FS.unlink("/mondes/commun/sayo/allure.bin");
  return {m, fiche, accueil:JSON.parse(accueil), tables:{points, indices, fils, liens, sondes, fichier:n=>obtenir(n).then(r=>r.blob())}};
}
