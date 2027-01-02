// Jouer une promenade du début à la fin dans un vrai navigateur, sans écran et sans son.
// node partie.mjs <navigateur> <site assemblé> <dépôt> village|ruelle [dossier des images]
// Le journal ne contient que des phrases fixes et des mesures. Aucun chemin, aucune adresse.
import {chromium} from "playwright-core";
import {createServer} from "node:http";
import {readFile, mkdir} from "node:fs/promises";
import {extname, join, resolve, sep} from "node:path";
import assert from "node:assert/strict";
const [navigateur, site, depot, jeu, images="prises"]=process.argv.slice(2);
if(!["village","ruelle"].includes(jeu)) throw Error("Choisir village ou ruelle.");
const types={".html":"text/html; charset=utf-8",".js":"text/javascript",".mjs":"text/javascript",".css":"text/css",".json":"application/json",".wasm":"application/wasm",".jpg":"image/jpeg",".png":"image/png",".webp":"image/webp",".flac":"audio/flac",".wav":"audio/wav",".txt":"text/plain; charset=utf-8"};
const racine=resolve(site), essais=resolve(depot, "jeux", jeu, "essais");
const s=createServer(async(q, r)=>{
  // Le site vit sous /ricochet/, comme en ligne. Les trajets viennent du dépôt, sous /essais/.
  let u=decodeURIComponent(new URL(q.url, "http://x").pathname), base=racine;
  if(u.startsWith("/essais/")) { base=essais; u=u.slice(7); } else if(u.startsWith("/ricochet/")) u=u.slice(9); else { r.writeHead(404).end(); return; }
  const f=resolve(join(base, u.endsWith("/") ? u+"index.html" : u));
  if(!f.startsWith(base+sep)) { r.writeHead(404).end(); return; }
  try { const b=await readFile(f); r.writeHead(200, {"Content-Type":types[extname(f)]??"application/octet-stream", "Content-Length":b.length}).end(b); } catch { r.writeHead(404).end(); }
}).listen(0, "127.0.0.1");
await new Promise(r=>s.once("listening", r));
const origine="http://127.0.0.1:"+s.address().port, dire=x=>console.log(x);
let n, code=0, etape="lancement du navigateur";
try {
  await mkdir(images, {recursive:true});
  n=await chromium.launch({executablePath:navigateur, headless:!!process.env.SANS_ECRAN, ignoreDefaultArgs:["--enable-unsafe-swiftshader"], args:["--mute-audio","--no-first-run","--disable-background-networking",...(process.env.PLUS?.split(" ")??[])]});
  const p=await n.newPage({viewport:{width:960, height:600}, locale:"fr-FR", serviceWorkers:"block"});
  p.setDefaultTimeout(180000);
  await p.route("**/*", x=>{ const u=new URL(x.request().url()); return u.origin===origine || ["data:","blob:"].includes(u.protocol) ? x.continue() : x.abort(); });
  const erreurs=[]; p.on("pageerror", e=>erreurs.push(e.name));
  p.on("console", m=>{ if(m.type()==="error" || /error X\d{4}|Shader Error|CONTEXT_LOST/.test(m.text())) { erreurs.push("console"); console.log("console : "+m.text().slice(0,300)); } });
  const photo=x=>p.screenshot({path:join(images, jeu+"-"+x+".png"), timeout:180000});

  etape="galerie";
  await p.goto(origine+"/ricochet/");
  const carte=p.locator("#"+jeu);
  const href=await carte.evaluate(e=>(e.closest("a") ?? e.querySelector("a"))?.getAttribute("href"));
  assert.ok(new URL(href, p.url()).pathname==="/ricochet/"+jeu+"/visite.html", "la carte ne mène pas au jeu");
  dire("Galerie ouverte, le lien mène au jeu.");

  etape="ouverture";
  await p.goto(origine+"/ricochet/"+jeu+"/visite.html?essai&qualite="+(jeu==="village" ? 6 : 7)+(jeu==="ruelle" ? "&cote=512" : ""));
  await p.waitForFunction(()=>window.ricochetEssai || document.querySelector("#attente a:not([hidden])"), null, {polling:300});
  assert.ok(await p.evaluate(()=>!!window.ricochetEssai), "la page a refusé de s’ouvrir");
  dire("Jeu ouvert. Dessin : "+await p.evaluate(()=>/swiftshader|llvmpipe|basic render/i.test(ricochetEssai.niveau.puce) ? "calculé sans puce graphique" : "avec accélération")+". Moteur : "+await p.evaluate(()=>{ const g=document.createElement("canvas").getContext("webgl2"), d=g?.getExtension("WEBGL_debug_renderer_info"); return g ? String(g.getParameter(d ? d.UNMASKED_RENDERER_WEBGL : g.RENDERER)) : "aucun"; })+".");

  // Une vraie touche du clavier doit déplacer le joueur.
  etape="clavier";
  const place=()=>p.evaluate(j=>{ const m=ricochetEssai.m, o=j==="village" ? m._position()/8 : m._etat()/4; return Array.from((j==="village" ? m.HEAPF64 : m.HEAPF32).subarray(o, o+2)); }, jeu);
if(jeu==="village") await p.evaluate(()=>{ const m=ricochetEssai.m; for(let i=0;i<180;i++) m._avancer(1/60, 0, 0, 0); });  // finir la descente sans la dessiner
  const avant=await place();
  await p.keyboard.down("KeyW");
  await p.waitForFunction(([j, a])=>{ const m=ricochetEssai.m, o=j==="village" ? m._position()/8 : m._etat()/4, t=j==="village" ? m.HEAPF64 : m.HEAPF32; return Math.hypot(t[o]-a[0], t[o+1]-a[1])>.5; }, [jeu, avant], {polling:200});
  await p.keyboard.up("KeyW");
  await photo("marche");
  dire("La touche avancer déplace le joueur.");

  etape="partie";
  await p.exposeFunction("photographier", async n=>{ await photo(n); });
  const fin=await p.evaluate(async({jeu})=>{
    const E=ricochetEssai; E.figer(true);
    const {trajet}=await import("/essais/trajet.js");
    if(jeu==="village") {
      const texte=await (await fetch("/essais/trajets/village-marees/histoire.txt")).text();
      E.m._remonter(); for(let i=0;i<240;i++) E.m._avancer(1/60, 0, 0, 0);
      let dit="";
      await trajet(E.m, texte, {noter:l=>{ if(l.includes("Pile tiède, merci")) dit=l; }, photo:n=>n==="servi" && (E.peindre(), E.textes(0), photographier("fin"))});
      return {dit};
    }
    await trajet(E, await (await fetch("/essais/descente.txt")).text());
    E.peindre(); const o=E.m._etat()/4; return {y:E.m.HEAPF32[o+1]};
  }, {jeu});
  if(jeu==="village") assert.match(fin.dit, /Pile tiède, merci/); else assert.ok(fin.y<-21, "Sayo n’est pas au quai");
  if(jeu==="ruelle") await photo("fin");
  dire(jeu==="village" ? "Partie gagnée : la tasse est rendue au voisin." : "Promenade finie : Sayo est au bord de l’eau.");

  etape="sortie";
  await p.evaluate(()=>ricochetEssai.figer(false));
  await p.keyboard.press("Escape");
  await p.getByText("Retour à la galerie").click();
  await p.waitForURL(u=>u.pathname==="/ricochet/");
  dire("Échap, puis retour à la galerie.");
  etape="erreurs de la page";
  assert.deepEqual(erreurs, []);
  dire("Aucune erreur dans la page.");
} catch(e) { code=1; console.error("Arrêt pendant : "+etape+". "+(e?.name==="AssertionError" && /^(la |Sayo)/.test(e.message) ? e.message : e?.name ?? "Erreur")+"."); if(process.env.DETAIL) console.error(e); }
await n?.close(); s.close(); process.exit(code);
