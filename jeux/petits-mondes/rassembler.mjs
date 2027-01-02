// Reprendre le dessin, la simulation et les mondes dans une copie de l'atelier de Ricochet.
// node rassembler.mjs <atelier> <monde…>
import {copyFile, mkdir, readFile, readdir, rm, writeFile} from "node:fs/promises";
import {execFileSync} from "node:child_process";
import {dirname, join, relative} from "node:path";
import {fileURLToPath} from "node:url";
import {createHash} from "node:crypto";
import {plier} from "../pli/plier.mjs";
import {deplier} from "./scene/pli.js";

const ici=dirname(fileURLToPath(import.meta.url)), [atelier, ...mondes]=process.argv.slice(2);
if(!atelier || !mondes.length) throw Error("Donner le dossier de l'atelier, puis les mondes.");
const copier=async(de, vers)=>{ await mkdir(dirname(vers), {recursive:true}); await copyFile(de, vers); };
const sha=x=>createHash("sha256").update(x).digest("hex");

// Les nuanceurs restent ceux de l'atelier. nuanceurs.mjs les adapte au navigateur.
const rendu=join(atelier, "outils/japon/rendu");
await rm(join(ici, "dessin/sources"), {recursive:true, force:true});
for(const nom of await readdir(rendu)) {
  if(!/\.(glsl|vert|frag)$/.test(nom) || /^(platre|carte\.frag)/.test(nom)) continue;
  await copier(join(rendu, nom), join(ici, "dessin/sources", nom));
}

// Seuls les fichiers que visite.cpp atteint, trouvés par le compilateur.
const regles=(await readdir(join(atelier, "moteur/escales"))).filter(n=>n.endsWith(".cpp")).map(n=>"moteur/escales/"+n);
const unites=[...["FicheGestes", "GestesMonde", "PointageMonde", "Barque"].map(n=>"moteur/"+n+".cpp"), ...regles,
  ...["Json", "Sillage", "Flottaison", "Ruissellement", "Flotteurs", "Embarquement"].map(n=>"noyau/"+n+".cpp")];
const web=join(ici, "moteur-web");
for(const d of ["moteur", "noyau", "ombres", "son"]) await rm(join(web, d), {recursive:true, force:true});
const inclusions=["moteur", "ombres", "noyau/include", "son/include"].flatMap(d=>["-I", join(atelier, d)]);
const lus=execFileSync("g++", ["-std=c++20", "-MM", "-DATELIER", ...inclusions, join(web, "visite.cpp"), ...unites.map(u=>join(atelier, u))],
  {encoding:"utf8", maxBuffer:1<<24}).replace(/\\\n/g, " ").split(/\s+/);
const fichiers=new Set([...unites, ...lus.filter(f=>f && !f.endsWith(":")).map(f=>relative(atelier, f)).filter(f=>!f.startsWith(".."))]);
for(const f of fichiers) await copier(join(atelier, f), join(web, f));
console.log(fichiers.size+" fichiers du moteur");

// Chaque monde, sa fiche, ses mots anglais et le style qu'il demande. Les maquettes se rangent au format commun, sans perte.
const catalogue=JSON.parse(await readFile(join(atelier, "mondes/commun/sons/sons.json"))).sons, voulus=new Set();
for(const id of mondes) {
  const source=join(atelier, "mondes", id), cible=join(ici, "scene/mondes", id);
  const fiche=JSON.parse(await readFile(join(source, "monde.json")));
  for(const nom of ["monde.json", "decouverte.json", "anglais.json", "sons.json", "vignette.jpg", ...fiche.effets?.fenetres ? ["fenetres.json"] : []])
    await copier(join(source, nom), join(cible, nom));
  await copier(join(atelier, "rendus", fiche.rendu+".json"), join(ici, "scene/rendus", fiche.rendu+".json"));
  const origine=await readFile(join(source, "monde.bin")), deja=await readFile(join(cible, "monde.bin")).catch(()=>null);
  const brut=Buffer.from(await deplier(new Response(origine))), pareil=async x=>!Buffer.compare(brut, Buffer.from(await deplier(new Response(x))));
  const garde=deja && await pareil(deja).catch(()=>false), range=garde ? deja : plier(brut);
  if(!garde && !await pareil(range)) throw Error("La relecture de "+id+" diffère.");
  await writeFile(join(cible, "monde.bin"), range);
  console.log(id, origine.length, "→", range.length, sha(brut));
  const sons=JSON.parse(await readFile(join(source, "sons.json")));
  for(const x of [sons.ambiances, sons.hasards, sons.instants, sons.gestes, sons.pas?.sols].flatMap(l=>l??[])) voulus.add(x.son);
  if(sons.pas?.ailleurs) voulus.add(sons.pas.ailleurs);
}
const gardes=Object.fromEntries(Object.entries(catalogue).filter(([n])=>voulus.has(n)));
for(const v of Object.values(gardes).flatMap(s=>s.variantes)) await copier(join(atelier, "mondes/commun/sons", v.fichier), join(ici, "scene/mondes/commun/sons", v.fichier));
await writeFile(join(ici, "scene/mondes/commun/sons/sons.json"), JSON.stringify({version:1, sons:gardes}, null, 2)+"\n");
console.log(Object.keys(gardes).length+" sons");
