#!/usr/bin/env node
// Jouer les parties dans un vrai navigateur, sans fenêtre et sans son.
// node essais/navigateur.mjs [monde…] [--images=dossier] [--chrome=chemin] [--moteur=webkit] [--largeur=1280] [--hauteur=800] [--langue=en] [--qualite=2] [--court] [--tactile] [--lent]
// --lent passe le rendu au processeur, pour une machine sans carte graphique.
// Demande Node 22 et playwright-core. Le Chrome de la machine suffit, rien ne se télécharge.
import {mkdirSync, readFileSync} from "node:fs";
import {once} from "node:events";
import {createRequire} from "node:module";
import {join} from "node:path";
import {servir} from "../jouer.mjs";
import {charger} from "../lots.mjs";

const arguments_=process.argv.slice(2), choix=Object.fromEntries(arguments_.filter(a=>a.startsWith("--")).map(a=>{ const [n, ...v]=a.slice(2).split("="); return [n, v.join("=") || true]; }));
const lire=n=>readFileSync(new URL(n, import.meta.url), "utf8");
const mondes=JSON.parse(lire("../scene/mondes.json")).mondes, choisis=arguments_.filter(a=>!a.startsWith("--"));
const {[choix.moteur ?? "chromium"]:moteur}=createRequire(process.env.PLAYWRIGHT ?? import.meta.url)("playwright-core");
const serveur=servir(await charger(choisis.length ? choisis : undefined)); await once(serveur, "listening");
const base="http://127.0.0.1:"+serveur.address().port, langue=choix.langue==="en" ? "en" : "fr";
const navigateur=await moteur.launch({
  headless:true,
  ...choix.chrome ? {executablePath:choix.chrome} : choix.moteur ? {} : {channel:"chrome"},
  args:choix.moteur ? [] : ["--mute-audio", "--ignore-gpu-blocklist", ...process.platform==="linux" || choix.lent ? ["--use-angle=swiftshader", "--enable-unsafe-swiftshader"] : []]
});
const depart=Date.now(), attendu=(vrai, quoi)=>{ if(!vrai) throw Error(quoi); };
let refuses=0;
for(const {id, noms} of mondes.filter(m=>!choisis.length || choisis.includes(m.id))) {
  const contexte=await navigateur.newContext({viewport:{width:Number(choix.largeur ?? 1280), height:Number(choix.hauteur ?? 800)}, ...choix.tactile ? {hasTouch:true, isMobile:true, deviceScaleFactor:2} : {}, locale:langue==="en" ? "en-US" : "fr-FR", serviceWorkers:"block"});
  const page=await contexte.newPage(), plaintes=[], dehors=[];
  page.on("pageerror", e=>plaintes.push(e.message));
  page.on("console", c=>{ if(c.type()==="error" || c.type()==="warning" && !/GPU stall|swiftshader|GroupMarker/i.test(c.text())) plaintes.push(c.text()); });
  await page.route("**", r=>{ const u=r.request().url(); if(u.startsWith(base) || /^(data|blob):/.test(u)) return r.continue(); dehors.push(u); return r.abort(); });
  const dossier=choix.images && join(choix.images, id);
  if(dossier) mkdirSync(dossier, {recursive:true});
  const debut=Date.now();
  try {
    await page.goto(`${base}/?monde=${id}&lang=${langue}&essai${choix.qualite===undefined ? "" : "&qualite="+choix.qualite}`);
    await page.waitForFunction(()=>window.ricochetEssai || document.querySelector("#attente a:not([hidden])"), null, {timeout:180000});
    attendu(await page.evaluate(()=>!!window.ricochetEssai), "le monde ne s'ouvre pas : "+await page.locator("#attente p").textContent());
    attendu((await page.title()).startsWith(noms[langue==="en" ? 1 : 0]), "le titre de la page est faux");
    attendu(await page.evaluate(()=>document.documentElement.lang)===langue, "la langue de la page est fausse");
    const ouverture=(Date.now()-debut)/1000;
    await page.exposeFunction("ricochetPhoto", async nom=>{ if(dossier) await page.screenshot({path:join(dossier, nom+".jpg"), type:"jpeg", quality:82, timeout:90000}); });
    await page.exposeFunction("ricochetNote", l=>{ if(choix.tout) console.log("  "+l); });
    // Le temps avance à la main : la partie est la même sur une machine lente et sur une rapide.
    await page.evaluate(lire("page.js"));
    await page.evaluate("(()=>{"+lire("partie.js").replace("export ", "")+"\nwindow.ricochetPartie=partie;})()");
    await page.evaluate(()=>window.ricochetHote.photo("01-ouverture"));
    const r=choix.court ? null : await page.evaluate(t=>window.ricochetPartie(window.ricochetEssai.m, t, window.ricochetHote), lire("parties/"+id+".txt"));
    // La page elle-même, avec de vraies touches : descendre, marcher, mettre en pause, reprendre, remonter.
    await page.evaluate(()=>window.ricochetEssai.figer(false));
    const pied=()=>page.evaluate(()=>!!window.ricochetEssai.m._aPied());
    await page.locator("#vue").focus(); await page.keyboard.press("Enter"); attendu(await pied(), "Entrée ne descend pas");
    await page.evaluate(()=>{ const e=window.ricochetEssai; e.figer(true); for(let i=0;i<200;i++) e.passer(1/60); });
    const ou=()=>page.evaluate(()=>{ const m=window.ricochetEssai.m, p=m._position()/8; return [...m.HEAPF64.slice(p, p+3)]; }), avant=await ou();
    await page.keyboard.down("KeyW"); await page.evaluate(()=>{ for(let i=0;i<60;i++) window.ricochetEssai.passer(1/60); }); await page.keyboard.up("KeyW");
    const apres=await ou(); attendu(Math.hypot(apres[0]-avant[0], apres[1]-avant[1])>.1, "la marche ne bouge pas");
    await page.evaluate(()=>window.ricochetHote.photo("80-a-pied"));
    await page.evaluate(()=>window.ricochetEssai.figer(false));
    await page.keyboard.press("Escape");
    await page.waitForFunction(()=>window.ricochetEntrees.ouvert, null, {timeout:20000});
    if(dossier) await page.screenshot({path:join(dossier, "81-pause.jpg"), type:"jpeg", quality:82, timeout:90000});
    const absents=await page.evaluate(()=>[...window.ricochetLangue.absents]); attendu(!absents.length, "mots sans anglais : "+absents.join(", "));
    await page.keyboard.press("Enter"); await page.waitForFunction(()=>!window.ricochetEntrees.ouvert, null, {timeout:20000});
    await page.keyboard.press("Backspace"); attendu(!await pied(), "Retour arrière ne remonte pas");
    // Le son s'ouvre, des bruits partent, puis il se coupe. Les haut-parleurs restent muets.
    await page.keyboard.press("KeyM");
    await page.waitForFunction(()=>{ const e=window.ricochetEssai.sons?.etat; return e?.pret && e.contexte==="running"; }, null, {timeout:180000}).catch(()=>{ throw Error("le son ne s'ouvre pas"); });
    // Un monde peut se taire tant qu'on ne touche à rien : on joue jusqu'au premier bruit.
    const bruits=()=>page.evaluate(()=>window.ricochetEssai.sons.etat.journal.length);
    for(let i=0;i<20 && !await bruits();i++) await page.evaluate(()=>{ const e=window.ricochetEssai, n=e.m._nombreReperes(), r=e.m.HEAPF32.slice(e.m._reperes()/4); window.ricochetHote.clic(...n ? [r[5*n-5], r[5*n-4]] : [.5, .5]); for(let k=0;k<60;k++) e.passer(1/60); e.textes(0); });
    attendu(await bruits(), "aucun bruit ne part");
    await page.keyboard.press("KeyM");
    await page.waitForFunction(()=>window.ricochetEssai.sons.etat.contexte==="suspended", null, {timeout:60000}).catch(()=>{ throw Error("le son ne se coupe pas"); });
    const {cadence, niveau}=await page.evaluate(()=>new Promise(f=>{ const t=[]; const suite=x=>{ t.push(x); if(x-t[0]<3000) requestAnimationFrame(suite); else f({cadence:1000*(t.length-1)/(x-t[0]), niveau:window.ricochetEssai.niveau.rang ?? null}); }; requestAnimationFrame(suite); }));
    attendu(!plaintes.length, "la page se plaint : "+plaintes.slice(0, 4).join(" | ")); attendu(!dehors.length, "demande au dehors : "+dehors[0]);
    console.log(`${id} : ouvert en ${ouverture.toFixed(1)} s, ${r ? `partie jouée en ${r.etapes} gestes` : "sans la partie"}, ${cadence.toFixed(0)} images par seconde${niveau===null ? "" : ", finesse "+niveau}.${r ? ` ${r.titre} · ${r.phrase}` : ""}`);
  } catch(e) {
    refuses++; console.error(`${id} : ${e.message}${plaintes.length ? "\n  "+plaintes.slice(0, 6).join("\n  ") : ""}`);
    if(dossier) await page.screenshot({path:join(dossier, "99-arret.jpg"), type:"jpeg", timeout:60000}).catch(()=>{});
  }
  await contexte.close();
}
console.log(`Durée du banc : ${Math.round((Date.now()-depart)/1000)} s.`);
await navigateur.close(); serveur.close();
process.exitCode=refuses ? 1 : 0;
