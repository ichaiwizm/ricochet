#!/usr/bin/env node
// Jouer le ricochet du jour, envoyer un défi, puis le relever, dans un vrai Chrome sans fenêtre et sans bruit.
// node essais/jour.mjs [--jour=2027-01-02] [--images=dossier] [--chrome=chemin] [--lent]
// --lent passe le rendu au processeur, pour une machine sans carte graphique.
// Le presse-papiers de la machine n’est utilisé que sous Linux ou en intégration continue ; ailleurs, un faux le remplace pour ne rien effacer.
// Demande Node 22 et playwright-core. Le jeu avance image par image : le résultat ne dépend pas de la machine.
import {mkdirSync} from "node:fs"; import {once} from "node:events"; import {createRequire} from "node:module"; import {join} from "node:path"; import {servir} from "../jouer.mjs";
const choix=Object.fromEntries(process.argv.slice(2).map(a=>{ const [n, ...v]=a.replace(/^--/, "").split("="); return [n, v.join("=") || true]; })), {chromium}=createRequire(process.env.PLAYWRIGHT ?? import.meta.url)("playwright-core");
const date=choix.jour ?? "2027-01-02", serveur=servir(); await once(serveur, "listening"); const base="http://127.0.0.1:"+serveur.address().port, attendu=(vrai, quoi)=>{ if(!vrai) throw Error(quoi); }, depart=Date.now(), vrai=process.platform==="linux" || !!process.env.CI, plaintes=[], dehors=[];
const navigateur=await chromium.launch({headless:true, ...choix.chrome ? {executablePath:choix.chrome} : {channel:"chrome"}, args:["--mute-audio", "--ignore-gpu-blocklist", ...process.platform==="linux" || choix.lent ? ["--use-angle=swiftshader", "--enable-unsafe-swiftshader"] : []]});
if(choix.images) mkdirSync(choix.images, {recursive:true});
const ouvrir=async(adresse, langue="fr-FR", copie=true)=>{
  const c=await navigateur.newContext({viewport:{width:960, height:600}, locale:langue, serviceWorkers:"block", permissions:copie && vrai ? ["clipboard-read", "clipboard-write"] : []}), p=await c.newPage();
  if(copie && !vrai) await p.addInitScript(()=>{ let t=""; Object.defineProperty(navigator, "clipboard", {value:{writeText:async x=>{ t=x; }, readText:async()=>t}}); });
  if(!copie) await p.addInitScript(()=>{ Object.defineProperty(navigator, "clipboard", {value:undefined}); document.execCommand=()=>false; });
  p.on("pageerror", e=>plaintes.push(e.message)); p.on("console", m=>{ if(m.type()==="error") plaintes.push(m.text()); });
  await p.route("**", r=>{ const u=r.request().url(); if(u.startsWith(base) || /^(data|blob):/.test(u)) return r.continue(); dehors.push(u); return r.abort(); });
  await p.goto(base+adresse); await p.waitForFunction(()=>document.body.classList.contains("pret"), null, {timeout:90000}); await p.evaluate(()=>{ ricochetEssai.manuel=true; ricochetEssai.finesse(.6); }); return p;
};
const avancer=(p, t)=>p.evaluate(t=>{ const r=ricochetEssai.rendu, d=r.render; r.render=()=>{}; ricochetEssai.passer(t); r.render=d; }, t), mot=(p, id)=>p.locator("#"+id).textContent();
const photo=async(p, nom)=>{ if(!choix.images) return; await p.evaluate(()=>{ ricochetEssai.passer(1/60); ricochetEssai.rendu.domElement.toDataURL(); }); await p.screenshot({path:join(choix.images, nom+".jpg"), type:"jpeg", quality:86, timeout:120000}); };
const descendre=async(p, soin)=>{ await p.click("#partir"); await p.evaluate(x=>ricochetEssai.piloter(x), soin); for(let t=0;t<120 && await p.evaluate(()=>ricochetEssai.etat)!=="fin";t+=5) await avancer(p, 5); attendu(await p.evaluate(()=>ricochetEssai.etat)==="fin", "la descente du jour ne finit pas"); await avancer(p, 4); return p.evaluate(()=>ricochetEssai.passage.temps); };
try {
  // Sans date, la page garde le grand parcours ; son bouton mène au jour et en revient.
  let p=await ouvrir("/?essai"); attendu(await mot(p, "titre")==="La descente aux lanternes", "le grand parcours a changé de nom"); await Promise.all([p.waitForURL(/jour/), p.click("#autre")]); await p.waitForFunction(()=>document.body.classList.contains("pret"), null, {timeout:90000}); attendu(await mot(p, "titre")==="Le ricochet du jour", "le bouton ne mène pas au jour"); await p.context().close();
  p=await ouvrir("/?essai&jour="+date); await photo(p, "1-accueil"); const t=await descendre(p, .5); await p.click("#defier"); await p.waitForFunction(()=>document.getElementById("defier-mot").textContent); attendu((await mot(p, "defier-mot")).startsWith("Lien copié"), "le lien n’est pas copié");
  const lien=await p.evaluate(()=>navigator.clipboard.readText()), u=new URL(lien), suite=`/?essai&jour=${u.searchParams.get("jour")}${u.hash}`; attendu(u.protocol==="https:" && u.searchParams.get("jour")===date && lien.length<600, "lien inattendu : "+lien); await photo(p, "2-lien"); await p.context().close();
  p=await ouvrir(suite, "en-US", false); const defi=await mot(p, "but"); attendu(/friend/.test(defi), "le défi ne s’annonce pas : "+defi); await photo(p, "3-defi"); const t2=await descendre(p, 1); attendu(t2<t && await mot(p, "fin-titre")==="Challenge won", "un passage plus rapide ne gagne pas le défi");
  await p.click("#defier"); attendu(await p.locator("#defier-lien").isVisible() && (await p.locator("#defier-lien").inputValue()).startsWith("https:"), "sans presse-papiers, le lien ne s’affiche pas"); await photo(p, "4-gagne"); const rapide=new URL(await p.locator("#defier-lien").inputValue()); const absents=await p.evaluate(()=>[...ricochetLangue.absents]); attendu(!absents.length, "mots sans anglais : "+absents.join(", ")); await p.context().close();
  p=await ouvrir(`/?essai&jour=${date}${rapide.hash}`); const t3=await descendre(p, .5); attendu(t3>t2 && await mot(p, "fin-titre")==="Le défi tient encore", "un passage plus lent gagne le défi"); await photo(p, "5-perdu"); await p.context().close();
  p=await ouvrir(suite.slice(0, -9)); attendu((await mot(p, "but")).includes("abîmé"), "un lien abîmé ne se dit pas"); await p.context().close();
  attendu(!plaintes.length, "la page se plaint : "+plaintes.slice(0, 4).join(" | ")); attendu(!dehors.length, "demande au dehors : "+dehors[0]);
  console.log(`Ricochet du ${date} : premier ${t.toFixed(2)} s, défi relevé en ${t2.toFixed(2)} s, défi manqué en ${t3.toFixed(2)} s, lien de ${lien.length} caractères, presse-papiers ${vrai ? "vrai" : "remplacé"}.`);
} catch(e) { process.exitCode=1; console.log(e.message, plaintes.slice(0, 4).join(" | ")); }
console.log(`Durée du banc : ${Math.round((Date.now()-depart)/1000)} s.`); await navigateur.close(); serveur.close();
