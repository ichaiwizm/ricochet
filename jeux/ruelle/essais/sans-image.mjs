#!/usr/bin/env node
// Rejouer la descente avec le moteur du navigateur, sans dessin : node essais/sans-image.mjs [trajet…] [--tout]
import {readFileSync, readdirSync} from "node:fs";
import {trajet} from "./trajet.js";
const choisis=process.argv.slice(2).filter(x=>x!=="--tout"), bavard=process.argv.includes("--tout");
const scene=new URL("../scene/", import.meta.url);
// La page lit ses fichiers sur le réseau : ici, sur le disque.
globalThis.fetch=async u=>{ const nom=String(u).replace(/^\.\//, ""), b=readFileSync(new URL(nom, scene)); return new Response(b, {headers:{"content-length":String(b.length)}}); };
const {ouvrir}=await import("../scene/simulation.js");
let refuses=0;
for(const nom of choisis.length ? choisis : readdirSync(new URL("./", import.meta.url)).filter(n=>n.endsWith(".txt")).map(n=>n.slice(0,-4)).sort()) {
  const {m}=await ouvrir();
  try { await trajet(m, readFileSync(new URL(nom+".txt", import.meta.url), "utf8"), {noter:l=>{ if(bavard) console.log("  "+l); }}); console.log(nom+" : suivi jusqu’au bout"); }
  catch(e) { refuses++; console.error(nom+" : "+e.message); }
}
process.exitCode=refuses ? 1 : 0;
