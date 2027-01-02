// Jouer la Maison des marées du début à la fin dans un vrai navigateur, sans écran et sans son.
// node maison.mjs <navigateur> <site assemblé> <dépôt> [fr|en] [dossier des images]
// Chaque pas, regard, geste et page passe par une vraie touche ou par la souris. Le moteur est seulement lu, pour savoir où l’on est.
// Le journal ne contient que des phrases fixes et des mesures. Seul un fichier du site absent est nommé. Aucune adresse. DETAIL=1 montre l’erreur entière ; LENT=1 passe le rendu au processeur.
import {chromium} from "playwright-core";
import {createServer} from "node:http";
import {readFile, mkdir} from "node:fs/promises";
import {extname, join, resolve, sep} from "node:path";
import assert from "node:assert/strict";
const [navigateur, site, depot, langue="fr", images="prises-maison"]=process.argv.slice(2);
if(!["fr","en"].includes(langue)) throw Error("Choisir fr ou en.");
const types={".html":"text/html; charset=utf-8",".js":"text/javascript",".mjs":"text/javascript",".css":"text/css",".json":"application/json",".wasm":"application/wasm",".jpg":"image/jpeg",".png":"image/png",".webp":"image/webp",".flac":"audio/flac",".wav":"audio/wav",".txt":"text/plain; charset=utf-8"};
const racine=resolve(site), dire=x=>console.log(x);
const s=createServer(async(q, r)=>{
  const u=decodeURIComponent(new URL(q.url, "http://x").pathname);
  if(!u.startsWith("/ricochet/")) { r.writeHead(404).end(); return; }
  const f=resolve(join(racine, u.endsWith("/") ? u.slice(9)+"index.html" : u.slice(9)));
  if(!f.startsWith(racine+sep)) { r.writeHead(404).end(); return; }
  try { const b=await readFile(f); r.writeHead(200, {"Content-Type":types[extname(f)]??"application/octet-stream", "Content-Length":b.length}).end(b); } catch { r.writeHead(404).end(); }
}).listen(0, "127.0.0.1");
await new Promise(r=>s.once("listening", r));
const origine="http://127.0.0.1:"+s.address().port, L=320, H=200;  // petite fenêtre pour jouer même sans puce graphique, agrandie pour les images
const reste=a=>a-2*Math.PI*Math.round(a/(2*Math.PI));
class Refus extends Error {}
let n, code=0, etape="lancement du navigateur", debut=Date.now();
try {
  const histoire=await readFile(new URL("maison.txt", import.meta.url), "utf8");
  await mkdir(images, {recursive:true});
  n=await chromium.launch({executablePath:navigateur, headless:true, args:["--mute-audio","--no-first-run","--disable-background-networking","--ignore-gpu-blocklist","--enable-unsafe-swiftshader",...process.env.LENT ? ["--use-angle=swiftshader"] : []]});
  const p=await n.newPage({viewport:{width:L, height:H}, locale:langue==="fr" ? "fr-FR" : "en-US", serviceWorkers:"block"});
  p.setDefaultTimeout(180000);
  await p.route("**/*", x=>{ const u=new URL(x.request().url()); return u.origin===origine || ["data:","blob:"].includes(u.protocol) ? x.continue() : x.abort(); });
  const erreurs=[]; p.on("pageerror", e=>erreurs.push(e.name)); p.on("console", m=>{ if(m.type()==="error" && !/^Failed to load resource/.test(m.text())) erreurs.push("console"); });
  p.on("response", r=>{ if(r.status()>=400) erreurs.push(r.status()+" "+new URL(r.url()).pathname); }); p.on("requestfailed", r=>{ if(!/ERR_ABORTED/.test(r.failure()?.errorText)) erreurs.push("demande refusée"); });
  const deux=()=>p.evaluate(async()=>{ for(let i=0;i<2;i++) await new Promise(requestAnimationFrame); });
  const photo=async x=>{ await p.setViewportSize({width:960, height:600}); if(x!=="menu") await deux(); else await p.waitForTimeout(800); await p.screenshot({path:join(images, langue+"-"+x+".png"), timeout:180000}); if(x!=="menu") { await p.setViewportSize({width:L, height:H}); await deux(); } };

  etape="galerie";
  await p.goto(origine+"/ricochet/?lang="+langue);
  const lien=await p.evaluate(()=>[...document.querySelectorAll("a[href]")].map(a=>new URL(a.href)).filter(u=>u.origin===location.origin).map(u=>u.pathname.replace("/ricochet/", "")+u.search).find(h=>/^village\/(visite|marees)\.html\?(.*&)?lieu=marees(&|$)/.test(h)) ?? null);
  if(lien) dire("Galerie ouverte, la carte mène à la Maison."); else if(process.env.SANS_CARTE) dire("Galerie ouverte. Carte de la Maison absente, essai demandé sans elle."); else throw new Refus("la carte de la Maison manque dans la galerie");

  etape="ouverture";
  await p.goto(origine+"/ricochet/"+(lien ?? "village/visite.html?lieu=marees")+"&essai&qualite=6&lang="+langue);
  await p.waitForFunction(()=>window.ricochetEssai || document.querySelector("#attente a:not([hidden])"), null, {polling:300});
  if(!await p.evaluate(()=>!!window.ricochetEssai)) throw new Refus("la page a refusé de s’ouvrir");
  const titre=await p.title(); if(!(langue==="fr" ? /marées/i : /tide/i).test(titre)) throw new Refus("le titre n’est pas dans la bonne langue");
  dire("Jeu ouvert en "+(langue==="fr" ? "français" : "anglais")+". Dessin : "+(await p.evaluate(()=>{ const g=document.createElement("canvas").getContext("webgl2"), x=g.getExtension("WEBGL_debug_renderer_info"); return /swiftshader|llvmpipe|basic render/i.test(g.getParameter(x ? x.UNMASKED_RENDERER_WEBGL : g.RENDERER)); }) ? "calculé sans puce graphique" : "avec accélération")+".");

  // Lire après l’image suivante : les touches viennent d’être prises en compte.
  const voir=(k=1)=>p.evaluate(async k=>{ while(k-->0) await new Promise(requestAnimationFrame); const m=ricochetEssai.m, t=q=>m.UTF8ToString(q), [x,y,z,cap,site,part]=m.HEAPF64.subarray(m._position()/8, m._position()/8+6), g=document.querySelector("#geste"), l=document.querySelector("#livre");
    return {x,y,z,cap,site,part, heure:performance.now(), pied:!!m._aPied(), verbe:t(m._verbe()), page:m._page(), dit:document.querySelector("#dit").hidden ? "" : document.querySelector("#dit").textContent, bouton:g.hidden ? "" : g.lastElementChild.textContent, livre:l.hidden ? "" : l.querySelector("p").textContent}; }, k);
  const attendre=async(quoi, limite, erreur)=>{ const t=Date.now(); for(;;) { const v=await voir(); if(quoi(v)) return v; if(Date.now()-t>limite) throw new Refus(erreur); } };
  const gestes={touches:0, regards:0}; const bas=new Set;
  const tenir=async l=>{ for(const c of [...bas]) if(!l.includes(c)) { await p.keyboard.up(c); bas.delete(c); } for(const c of l) if(!bas.has(c)) { await p.keyboard.down(c); bas.add(c); gestes.touches++; } };
  const presser=async c=>{ gestes.touches++; await p.keyboard.press(c); };
  // Regarder en faisant glisser la souris dans l’image.
  async function regarder(but, precision=.016) {
    for(let k=0;k<30;k++) {
      let v=await voir(k ? 2 : 1); for(let i=0, u;i<40;i++) { u=await voir(); const pose=Math.hypot(reste(u.cap-v.cap), u.site-v.site)<.0008; v=u; if(pose) break; }  // la vue glisse encore quelques images après la main
      const [cap, site]=but(v), a=reste(v.cap-cap), b=v.site-site;
      if(process.env.DETAIL>1) console.log('  regard', k, a.toFixed(4), b.toFixed(4)); if(Math.hypot(a, b)<precision) return;
      let dx=a/2.4*H, dy=b/2.4*H; const r=Math.min(1, 260/Math.hypot(dx, dy)); dx*=r; dy*=r;
      // Commencer là où rien ne couvre l’image : une indication affichée prendrait la main à sa place.
      const [x, y]=await p.evaluate(([dx, dy, L, H])=>{ for(const fy of [.5,.35,.65,.25,.75,.15,.85]) for(const fx of [.5,.3,.7,.15,.85]) { const x=Math.min(L-12, Math.max(12, L*fx-dx/2)), y=Math.min(H-3, Math.max(3, H*fy-dy/2)); if(x+dx>1 && x+dx<L-1 && document.elementFromPoint(x, y)?.tagName==="CANVAS") return [x, y]; } return [L/2-dx/2, H/2-dy/2]; }, [dx, dy, L, H]); await p.mouse.move(x, y); await p.mouse.down(); if(Math.hypot(dx, dy)<8) { await p.mouse.move(x+9, y); await deux(); } await p.mouse.move(x+dx, y+dy); await p.mouse.up(); gestes.regards++;  // en deçà de quatre points, la page attend encore un clic ; une image entre les deux, sinon le navigateur les fond en un seul
    }
    throw new Refus("le regard ne se pose pas");
  }
  async function aller(x, y) {
    const t0=Date.now(); let v=await voir(), avant=v;
    const d=()=>Math.hypot(x-v.x, y-v.y), cap=()=>Math.atan2(y-v.y, x-v.x);
    let tours=0; while(d()>Math.min(.4, .17+.03*tours)) {  // quand une image couvre plus que l’écart, viser plus juste ne sert à rien
      if(Date.now()-t0>240000) throw new Refus("repère jamais rejoint");
      if(Math.abs(reste(v.cap-cap()))>.06) { if(Math.abs(reste(v.cap-cap()))>1.6) tours++; await tenir([]); await regarder(()=>[cap(), -.1], .03); v=await voir(); }
      await tenir(["KeyW"]); avant=v; v=await voir(); const fait=Math.hypot(v.x-avant.x, v.y-avant.y);
      // Lâcher avant le repère : une image de marche suit encore la touche.
      if(d()<.12+fait*1.6) { await tenir([]); v=await voir(3); }
      else if(Math.abs(reste(v.cap-cap()))>.25) { await tenir([]); v=await voir(2); }
    }
    await tenir([]); await voir(3);
  }

  etape="partie"; await attendre(v=>v.pied && v.part>.999, 120000, "l’arrivée ne finit pas");
  let numero=0, lus=new Set;
  for(const ligne of histoire.split(/\r?\n/)) {
    numero++; const [op, ...suite]=ligne.trim().split(/\s+/), q=suite.map(Number), dit=suite.join(" ");
    if(!op || op[0]==="#" || op==="taille" || op==="descendre") continue;
    etape="partie, ligne "+numero; if(process.env.DETAIL) { const v=await voir(); console.log(Math.round((Date.now()-debut)/1000)+" s", v.x.toFixed(2), v.y.toFixed(2), ligne); }
    if(op==="aller") await aller(q[0], q[1]);
    else if(op==="viser") await regarder(v=>[Math.atan2(q[1]-v.y, q[0]-v.x), Math.atan2(q[2]-v.z, Math.hypot(q[0]-v.x, q[1]-v.y))]);
    else if(op==="verbe") { const v=await attendre(v=>v.verbe.includes(dit) && v.bouton, 20000, "le geste attendu n’est pas proposé"); if(langue==="en" && v.bouton===v.verbe) throw new Refus("un geste reste en français"); }
    else if(op==="agir") { const v=await voir(); await presser("KeyE"); await attendre(u=>u.verbe!==v.verbe || u.page || u.dit!==v.dit, 20000, "le geste ne fait rien"); }
    else if(op==="page") { lus.add((await voir()).livre); await presser("ArrowRight"); await voir(2); }
    else if(op==="retour") { const v=await voir(); if(v.page) { lus.add(v.livre); await presser("Backspace"); } await attendre(u=>!u.page, 20000, "le cahier ne se referme pas"); }
    else if(op==="pause") await p.waitForTimeout(q[0]*1000);
    else if(op==="photo") await photo(dit);
    else throw new Refus("commande inconnue");
  }
  etape="fin";
  const fin=await p.evaluate(()=>ricochetEssai.m.UTF8ToString(ricochetEssai.m._dit()));
  dire("Histoire jouée : "+gestes.touches+" touches, "+gestes.regards+" regards, "+[...lus].filter(Boolean).length+" pages lues, "+Math.round((Date.now()-debut)/1000)+" s.");
  if(process.env.DETAIL) dire("Dernière phrase : "+fin);
  const attendue=process.env.FIN ?? "Je rentre avec la marée"; if(!fin.includes(attendue)) throw new Refus("la phrase de fin n’est pas venue");
  dire("Partie gagnée : tout est à sa place et l’on est assis près du chat.");

  etape="sortie";
  await presser("Escape"); await photo("menu");
  await p.getByText(langue==="fr" ? "Retour à la galerie" : "Back to games").click();
  await p.waitForURL(u=>u.pathname==="/ricochet/");
  dire("Échap, puis retour à la galerie.");
  etape="erreurs de la page"; if(erreurs.length) throw new Refus(erreurs.length+" erreurs dans la page, "+erreurs.slice(0,8).join(", "));
  dire("Aucune erreur dans la page.");
} catch(e) { code=1; console.error("Arrêt pendant : "+etape+". "+(e instanceof Refus ? e.message : e?.name ?? "Erreur")+"."); if(process.env.DETAIL) console.error(e); }
await n?.close(); s.close(); process.exit(code);
