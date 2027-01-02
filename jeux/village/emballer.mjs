#!/usr/bin/env node
// Réunir les fichiers trop lourds pour Git dans une archive et écrire les deux inventaires.
import {readFileSync, writeFileSync, readdirSync} from "node:fs";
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
const contenus=[], lots=[];
for(const nom of fichiers.filter(lourd)) { const d=readFileSync(new URL(nom, scene)); contenus.push([nom, d.length, cle(d)]); lots.push(d); }
const brut=Buffer.concat(lots), lot=gzipSync(brut, {level:9}), sha256=cle(lot), tag="village-"+sha256.slice(0,16);
writeFileSync(new URL("./scene/fichiers.json", import.meta.url), JSON.stringify({fichiers}, null, 2)+"\n");
writeFileSync(new URL("./"+tag+".gz", import.meta.url), lot);
writeFileSync(new URL("./ressources.json", import.meta.url), JSON.stringify({tag, nom:tag+".gz", octets:lot.length, taille:brut.length, sha256, contenus}, null, 2)+"\n");
console.log(tag+".gz", (lot.length/1e6).toFixed(1)+" Mo", contenus.length+" fichiers");
