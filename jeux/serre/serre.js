// Lire une maquette rangée par jeux/serre/serrer.py, bloc après bloc, pendant qu'elle arrive.
const nom=t=>new TextDecoder().decode(t.subarray(0, 7));
const PAGE=65536, COURT="Un fichier du jeu est incomplet. Recharge la page.";
/// `reponse` et `module` viennent de fetch. `place(taille)` donne le tableau où écrire, `avancer(part)` suit le réseau.
export async function desserrer(reponse, module, {place=n=>new Uint8Array(n), avancer=()=>{}, plafond=2**29}={}) {
  const source=module instanceof Uint8Array ? module : await (await module).arrayBuffer();
  const {instance:{exports:lecteur}}=await WebAssembly.instantiate(source);
  const total=Number(reponse.headers.get("content-length")), flux=reponse.body.getReader();
  let morceaux=[], dispo=0, recu=0;
  /// Les `n` octets suivants, à leur place dans `vers`.
  async function prendre(n, vers, ou=0) {
    while(dispo<n) {
      const {value, done}=await flux.read();
      if(done) throw Error(COURT);
      morceaux.push(value); dispo+=value.length; recu+=value.length;
      avancer(Math.min(1, recu/(total||recu)));
    }
    dispo-=n;
    while(n) {
      const m=morceaux[0], k=Math.min(n, m.length);
      vers.set(m.subarray(0, k), ou); ou+=k; n-=k;
      if(k===m.length) morceaux.shift(); else morceaux[0]=m.subarray(k);
    }
    return vers;
  }
  const tete=await prendre(20, new Uint8Array(20)), v=new DataView(tete.buffer), taille=Number(v.getBigUint64(8, true)), n=v.getUint32(16, true);
  if(nom(tete)!=="JPSER01" || n>4096) throw Error(COURT);
  if(taille>plafond) throw Error("Un fichier du jeu est plus grand que prévu.");
  const plan=new DataView((await prendre(20*n, new Uint8Array(20*n))).buffer), dst=place(taille), base=lecteur.debut();
  let ou=0;
  for(let i=0;i<n;i++) {
    const [genre, large, serres, lus, rendus]=[0,1,2,3,4].map(k=>plan.getUint32(20*i+4*k, true));
    if(Math.max(serres, lus, rendus)>2**25 || ou+rendus>taille) throw Error(COURT);
    const manque=base+serres+lus+rendus-lecteur.memory.buffer.byteLength;
    if(manque>0) lecteur.memory.grow(Math.ceil(manque/PAGE));
    // La mémoire peut changer de place pendant l'attente du réseau, jamais pendant la lecture d'un bloc.
    const bloc=await prendre(serres, new Uint8Array(serres)), m=new Uint8Array(lecteur.memory.buffer), t=base+serres, s=t+lus;
    m.set(bloc, base);
    if(!lecteur.lire(base, serres, t, lus, genre, large, s, rendus)) throw Error(COURT);
    dst.set(m.subarray(s, s+rendus), ou); ou+=rendus;
  }
  if(ou!==taille) throw Error(COURT);
  return dst;
}
