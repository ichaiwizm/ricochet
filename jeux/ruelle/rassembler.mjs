// Reprendre le dessin, la marche et les fiches de la ruelle dans une copie de l'atelier de Ricochet.
// node rassembler.mjs <atelier> <données légères> [dossier des sons et musiques]
import {copyFile, mkdir, readFile, readdir, rm, writeFile} from "node:fs/promises";
import {dirname, join} from "node:path";
import {fileURLToPath} from "node:url";
import {createHash} from "node:crypto";
import {execFileSync} from "node:child_process";
const ici=dirname(fileURLToPath(import.meta.url)), [atelier, donnees, ecoute=atelier]=process.argv.slice(2);
if(!atelier || !donnees) throw Error("Donner le dossier de l'atelier, puis celui des données légères.");
const copier=async(de, vers)=>{ await mkdir(dirname(vers), {recursive:true}); await copyFile(de, vers); };

const rendu=join(atelier, "outils/ruelle/rendu");
await rm(join(ici, "dessin/sources"), {recursive:true, force:true});
for(const nom of await readdir(rendu)) if(/\.(glsl|vert|frag)$/.test(nom)) await copier(join(rendu, nom), join(ici, "dessin/sources", nom));
for(const f of ["moteur/Accueil.hpp","moteur/Allure.hpp","moteur/Lointain.hpp","moteur/PassageMobile.hpp","moteur/Promenade.hpp","moteur/Route.hpp","moteur/Suites.hpp","noyau/Json.cpp","noyau/include/Json.hpp"])
  await copier(join(atelier, f), join(ici, "moteur-web", f));

const scene=join(ici, "scene/monde");
await rm(scene, {recursive:true, force:true});
for(const nom of await readdir(donnees)) await copier(join(donnees, nom), join(scene, nom));
for(const nom of ["monde.json", "vignette.jpg"]) await copier(join(atelier, "mondes/ruelle", nom), join(scene, nom));

// Les bruits et la musique que la fiche nomme, avec leurs auteurs.
const sons=JSON.parse(await readFile(join(atelier, "mondes/ruelle/sons.json"))), tous=JSON.parse(await readFile(join(atelier, "mondes/commun/sons/sons.json")));
const heure=sons.heure, permis=h=>!h || (h[0]<h[1] ? heure>=h[0] && heure<h[1] : heure>=h[0] || heure<h[1]);
for(const k of ["ambiances","hasards","instants"]) sons[k]=sons[k].filter(x=>permis(x.heures));
const noms=new Set([...sons.ambiances, ...sons.hasards, ...sons.instants, ...sons.pas.sols].map(x=>x.son));
const choisis=Object.fromEntries([...noms].sort().map(n=>[n, tous.sons[n]]));
await rm(join(ici, "scene/sons"), {recursive:true, force:true});
await mkdir(join(ici, "scene/sons"), {recursive:true});
// Deux fois plus léger sans rien perdre : le même son, serré en FLAC.
for(const s of Object.values(choisis)) for(const v of s.variantes) {
  const de=join(ecoute, "mondes/commun/sons", v.fichier); v.fichier=v.fichier.replace(/\.wav$/, ".flac");
  const vers=join(ici, "scene/sons", v.fichier);
  execFileSync("ffmpeg", ["-v","error","-y","-i",de,"-map_metadata","-1","-fflags","+bitexact","-flags:a","+bitexact","-c:a","flac","-compression_level","12",vers]);
  v.sha256=createHash("sha256").update(await readFile(vers)).digest("hex");
}
await writeFile(join(ici, "scene/sons/sons.json"), JSON.stringify({...sons, sons:choisis}, null, 1)+"\n");
const fiche=JSON.parse(await readFile(join(atelier, "mondes/ruelle/monde.json"))), musiques=JSON.parse(await readFile(join(atelier, "mondes/commun/musiques/musiques.json")));
const morceaux=fiche.musique.filter(m=>permis(m.heures)).map(m=>musiques.musiques[m.morceau]);
await rm(join(ici, "scene/musiques"), {recursive:true, force:true});
for(const m of morceaux) for(const f of [m.fichier, m.fins.fichier]) await copier(join(ecoute, "mondes/commun/musiques", f), join(ici, "scene/musiques", f));
await writeFile(join(ici, "scene/musiques/musiques.json"), JSON.stringify({frequence:musiques.frequence, morceaux}, null, 1)+"\n");
console.log(Object.values(choisis).flatMap(s=>s.variantes).length+" bruits, "+morceaux.length+" musique");
