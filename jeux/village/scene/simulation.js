// Charger un lieu : son module, ses fiches, puis sa maquette dépliée directement dans la mémoire du module.
import charger from "./lecteur.mjs";
import {deplier} from "./pli.js";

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
    charger(), obtenir(chemin+"monde.json").then(r=>r.text()), facultatif(chemin+"gestes.json"), obtenir(chemin+"monde.bin"),
    ricochetLangue.code==="en" ? obtenir(chemin+"anglais.json").then(r=>r.json()).then(ricochetLangue.ajouter) : null
  ]);
  const fiche=JSON.parse(texte);
  const style=await obtenir("./rendus/"+fiche.rendu+".json").then(r=>r.json());
  m.FS.mkdir("/lieu");
  m.FS.writeFile("/lieu/monde.json", texte);
  if(gestes) m.FS.writeFile("/lieu/gestes.json", gestes);
  if(fiche.effets?.fenetres) m.FS.writeFile("/lieu/fenetres.json", await obtenir(chemin+"fenetres.json").then(r=>r.text()));

  // La maquette se déplie pendant qu'elle arrive, directement à sa place dans la mémoire du module.
  await deplier(monde, {avancer:avancement, place:taille=>{
    const base=m._reserver(taille);
    if(!base) throw Error("Cette maquette demande trop de mémoire.");
    return m.HEAPU8.subarray(base, base+taille);
  }});
  if(!m._demarrer((style.palette?.bassin?.[0]??0)>0)) throw Error("Ce lieu ne s’ouvre pas : "+m.UTF8ToString(m._refus())+".");
  // Les buts de l’histoire, que la page sait redire.
  const buts=new Map((gestes ? JSON.parse(gestes).histoire?.etapes ?? [] : []).map(e=>[e.dit, !e.fin]));
  return {m, fiche, style, buts};
}
