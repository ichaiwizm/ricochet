#!/usr/bin/env node
// Jouer les parties dans un vrai navigateur, sans fenêtre et sans son.
// node essais/navigateur.mjs [monde…] [--images=dossier] [--chrome=chemin] [--moteur=webkit] [--largeur=1280] [--hauteur=800] [--langue=en] [--qualite=2] [--court] [--tactile] [--lent] [--sans-sortie]
// --lent passe le rendu au processeur, pour une machine sans carte graphique. --sans-sortie imite une machine sans périphérique audio.
// Demande Node 22 et playwright-core. Le Chrome de la machine suffit, rien ne se télécharge.
import {mkdirSync, readFileSync} from "node:fs";
import {execFileSync} from "node:child_process";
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
let refuses=0, sansSortie=false;
// L'état audio de la machine, demandé une seule fois et seulement quand le son ne démarre pas.
const machine=()=>{
  if(process.platform!=="win32") return process.platform;
  const lire=(nom, commande)=>{ try { return nom+" "+(execFileSync("powershell.exe", ["-NoProfile", "-NonInteractive", "-Command", commande], {encoding:"utf8", timeout:20000, stdio:["ignore", "pipe", "ignore"]}).trim().replace(/\s*\r?\n\s*/g, ", ") || "aucun"); } catch { return nom+" illisible"; } };
  return [lire("services", "Get-Service Audiosrv,AudioEndpointBuilder | ForEach-Object { $_.Name + '=' + $_.Status }"), lire("périphériques", "Get-CimInstance Win32_SoundDevice | ForEach-Object { $_.Name + '=' + $_.Status }"), lire("sorties", "Get-PnpDevice -Class AudioEndpoint -ErrorAction SilentlyContinue | ForEach-Object { $_.FriendlyName + '=' + $_.Status }")].join(" ; ");
};
for(const {id, noms} of mondes.filter(m=>!choisis.length || choisis.includes(m.id))) {
  const contexte=await navigateur.newContext({viewport:{width:Number(choix.largeur ?? 1280), height:Number(choix.hauteur ?? 800)}, ...choix.tactile ? {hasTouch:true, isMobile:true, deviceScaleFactor:2} : {}, locale:langue==="en" ? "en-US" : "fr-FR", serviceWorkers:"block"});
  // Le banc garde les contextes audio de la page, pour lire leur état et changer leur sortie.
  await contexte.addInitScript(sansSortie=>{
    const liste=window.ricochetAudio=[], fautes=window.ricochetAudioFautes=[];
    for(const n of ["AudioContext", "webkitAudioContext"]) if(window[n]) window[n]=class extends window[n] {
      constructor(...a) { super(...a); liste.push(this); this.addEventListener("error", e=>fautes.push(e.message || e.type)); if(sansSortie) { super.suspend(); this.absente=true; } }
      resume() { return this.absente ? new Promise(()=>{}) : super.resume(); }
      setSinkId(s) { this.absente=false; return super.setSinkId(s); }
    };
  }, !!choix["sans-sortie"]);
  const page=await contexte.newPage(), plaintes=[], dehors=[];
  page.on("pageerror", e=>plaintes.push(e.message));
  page.on("console", c=>{ if(c.type()==="error" || c.type()==="warning" && !/GPU stall|swiftshader|GroupMarker/i.test(c.text())) plaintes.push(c.text()); });
  await page.route("**", r=>{ const u=r.request().url(); if(u.startsWith(base) || /^(data|blob):/.test(u)) return r.continue(); dehors.push(u); return r.abort(); });
  const dossier=choix.images && join(choix.images, id);
  if(dossier) mkdirSync(dossier, {recursive:true});
  const debut=Date.now(); let jouee="partie non finie";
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
    if(r) jouee=`partie jouée en ${r.etapes} gestes, ${r.titre}`;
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
    // L'indication du haut et la pause nomment les mêmes touches, même après un changement de clavier.
    for(const l of ["ZQSD", "WASD"]) {
      const [avis, menu]=await page.evaluate(x=>{ window.ricochetEntrees.profil(x); return [document.getElementById("avis").textContent, document.getElementById("ricochet-pause").shadowRoot.textContent]; }, l), mots=[...l].join(" ");
      attendu(avis.includes(mots) && menu.includes(mots), `l'indication et la pause ne nomment pas ${mots} : ${avis}`);
    }
    const absents=await page.evaluate(()=>[...window.ricochetLangue.absents]); attendu(!absents.length, "mots sans anglais : "+absents.join(", "));
    await page.keyboard.press("Enter"); await page.waitForFunction(()=>!window.ricochetEntrees.ouvert, null, {timeout:20000});
    await page.keyboard.press("Backspace"); attendu(!await pied(), "Retour arrière ne remonte pas");
    // La pause ne revient pas toute seule : une annonce tardive du pointeur la rouvrait, et la touche du son se perdait.
    await page.waitForTimeout(1500); attendu(!await page.evaluate(()=>window.ricochetEntrees.ouvert), "la pause se rouvre toute seule après Reprendre");
    // Le son s'ouvre, des bruits partent, puis il se coupe. Les haut-parleurs restent muets.
    await page.keyboard.press("KeyM");
    const etatSon=()=>page.evaluate(async()=>{ const e=window.ricochetEssai.sons?.etat, c=window.ricochetAudio.at(-1); return `${window.ricochetEntrees.ouvert ? "en pause" : "en jeu"}, sons ${e?.pret ? "prêts" : "pas prêts"}, contexte ${c?.state ?? "absent"}, horloge ${c?.currentTime.toFixed(2)}, erreurs ${window.ricochetAudioFautes.join(" / ") || "aucune"}, sorties vues par Chrome ${await navigator.mediaDevices?.enumerateDevices().then(l=>l.filter(x=>x.kind==="audiooutput").length, e=>e.message)}`; });
    await page.waitForFunction(()=>window.ricochetEssai.sons?.etat.pret, null, {timeout:60000}).catch(async()=>{ throw Error("les sons ne se chargent pas : "+await etatSon()); });
    const enMarche=timeout=>page.waitForFunction(()=>window.ricochetEssai.sons.etat.contexte==="running", null, {timeout}).then(()=>true, ()=>false);
    let muette=false;
    if(!sansSortie && !await enMarche(20000)) { sansSortie=true; console.log(`Aucune sortie audio ne répond. ${await etatSon()}. Machine : ${machine()}. Le son est contrôlé sur la sortie silencieuse de Chrome.`); }
    if(sansSortie) {
      // Sans périphérique, l'horloge du son reste arrêtée. La sortie silencieuse la fait avancer et tout le calcul se fait.
      muette=true; const faute=await page.evaluate(async()=>{ const c=window.ricochetAudio.at(-1); if(!c.setSinkId) return "sortie silencieuse inconnue"; try { await Promise.race([c.setSinkId({type:"none"}), new Promise((_, n)=>setTimeout(()=>n(Error("sortie silencieuse sans réponse")), 15000))]); c.resume(); return ""; } catch(e) { return e.message; } });
      if(faute || !await enMarche(20000)) throw Error("le son ne s'ouvre pas, même sur la sortie silencieuse : "+faute+" "+await etatSon());
    }
    // Un monde peut se taire tant qu'on ne touche à rien : on joue jusqu'au premier bruit.
    const bruits=()=>page.evaluate(()=>window.ricochetEssai.sons.etat.journal.length);
    for(let i=0;i<20 && !await bruits();i++) await page.evaluate(()=>{ const e=window.ricochetEssai, n=e.m._nombreReperes(), r=e.m.HEAPF32.slice(e.m._reperes()/4); window.ricochetHote.clic(...n ? [r[5*n-5], r[5*n-4]] : [.5, .5]); for(let k=0;k<60;k++) e.passer(1/60); e.textes(0); });
    attendu(await bruits(), "aucun bruit ne part");
    await page.keyboard.press("KeyM");
    await page.waitForFunction(()=>window.ricochetEssai.sons.etat.contexte==="suspended", null, {timeout:60000}).catch(()=>{ throw Error("le son ne se coupe pas"); });
    const {cadence, niveau}=await page.evaluate(()=>new Promise(f=>{ const t=[]; const suite=x=>{ t.push(x); if(x-t[0]<3000) requestAnimationFrame(suite); else f({cadence:1000*(t.length-1)/(x-t[0]), niveau:window.ricochetEssai.niveau.rang ?? null}); }; requestAnimationFrame(suite); }));
    attendu(!plaintes.length, "la page se plaint : "+plaintes.slice(0, 4).join(" | ")); attendu(!dehors.length, "demande au dehors : "+dehors[0]);
    console.log(`${id} : ouvert en ${ouverture.toFixed(1)} s, ${r ? `partie jouée en ${r.etapes} gestes` : "sans la partie"}${muette ? ", son sur sortie silencieuse" : ""}, ${cadence.toFixed(0)} images par seconde${niveau===null ? "" : ", finesse "+niveau}.${r ? ` ${r.titre} · ${r.phrase}` : ""}`);
  } catch(e) {
    refuses++; console.error(`${id} : ${jouee}. ${e.message}${plaintes.length ? "\n  "+plaintes.slice(0, 6).join("\n  ") : ""}`);
    if(dossier) await page.screenshot({path:join(dossier, "99-arret.jpg"), type:"jpeg", timeout:60000}).catch(()=>{});
  }
  await contexte.close();
}
console.log(`Durée du banc : ${Math.round((Date.now()-depart)/1000)} s.`);
await navigateur.close(); serveur.close();
process.exitCode=refuses ? 1 : 0;
