#!/usr/bin/env node
// Jouer les parties avec le moteur du navigateur, sans dessin : node essais/sans-image.mjs [monde…] [--tout]
import {readFileSync, existsSync} from "node:fs";
import charger from "../scene/lecteur.mjs";
import {deplier} from "../scene/pli.js";
import {partie} from "./partie.js";
import {hoteSeul} from "./hote.js";

const ici=new URL("../scene/", import.meta.url), bavard=process.argv.includes("--tout");
const mondes=JSON.parse(readFileSync(new URL("mondes.json", ici))).mondes.map(x=>x.id);
const choisis=process.argv.slice(2).filter(x=>!x.startsWith("--"));

async function monter(id, options) {
  const m=await charger(options), chemin=new URL("mondes/"+id+"/", ici), fiche=JSON.parse(readFileSync(new URL("monde.json", chemin)));
  const style=JSON.parse(readFileSync(new URL("rendus/"+fiche.rendu+".json", ici)));
  m.FS.mkdir("/lieu");
  for(const f of ["monde.json", "decouverte.json", "anglais.json", "fenetres.json"])
    if(existsSync(new URL(f, chemin))) m.FS.writeFile("/lieu/"+f, readFileSync(new URL(f, chemin)));
  const brut=new Uint8Array(await deplier(new Response(readFileSync(new URL("monde.bin", chemin))))), ou=m._reserver(brut.length);
  m.HEAPU8.set(brut, ou);
  if(!m._demarrer((style.palette?.bassin?.[0]??0)>0)) throw Error(m.UTF8ToString(m._refus()));
  return m;
}
{
  let refuses=0;
  for(const id of choisis.length ? choisis : mondes) try {
    const m=await monter(id), r=await partie(m, readFileSync(new URL("parties/"+id+".txt", import.meta.url), "utf8"), hoteSeul(m, l=>bavard && console.log("  "+l)));
    console.log(`${id} : partie jouée jusqu'au bout, ${r.etapes} gestes, ${r.temps.toFixed(0)} s de jeu. ${r.titre} · ${r.phrase}`);
  } catch(e) { refuses++; console.error(`${id} : ${e.message}`); }
  process.exitCode=refuses ? 1 : 0;
}
