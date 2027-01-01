import charger from "./lecteur.mjs";

async function obtenir(chemin) {
  const reponse=await fetch(chemin);
  if(!reponse.ok)throw Error("Fichier indisponible. Relance la visite quand la connexion sera rétablie.");
  return reponse;
}
export async function ouvrir(id,progression) {
  const chemin="./mondes/"+id+"/";
  const [m,fiche,regle,monde]=await Promise.all([
    charger(), obtenir(chemin+"monde.json").then(r=>r.text()),
    obtenir(chemin+"decouverte.json").then(r=>r.text()),obtenir(chemin+"monde.bin")
  ]);
  const taille=Number(monde.headers.get("content-length"));
  const flux=monde.body.getReader(), paquets=[];
  let lu=0;
  while(true){
    const {value,done}=await flux.read();
    if(done)break;
    paquets.push(value); lu+=value.length;
    progression(lu,taille);
  }
  const archive=new Blob(paquets);
  const entete=await archive.slice(0,16).arrayBuffer();
  const tailleBrute=Number(new DataView(entete).getBigUint64(8,true));
  if(new TextDecoder().decode(entete.slice(0,7))!=="JPZLIB1"||tailleBrute>48*1024*1024)
    throw Error("Fichier de maquette incorrect.");
  const decompresse=archive.slice(16).stream().pipeThrough(new DecompressionStream("deflate"));
  const brut=await new Response(decompresse).arrayBuffer();
  if(brut.byteLength!==tailleBrute)throw Error("Maquette incomplète.");
  m.FS.writeFile("/monde.json",fiche);
  m.FS.writeFile("/decouverte.json",regle);
  const base=m._reserver(tailleBrute);
  if(!base)throw Error("Mémoire insuffisante pour cette maquette.");
  m.HEAPU8.set(new Uint8Array(brut),base);
  if(!m._demarrer())throw Error("Impossible de démarrer la découverte.");
  return {m,fiche:JSON.parse(fiche),brut};
}

export function indications(m) {
  const ptr=m._cadrer(), mem=m.HEAPU8.buffer;
  const vue=new Float32Array(mem,ptr,14);
  const liste=[];
  for(let i=0,base=m._reperes();i<m._nombre();i++){
    const repere=base+20*i;
    const [x,y,taille]=new Float32Array(mem,repere,3);
    const [aspect,relie]=new Uint32Array(mem,repere+12,2);
    liste.push({x,y,taille,aspect,relie:!!(relie&255)});
  }
  return {vue,liste,titre:m.UTF8ToString(m._titre()),phrase:m.UTF8ToString(m._indice()),haut:!!m._enHaut()};
}
