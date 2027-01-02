// Reprendre le dessin, la simulation et le monde dans une copie de l'atelier de Ricochet.
// node rassembler.mjs <atelier> [lieu]
import {copyFile, mkdir, readFile, readdir, rm, writeFile} from "node:fs/promises";
import {execFileSync} from "node:child_process";
import {dirname, join, relative} from "node:path";
import {fileURLToPath} from "node:url";
import {createHash} from "node:crypto";

const ici=dirname(fileURLToPath(import.meta.url));
const [atelier, lieu="village-marees"]=process.argv.slice(2);
if(!atelier) throw Error("Donner le dossier de l'atelier.");
const copier=async(de, vers)=>{
  await mkdir(dirname(vers), {recursive:true});
  await copyFile(de, vers);
};

// Les nuanceurs restent ceux de l'atelier. nuanceurs.mjs les adapte au navigateur.
const rendu=join(atelier, "outils/japon/rendu");
await rm(join(ici, "dessin/sources"), {recursive:true, force:true});
for(const nom of await readdir(rendu)) {
  if(!/\.(glsl|vert|frag)$/.test(nom) || /^(platre|carte\.frag)/.test(nom)) continue;
  await copier(join(rendu, nom), join(ici, "dessin/sources", nom));
}

// Seuls les fichiers que visite.cpp atteint, trouvés par le compilateur.
const unites=["moteur/FicheGestes.cpp", "moteur/GestesMonde.cpp", "moteur/PointageMonde.cpp", "moteur/Barque.cpp",
  ...["Json", "Sillage", "Flottaison", "Ruissellement", "Flotteurs", "Embarquement"].map(n=>"noyau/"+n+".cpp")];
const web=join(ici, "moteur-web");
for(const d of ["moteur", "noyau", "ombres", "son"]) await rm(join(web, d), {recursive:true, force:true});
const inclusions=["moteur", "ombres", "noyau/include", "son/include"].flatMap(d=>["-I", join(atelier, d)]);
const lus=execFileSync("g++", ["-std=c++20", "-MM", "-DATELIER", ...inclusions, join(web, "visite.cpp"), ...unites.map(u=>join(atelier, u))],
  {encoding:"utf8", maxBuffer:1<<24}).replace(/\\\n/g, " ").split(/\s+/);
const fichiers=new Set([...unites, ...lus.filter(f=>f && !f.endsWith(":")).map(f=>relative(atelier, f)).filter(f=>!f.startsWith(".."))]);
for(const f of fichiers) await copier(join(atelier, f), join(web, f));

// Le monde, sa fiche et le style qu'il demande.
const source=join(atelier, "mondes", lieu), cible=join(ici, "scene/mondes", lieu);
const catalogue=JSON.parse(await readFile(join(source, "monde.json")));
for(const nom of ["monde.json", "gestes.json", "fenetres.json"]) {
  try { await copier(join(source, nom), join(cible, nom)); } catch(e) { if(e.code!=="ENOENT") throw e; }
}
// La maquette est serrée pour le réseau. Il faut Python et NumPy.
execFileSync("python3", [join(ici, "../serre/serrer.py"), join(source, "monde.bin"), join(cible, "monde.bin")], {stdio:"inherit"});
const trajets=join(atelier, "outils/escales", lieu, "visite");
for(const nom of await readdir(trajets).catch(()=>[])) if(nom.endsWith(".txt")) await copier(join(trajets, nom), join(ici, "essais/trajets", lieu, nom));
await copier(join(atelier, "rendus", catalogue.rendu+".json"), join(ici, "scene/rendus", catalogue.rendu+".json"));
const somme=createHash("sha256").update(await readFile(join(cible, "monde.bin"))).digest("hex");
console.log(fichiers.size+" fichiers du moteur, "+lieu+" "+somme);
