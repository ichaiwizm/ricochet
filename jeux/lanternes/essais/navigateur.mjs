#!/usr/bin/env node
// Jouer une descente entière dans un vrai Chrome, sans fenêtre et sans bruit.
// node essais/navigateur.mjs [--images=dossier] [--chrome=chemin] [--langue=en] [--largeur=1280] [--hauteur=800] [--lent] [--mains] [--jour=2027-01-02]
// Demande Node 22 et playwright-core. --lent avance image par image, pour une machine sans carte graphique.
// --jour joue la piste de ce jour-là au lieu du grand parcours.
// --mains joue toute la descente avec les touches du clavier et le retard d’une main, sans pilote.
import {mkdirSync, readFileSync} from "node:fs"; import {once} from "node:events"; import {createRequire} from "node:module"; import {join} from "node:path"; import {servir} from "../jouer.mjs";
const choix=Object.fromEntries(process.argv.slice(2).map(a=>{ const [n, ...v]=a.replace(/^--/, "").split("="); return [n, v.join("=") || true]; })), {chromium}=createRequire(process.env.PLAYWRIGHT ?? import.meta.url)("playwright-core");
const serveur=servir(); await once(serveur, "listening"); const base="http://127.0.0.1:"+serveur.address().port, attendu=(vrai, quoi)=>{ if(!vrai) throw Error(quoi); }, depart=Date.now(), en=choix.langue==="en";
const navigateur=await chromium.launch({headless:true, ...choix.chrome ? {executablePath:choix.chrome} : {channel:"chrome"}, args:["--mute-audio", "--ignore-gpu-blocklist", ...process.platform==="linux" || choix.lent ? ["--use-angle=swiftshader", "--enable-unsafe-swiftshader"] : []]});
const page=await (await navigateur.newContext({viewport:{width:Number(choix.largeur ?? 1280), height:Number(choix.hauteur ?? 800)}, locale:en ? "en-US" : "fr-FR", serviceWorkers:"block"})).newPage(), plaintes=[], dehors=[];
page.on("pageerror", e=>plaintes.push(e.message)); page.on("console", c=>{ if(c.type()==="error" || c.type()==="warning" && !/GPU stall|swiftshader|GroupMarker/i.test(c.text())) plaintes.push(c.text()); });
await page.route("**", r=>{ const u=r.request().url(); if(u.startsWith(base) || /^(data|blob):/.test(u)) return r.continue(); dehors.push(u); return r.abort(); });
if(choix.images) mkdirSync(choix.images, {recursive:true});
await page.exposeFunction("ricochetPhoto", n=>page.screenshot({path:join(choix.images, n+".jpg"), type:"jpeg", quality:86, timeout:120000}));
const s=()=>page.evaluate(()=>({etat:ricochetEssai.etat, x:ricochetEssai.s.x, z:ricochetEssai.s.z, temps:ricochetEssai.s.temps, carre:ricochetEssai.s.carre}));
try {
  await page.goto(base+"/?essai"+(choix.jour ? "&jour="+choix.jour : "")); await page.waitForFunction(()=>document.body.classList.contains("pret"), null, {timeout:90000}); const ouverture=(Date.now()-depart)/1000;
  await page.evaluate(lent=>{ ricochetEssai.avecSon=true; if(lent) { ricochetEssai.manuel=true; ricochetEssai.finesse(.5); } }, !!choix.lent); const avancer=t=>choix.lent ? page.evaluate(t=>{ const r=ricochetEssai.rendu, d=r.render; r.render=()=>{}; ricochetEssai.passer(t); r.render=d; }, t) : page.waitForTimeout(t*1000);
  // Partir au clic : le bouton est au bord, la souris attend d'être repassée par le milieu. Le mot du son dit vrai.
  const L=Number(choix.largeur ?? 1280), H=Number(choix.hauteur ?? 800), b=await page.locator("#partir").boundingBox(), bx=b.x+b.width/2, by=b.y+b.height/2;
  await page.mouse.click(bx, by); await page.mouse.move(bx-6, by); await avancer(.7); let m=await s(); attendu(m.etat==="jeu", "le bouton ne lance pas la descente"); attendu(Math.abs(m.carre)<.05, "un clic sur le bouton fait braquer"); attendu(await page.locator("#son").textContent()===(en ? "Sound on" : "Son actif"), "le bouton du son ne dit pas que le son joue");
  await page.mouse.move(L*.5, H*.5); await page.mouse.move(L*.72, H*.5); await avancer(.6); m=await s(); attendu(m.carre>.3, "la souris ne tourne pas après le milieu");
  // Les vraies touches : partir, tourner des deux côtés, sauter, se mettre en pause, repartir du haut.
  for(const [touche, sens] of [["ArrowRight", 1], ["KeyA", -1]]) { await page.keyboard.down(touche); await avancer(.8); const a=await s(); attendu(a.etat==="jeu", "la partie ne part pas"); attendu(Math.sign(a.carre)===sens, touche+" tourne du mauvais côté"); await page.keyboard.up(touche); await avancer(.3); }
  await page.keyboard.down("Space"); await avancer(.4); await page.keyboard.up("Space"); await avancer(.15); attendu(await page.evaluate(()=>!ricochetEssai.s.sol), "Espace ne saute pas");
  const enMarche=t=>page.waitForFunction(()=>ricochetEssai.son?.contexte.state==="running", null, {timeout:t}).then(()=>true, ()=>false);
  // Une machine sans sortie audio n'ouvre jamais le son. La sortie silencieuse de Chrome fait tout de même avancer le calcul.
  if(!await enMarche(20000)) {
    const etat=await page.evaluate(async()=>{ const c=ricochetEssai.son?.contexte; if(!c) return "pas de contexte"; const avant=c.state, n=(await navigator.mediaDevices?.enumerateDevices?.() ?? []).filter(d=>d.kind==="audiooutput").length; await Promise.race([c.setSinkId?.({type:"none"}), new Promise(f=>setTimeout(f, 10000))]).catch(()=>{}); c.resume(); return `contexte ${avant}, sorties vues par Chrome ${n}`; });
    console.log(`Aucune sortie audio ne répond : ${etat}. Le son est contrôlé sur la sortie silencieuse.`); attendu(await enMarche(20000), "le son ne s’ouvre pas, même sur la sortie silencieuse");
  }
  await page.keyboard.press("Escape"); attendu(await page.evaluate(()=>ricochetEntrees.ouvert), "Échap n’ouvre pas la pause"); const a=await s(); await page.waitForTimeout(500); attendu((await s()).temps===a.temps, "le temps court pendant la pause");
  const lignes=await page.evaluate(()=>[...document.getElementById("ricochet-pause").shadowRoot.querySelectorAll("dl div")].map(x=>x.innerText.replace(/\s*\n\s*/g, " : "))); attendu(lignes.length>=7, "commandes absentes de la pause"); if(choix.images) await page.screenshot({path:join(choix.images, "95-pause.jpg"), type:"jpeg", quality:86, timeout:120000});
  await page.keyboard.press("Enter"); attendu(await page.evaluate(()=>!ricochetEntrees.ouvert), "Entrée ne reprend pas"); await page.keyboard.press("KeyR"); await avancer(.1); attendu((await s()).temps<1, "R ne remonte pas en haut");
  await page.keyboard.press("KeyM"); await page.waitForFunction(()=>ricochetEssai.son.contexte.state==="suspended", null, {timeout:60000});
  let r; if(choix.lent) { await page.evaluate(()=>ricochetEssai.piloter(.7)); for(let t=0;t<90 && (await s()).etat!=="fin";t+=5) await avancer(5); attendu((await s()).etat==="fin", "la descente ne finit pas"); await avancer(4); r=await page.evaluate(()=>({temps:ricochetEssai.s.temps, passees:ricochetEssai.s.passees, titre:document.getElementById("fin-titre").textContent, medaille:document.getElementById("fin-medaille-mot").textContent})); await page.evaluate(()=>{ ricochetEssai.manuel=false; }); if(choix.images) await page.screenshot({path:join(choix.images, "90-arrivee.jpg"), type:"jpeg", quality:86, timeout:120000}); }
  else if(choix.mains) {
    const tenues=new Set(), tenir=async voulues=>{ for(const t of [...tenues]) if(!voulues.includes(t)) { tenues.delete(t); await page.keyboard.up(t); } for(const t of voulues) if(!tenues.has(t)) { tenues.add(t); await page.keyboard.down(t); } };
    const file=[], limite=Date.now()+150000; let cap=0, vire=0, t0=Date.now(); await page.keyboard.press("Enter");
    for(;;) {
      const o=await page.evaluate(()=>({etat:ricochetEssai.etat, cap:ricochetEssai.s.cap, c:ricochetEssai.conseil()})), t=Date.now(), dt=Math.max(.02, (t-t0)/1000); t0=t; if(o.etat==="fin") break; attendu(t<limite, "la descente au clavier ne finit pas");
      vire+=((o.cap-cap)/dt-vire)*.5; cap=o.cap; const w=o.c.tourner-vire*.55; file.push([t+150, Math.abs(w)>.22 ? [w>0 ? "KeyD" : "KeyA"] : o.c.frein ? ["KeyS"] : ["KeyW"]]); let voulues; while(file[0]?.[0]<=t) voulues=file.shift()[1]; if(voulues) await tenir(voulues); await page.waitForTimeout(70);
    }
    await tenir([]); await page.waitForTimeout(3500); if(choix.images) await page.screenshot({path:join(choix.images, "90-arrivee.jpg"), type:"jpeg", quality:86, timeout:120000});
    r=await page.evaluate(()=>({mains:true, temps:+ricochetEssai.s.temps.toFixed(2), passees:ricochetEssai.s.passees, ratees:ricochetEssai.s.ratees, titre:document.getElementById("fin-titre").textContent, medaille:document.getElementById("fin-medaille-mot").textContent}));
  }
  else { await page.reload(); await page.waitForFunction(()=>document.body.classList.contains("pret")); await page.evaluate(readFileSync(new URL("page.js", import.meta.url), "utf8")); r=await page.evaluate(x=>ricochetDescente({images:x}), !!choix.images); }
  await page.click("#rejouer"); await page.waitForFunction(()=>ricochetEssai.etat==="jeu", null, {timeout:60000});
  const absents=await page.evaluate(()=>[...ricochetLangue.absents]); attendu(!absents.length, "mots sans anglais : "+absents.join(", ")); attendu(!plaintes.length, "la page se plaint : "+plaintes.slice(0, 4).join(" | ")); attendu(!dehors.length, "demande au dehors : "+dehors[0]); attendu(choix.mains || r.passees===await page.evaluate(()=>document.getElementById("rangs").children.length), "portes manquées par le pilote");
  console.log(`Ouvert en ${ouverture.toFixed(1)} s. ${JSON.stringify(r)}\n${lignes.join("\n")}`);
} catch(e) { process.exitCode=1; console.log(e.message, plaintes.slice(0, 4).join(" | ")); }
console.log(`Durée du banc : ${Math.round((Date.now()-depart)/1000)} s.`); await navigateur.close(); serveur.close();
