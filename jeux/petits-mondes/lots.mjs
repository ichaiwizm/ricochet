// Les fichiers trop lourds pour Git : une archive commune et une par monde, vérifiées à la lecture.
import {telecharger} from "../../telecharger.mjs";
import {existsSync, readFileSync, writeFileSync} from "node:fs";
import {createHash} from "node:crypto";
import {gunzipSync} from "node:zlib";

const sha=x=>createHash("sha256").update(x).digest("hex");
export const plan=JSON.parse(readFileSync(new URL("./ressources.json", import.meta.url)));
export const mondes=Object.keys(plan.lots).filter(n=>n!=="commun");

async function lire({nom, octets, taille, sha256, contenus}) {
  const local=new URL("./"+nom, import.meta.url), present=existsSync(local);
  if(!present) console.log(`Téléchargement de ${nom}, ${Math.ceil(octets/1e6)} Mo…`);
  const lot=present ? readFileSync(local) : await telecharger(`https://github.com/ichaiwizm/ricochet/releases/download/${plan.tag}/${nom}`, octets);
  if(lot.length!==octets || sha(lot)!==sha256) throw Error("Ressources endommagées ou différentes de la version attendue.");
  const brut=gunzipSync(lot, {maxOutputLength:taille}), fichiers=[];
  if(brut.length!==taille) throw Error("Lot de ressources incomplet.");
  let i=0;
  for(const [n, longueur, empreinte] of contenus) {
    const d=brut.subarray(i, i+=longueur);
    if(sha(d)!==empreinte) throw Error("Ressource illisible.");
    fichiers.push([n, d]);
  }
  if(i!==brut.length) throw Error("Données inattendues.");
  if(!present) writeFileSync(local, lot, {flag:"wx"});
  return fichiers;
}
/// Les fichiers communs et ceux des mondes demandés.
export async function charger(voulus=mondes) {
  const resultat=new Map();
  for(const n of ["commun", ...voulus]) {
    if(!Object.hasOwn(plan.lots, n)) throw Error(`« ${n} » n'existe pas. Mondes : ${mondes.join(", ")}.`);
    for(const [nom, d] of await lire(plan.lots[n])) resultat.set(nom, d);
  }
  return resultat;
}
