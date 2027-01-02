#!/usr/bin/env node
// Réunir les fichiers trop lourds pour Git dans une archive par monde et écrire les deux inventaires.
import {readFileSync, writeFileSync, readdirSync, rmSync} from "node:fs";
import {createHash} from "node:crypto";
import {gzipSync} from "node:zlib";
const scene=new URL("./scene/", import.meta.url), cle=x=>createHash("sha256").update(x).digest("hex");
const lourd=nom=>/^lecteur\.|\.(bin|wav|flac|jpg)$/.test(nom);
function parcourir(dossier="") {
  return readdirSync(new URL(dossier, scene), {withFileTypes:true}).flatMap(f=>f.isDirectory() ? parcourir(dossier+f.name+"/") : [dossier+f.name]);
}
// Le tableau des sons suit l'inventaire servi avec la page.
const {sons}=JSON.parse(readFileSync(new URL("mondes/commun/sons/sons.json", scene)));
const pages={"CC0 1.0":"https://creativecommons.org/publicdomain/zero/1.0/", "Domaine public":"https://creativecommons.org/publicdomain/mark/1.0/"};
const lignes=Object.values(sons).flatMap(s=>s.variantes).map(v=>{
  if(!pages[v.licence] || !v.auteur || !v.source) throw Error("Droits à établir pour "+v.fichier);
  return `| ${v.fichier} | ${v.auteur} | [${v.licence}](${pages[v.licence]}) | ${v.source} | \`${v.sha256}\` |`;
});
writeFileSync(new URL("./SONS.md", import.meta.url), `# Crédits des sons

${lignes.length} bruitages, coupés, réglés en niveau et convertis pour Ricochet. L’empreinte est celle du fichier livré.

| Fichier | Auteur | Licence | Page | SHA-256 |
| --- | --- | --- | --- | --- |
${lignes.join("\n")}
`);
const fichiers=parcourir().filter(n=>n!=="fichiers.json").sort();
// Un bruit que plusieurs mondes demandent rejoint l'archive commune. Les autres suivent leur monde.
const {mondes}=JSON.parse(readFileSync(new URL("mondes.json", scene)));
const demandes=new Map();
for(const {id} of mondes) {
  const f=JSON.parse(readFileSync(new URL(`mondes/${id}/sons.json`, scene)));
  const noms=new Set([f.ambiances, f.hasards, f.instants, f.gestes, f.pas?.sols].flatMap(l=>l??[]).map(x=>x.son));
  if(f.pas?.ailleurs) noms.add(f.pas.ailleurs);
  for(const n of noms) for(const v of sons[n].variantes) { const k="mondes/commun/sons/"+v.fichier; demandes.set(k, [...demandes.get(k)??[], id]); }
}
const place=nom=>{
  const ou=demandes.get(nom) ?? mondes.map(m=>m.id).filter(id=>nom.startsWith(`mondes/${id}/`));
  return ou.length===1 ? ou[0] : "commun";
};
for(const f of readdirSync(new URL("./", import.meta.url))) if(/^petits-mondes-.*\.gz$/.test(f)) rmSync(new URL("./"+f, import.meta.url));
const lots={};
for(const n of ["commun", ...mondes.map(m=>m.id)]) {
  const contenus=[], donnees=[];
  for(const nom of fichiers.filter(f=>lourd(f) && place(f)===n)) { const d=readFileSync(new URL(nom, scene)); contenus.push([nom, d.length, cle(d)]); donnees.push(d); }
  const brut=Buffer.concat(donnees), lot=gzipSync(brut, {level:9}), sha256=cle(lot), nom=`petits-mondes-${n}-${sha256.slice(0,16)}.gz`;
  writeFileSync(new URL("./"+nom, import.meta.url), lot);
  lots[n]={nom, octets:lot.length, taille:brut.length, sha256, contenus};
  console.log(nom, (lot.length/1e6).toFixed(1)+" Mo", contenus.length+" fichiers");
}
writeFileSync(new URL("./scene/fichiers.json", import.meta.url), JSON.stringify({fichiers}, null, 2)+"\n");
writeFileSync(new URL("./ressources.json", import.meta.url), JSON.stringify({tag:"petits-mondes-"+cle(JSON.stringify(lots)).slice(0,16), lots}, null, 2)+"\n");
