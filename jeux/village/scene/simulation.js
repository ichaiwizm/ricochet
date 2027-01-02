// Charger un lieu : son module, ses fiches, puis sa maquette dépliée directement dans la mémoire du module.
import charger from "./lecteur.mjs";

async function obtenir(chemin) {
  const reponse=await fetch(chemin);
  if(!reponse.ok) throw Error("Un fichier du lieu est indisponible. Recharge la page quand la connexion sera rétablie.");
  return reponse;
}
async function facultatif(chemin) {
  const reponse=await fetch(chemin);
  return reponse.ok ? reponse.text() : null;
}
export async function ouvrir(id, avancement=()=>{}) {
  const chemin="./mondes/"+id+"/";
  const [m, texte, gestes, monde]=await Promise.all([
    charger(), obtenir(chemin+"monde.json").then(r=>r.text()), facultatif(chemin+"gestes.json"), obtenir(chemin+"monde.bin")
  ]);
  const fiche=JSON.parse(texte);
  const style=await obtenir("./rendus/"+fiche.rendu+".json").then(r=>r.json());
  m.FS.mkdir("/lieu");
  m.FS.writeFile("/lieu/monde.json", texte);
  if(gestes) m.FS.writeFile("/lieu/gestes.json", gestes);
  if(fiche.effets?.fenetres) m.FS.writeFile("/lieu/fenetres.json", await obtenir(chemin+"fenetres.json").then(r=>r.text()));

  const total=Number(monde.headers.get("content-length"));
  const flux=monde.body.getReader();
  let tete=new Uint8Array(0), recu=0;
  while(tete.length<16) {
    const {value, done}=await flux.read();
    if(done) throw Error("La maquette est incomplète.");
    const suite=new Uint8Array(tete.length+value.length);
    suite.set(tete); suite.set(value, tete.length);
    tete=suite;
  }
  recu=tete.length;
  const brute=Number(new DataView(tete.buffer).getBigUint64(8, true));
  if(new TextDecoder().decode(tete.slice(0,7))!=="JPZLIB1") throw Error("La maquette n’a pas le format attendu.");
  const base=m._reserver(brute);
  if(!base) throw Error("Cette maquette demande trop de mémoire.");
  let premier=tete.slice(16);
  const comprime=new ReadableStream({
    async pull(sortie) {
      if(premier) { sortie.enqueue(premier); premier=null; return; }
      const {value, done}=await flux.read();
      if(done) { sortie.close(); return; }
      recu+=value.length;
      avancement(Math.min(1, recu/(total||recu)));
      sortie.enqueue(value);
    },
    cancel:raison=>flux.cancel(raison)
  });
  const brut=comprime.pipeThrough(new DecompressionStream("deflate")).getReader();
  let ecrit=0;
  while(true) {
    const {value, done}=await brut.read();
    if(done) break;
    if(ecrit+value.length>brute) throw Error("La maquette est plus grande qu’annoncé.");
    m.HEAPU8.set(value, base+ecrit);
    ecrit+=value.length;
  }
  if(ecrit!==brute) throw Error("La maquette est incomplète.");
  if(!m._demarrer((style.palette?.bassin?.[0]??0)>0)) throw Error("Ce lieu ne s’ouvre pas : "+m.UTF8ToString(m._refus())+".");
  return {m, fiche, style};
}
