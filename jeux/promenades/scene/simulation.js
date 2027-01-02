import charger from "./lecteur.mjs";
import { deplier } from "./pli.js";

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
  const brut=await deplier(monde,{avancer:(part,lu,taille)=>progression(lu,taille),plafond:48*1024*1024});
  m.FS.writeFile("/monde.json",fiche);
  m.FS.writeFile("/decouverte.json",regle);
  const base=m._reserver(brut.length);
  if(!base)throw Error("Mémoire insuffisante pour cette maquette.");
  m.HEAPU8.set(brut,base);
  if(!m._demarrer())throw Error("Impossible de démarrer la découverte.");
  return {m,fiche:JSON.parse(fiche),brut:brut.buffer};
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
