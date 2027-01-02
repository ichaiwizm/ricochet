#!/usr/bin/env node
// Rejouer des trajets avec le moteur du navigateur, sans dessin : node essais/sans-image.mjs <lieu> [trajet…]
import {readFileSync, readdirSync, existsSync} from "node:fs";
import {desserrer} from "../scene/serre.js";
import charger from "../scene/lecteur.mjs";
import {trajet} from "./trajet.js";
const [lieu="village-marees", ...choisis]=process.argv.slice(2).filter(x=>x!=="--tout"), bavard=process.argv.includes("--tout");
const ici=new URL("../scene/", import.meta.url), chemin=new URL("mondes/"+lieu+"/", ici), dossier=new URL("trajets/"+lieu+"/", import.meta.url);
const fiche=JSON.parse(readFileSync(new URL("monde.json", chemin)));
const style=JSON.parse(readFileSync(new URL("rendus/"+fiche.rendu+".json", ici)));
const lot=readFileSync(new URL("monde.bin", chemin)), brut=await desserrer(new Response(lot), readFileSync(new URL("serre.wasm", ici)));
let refuses=0;
for(const nom of choisis.length ? choisis : readdirSync(dossier).filter(n=>n.endsWith(".txt")).map(n=>n.slice(0,-4)).sort()) {
  const m=await charger();
  m.FS.mkdir("/lieu");
  for(const f of ["monde.json","gestes.json","fenetres.json"])
    if(existsSync(new URL(f, chemin))) m.FS.writeFile("/lieu/"+f, readFileSync(new URL(f, chemin)));
  const ou=m._reserver(brut.length);
  m.HEAPU8.set(brut, ou);
  if(!m._demarrer((style.palette?.bassin?.[0]??0)>0)) throw Error(m.UTF8ToString(m._refus()));
  let pas=0;
  try {
    await trajet(m, readFileSync(new URL(nom+".txt", dossier), "utf8"), {noter:l=>{ pas++; if(bavard) console.log("  "+l); }});
    console.log(`${nom} : suivi jusqu’au bout, ${pas} étapes, ${m._heure().toFixed(1)} s`);
  } catch(e) { refuses++; console.error(`${nom} : ${e.message}`); }
}
process.exitCode=refuses?1:0;
