#!/usr/bin/env node
// Joue Le marteau du premier clou à l'écran de fin, dans un site déjà assemblé, par de vrais évènements de Chrome.
//   node partie.mjs <dossier site> [--geste=pointeur|clavier] [--lang=fr|en] [--sortie=dossier] [--temps=pas|reel]
// Demande Node 22 et Chrome ou Chromium (variable CHROME pour le choisir). Rien à installer, aucun réseau, aucun son.
// « pas » : le jeu avance image par image et ne dessine que les photos, pour une machine sans carte graphique.
// « reel » : le jeu tourne à sa vitesse normale, pour une machine qui a une carte graphique.
// Code 0 : les six commandes sont faites, l'écran de fin est affiché, la pause arrête le jeu et Quitter quitte la partie.
import { spawn } from 'node:child_process';
import { createServer } from 'node:http';
import { existsSync, mkdirSync, mkdtempSync, readFileSync, rmSync, writeFileSync } from 'node:fs';
import { readFile } from 'node:fs/promises';
import { tmpdir } from 'node:os';
import { extname, join, resolve, sep } from 'node:path';

const [site, ...reste] = process.argv.slice(2), choix = Object.fromEntries(reste.map(x => x.replace(/^--/, '').split('=')));
const geste = choix.geste ?? 'pointeur', lang = choix.lang ?? 'fr', reel = choix.temps === 'reel';
if (!site || !existsSync(join(site, 'marteau/marteau.html'))) throw Error('Donne le dossier du site assemblé, celui qui contient marteau/marteau.html');
if (!['pointeur', 'clavier'].includes(geste) || !['fr', 'en'].includes(lang)) throw Error('Option inconnue');
const sortie = resolve(choix.sortie ?? 'partie-marteau'); mkdirSync(sortie, { recursive: true });
const dormir = ms => new Promise(r => setTimeout(r, ms)), debut = Date.now(), defauts = [], journal = [];
const dire = t => { const l = `${((Date.now() - debut) / 1000).toFixed(1)} s  ${t}`; journal.push(l); console.log(l); };

// Le site, sous /ricochet/ comme sur GitHub Pages.
const TYPES = { '.html': 'text/html; charset=utf-8', '.js': 'text/javascript', '.mjs': 'text/javascript', '.css': 'text/css', '.json': 'application/json', '.wasm': 'application/wasm', '.webp': 'image/webp', '.png': 'image/png', '.jpg': 'image/jpeg', '.mp3': 'audio/mpeg', '.svg': 'image/svg+xml' };
const racine = resolve(site);
const serveur = createServer(async (q, r) => {
  try {
    const u = decodeURIComponent(new URL(q.url, 'http://x').pathname); if (!u.startsWith('/ricochet/')) throw 0;
    const f = resolve(racine, '.' + u.slice(9) + (u.endsWith('/') ? 'index.html' : '')); if (!f.startsWith(racine + sep)) throw 0;
    const b = await readFile(f); r.writeHead(200, { 'Content-Type': TYPES[extname(f)] ?? 'application/octet-stream' }); r.end(b);
  } catch { r.writeHead(404).end(); }
});
await new Promise(r => serveur.listen(0, '127.0.0.1', r)); const origine = `http://127.0.0.1:${serveur.address().port}`;

const chrome = [process.env.CHROME, '/usr/bin/google-chrome', '/usr/bin/chromium', '/usr/bin/chromium-browser', '/Applications/Google Chrome.app/Contents/MacOS/Google Chrome', 'C:\\Program Files\\Google\\Chrome\\Application\\chrome.exe', 'C:\\Program Files (x86)\\Google\\Chrome\\Application\\chrome.exe'].find(x => x && existsSync(x));
if (!chrome) throw Error('Chrome introuvable, indique-le dans la variable CHROME');
const profil = mkdtempSync(join(tmpdir(), 'marteau-'));
const nav = spawn(chrome, ['--headless=new', '--mute-audio', '--no-first-run', '--no-default-browser-check', '--disable-background-networking', '--disable-component-update', '--disable-sync', '--disable-dev-shm-usage', '--disable-renderer-backgrounding', '--disable-background-timer-throttling', '--host-resolver-rules=MAP * ~NOTFOUND , EXCLUDE 127.0.0.1', ...(reel ? [] : ['--use-angle=swiftshader', '--enable-unsafe-swiftshader', '--ignore-gpu-blocklist']), ...(process.getuid?.() === 0 ? ['--no-sandbox'] : []), `--user-data-dir=${profil}`, '--window-size=960,600', '--remote-debugging-port=0', 'about:blank'], { stdio: 'ignore' });
let fini = false;
async function fermer(code) {
  if (fini) return; fini = true; clearTimeout(garde);
  writeFileSync(join(sortie, 'resultat.json'), JSON.stringify({ reussi: !code, geste, lang, temps: reel ? 'reel' : 'pas', dureeMs: Date.now() - debut, notes, defauts, journal }, null, 2) + '\n');
  const mort = new Promise(r => nav.once('exit', r)); nav.kill(); await Promise.race([mort, dormir(5000)]); serveur.close(); serveur.closeAllConnections();
  try { rmSync(profil, { recursive: true, force: true, maxRetries: 5, retryDelay: 300 }); } catch { /* le dossier temporaire reste au système */ }
  process.exit(code);
}
for (const s of ['SIGINT', 'SIGTERM']) process.on(s, () => { defauts.push('interrompu'); fermer(1); });
let notes = []; const garde = setTimeout(() => { dire('Trop long, arrêt.'); defauts.push('durée dépassée'); fermer(1); }, (Number(choix.limite) || 240) * 1000);

try {
  let port; for (let i = 0; i < 150 && !port; i++) { try { port = readFileSync(join(profil, 'DevToolsActivePort'), 'utf8').split('\n')[0]; } catch { await dormir(200); } } if (!port) throw Error('Chrome ne démarre pas');
  const page = (await (await fetch(`http://127.0.0.1:${port}/json`)).json()).find(x => x.type === 'page');
  const fil = new WebSocket(page.webSocketDebuggerUrl); await new Promise((r, x) => { fil.onopen = r; fil.onerror = x; });
  let n = 0; const attente = new Map();
  const cdp = (method, params = {}) => new Promise((r, x) => { attente.set(++n, [r, x]); fil.send(JSON.stringify({ id: n, method, params })); });
  fil.onmessage = ({ data }) => {
    const m = JSON.parse(data); if (m.id) { const [r, x] = attente.get(m.id); attente.delete(m.id); return m.error ? x(Error(m.error.message)) : r(m.result); }
    if (m.method === 'Runtime.exceptionThrown') defauts.push('erreur de la page : ' + (m.params.exceptionDetails.exception?.description ?? m.params.exceptionDetails.text).slice(0, 300));
    if (m.method === 'Network.responseReceived' && m.params.response.status > 399 && !m.params.response.url.endsWith('/favicon.ico')) defauts.push(`${m.params.response.status} ${m.params.response.url}`);
    if (m.method === 'Network.requestWillBeSent' && !/^(data|blob|about):/.test(m.params.request.url) && !m.params.request.url.startsWith(origine)) defauts.push('requête hors du site : ' + m.params.request.url);
  };
  const lire = async e => { const r = await cdp('Runtime.evaluate', { expression: e, awaitPromise: true, returnByValue: true }); if (r.exceptionDetails) throw Error(r.exceptionDetails.exception?.description ?? r.exceptionDetails.text); return r.result.value; };
  const jusque = async (e, s, quoi) => { for (const fin = Date.now() + s * 1000; Date.now() < fin;) { try { if (await lire(e)) return; } catch { /* la page change */ } await dormir(200); } throw Error('Jamais arrivé : ' + quoi); };
  for (const d of ['Page', 'Runtime', 'Network']) await cdp(d + '.enable');
  await cdp('Emulation.setDeviceMetricsOverride', { width: 960, height: 600, deviceScaleFactor: 1, mobile: false });

  // Entrer par la carte de la galerie, puis demander la langue.
  await cdp('Page.navigate', { url: `${origine}/ricochet/` }); await jusque(`document.readyState==='complete' && !!document.querySelector('a#marteau, a[href*="marteau/marteau.html"]')`, 30, 'la carte du marteau dans la galerie');
  await cdp('Page.navigate', { url: `${origine}/ricochet/marteau/marteau.html?lang=${lang}${reel ? '' : '&leger'}` }); await jusque('!!window.__scene?.pret', 90, 'le jeu prêt'); dire('Jeu prêt');
  if (!reel) await lire(`(()=>{ __scene.geler(true); const v=__scene.vue; window.__vrai=v.dessiner.bind(v); v.dessiner=()=>{};
    window.__pas=async s=>{ for(let i=0;i<s*60;i++){ __scene.avancer(1/60); while(__scene.etat.enVol) await new Promise(r=>{const c=new MessageChannel;c.port1.onmessage=r;c.port2.postMessage(0)}) } } })()`);
  const pas = s => reel ? dormir(s * 1000) : lire(`__pas(${s})`), etat = () => lire('__scene.etat');
  let ici = [480, 300]; const souris = (type, plus = {}) => cdp('Input.dispatchMouseEvent', { type, x: ici[0], y: ici[1], ...plus });
  const TOUCHES = { Enter: ['Enter', 13, '\r'], ' ': ['Space', 32, ' '], f: ['KeyF', 70, 'f'], Escape: ['Escape', 27], ArrowRight: ['ArrowRight', 39] };
  const touche = (type, key) => { const [code, v, text] = TOUCHES[key]; return cdp('Input.dispatchKeyEvent', { type, key, code, windowsVirtualKeyCode: v, ...(type === 'keyDown' && text ? { text } : {}) }); };
  const taper = async k => { await touche('keyDown', k); await touche('keyUp', k); };
  const presser = () => geste === 'clavier' ? touche('keyDown', 'Enter') : souris('mousePressed', { button: 'left', buttons: 1, clickCount: 1 });
  const lacher = () => geste === 'clavier' ? touche('keyUp', 'Enter') : souris('mouseReleased', { button: 'left', clickCount: 1 });
  const viser = async p => { ici = await lire(`__scene.ecran(${JSON.stringify(p)})`); await souris('mouseMoved'); };
  const viserObjet = async (id, d = [0, 0, 0]) => { const q = await lire(`__scene.place(${id})`); if (!q) throw Error('objet absent ' + id); await viser(q.map((v, i) => v + d[i])); };
  const prendre = async () => { await presser(); await pas(.05); await lacher(); await pas(.5); }, frapper = async s => { await presser(); await pas(s); await lacher(); await pas(.9); };
  const photo = async nom => {
    let b; if (reel) b = (await cdp('Page.captureScreenshot', { format: 'jpeg', quality: 85 })).data;
    else b = (await lire(`(()=>{const v=__scene.vue;v.dessiner=__vrai;__scene.avancer(1e-4);v.dessiner=()=>{};return document.querySelector('canvas').toDataURL('image/jpeg',.9)})()`)).split(',')[1];
    writeFileSync(join(sortie, nom + '.jpg'), Buffer.from(b, 'base64'));
  };
  // Une commande du carnet : recommencer le geste jusqu'à ce qu'elle soit cochée, avec un nombre d'essais borné.
  const commande = async (rang, nom, essais, f) => { for (let i = 0; i < essais && (await etat()).rang < rang; i++) await f(i); const e = await etat(); if (e.rang < rang) throw Error(`${nom} : pas réussi en ${essais} coups`); dire(`${nom} : fait`); };

  await pas(.5); await photo('1-depart');
  await viserObjet(4); await pas(.4); await prendre();
  await commande(1, 'Clou à ras', 14, async () => { await viserObjet(7); await pas(.35); await frapper(.9); });
  await taper(' '); await pas(.6); await viserObjet(9); await pas(.4); await prendre(); await viser([.05, .028, .03]); await pas(.5); await prendre(); await pas(.3); await viserObjet(4); await pas(.5); await prendre();
  await commande(2, 'Clou neuf', 8, async () => { await viserObjet(9); await pas(.4); await frapper(.45); });
  await taper('f'); await pas(.5); await commande(3, 'Clou arraché', 6, async () => { await viserObjet(9); await pas(.6); await frapper(1.4); });
  await taper('f'); await pas(.4); await commande(4, 'Boîte aplatie', 8, async () => { await viserObjet(19, [0, .03, 0]); await pas(.5); await frapper(1); });
  await commande(5, 'Brique cassée', 10, async () => { await viser([.1, .055, -.267]); await pas(.5); await frapper(1); });
  await commande(6, 'Bocal cassé', 6, async () => { await viserObjet(14, [0, .05, 0]); await pas(.5); await frapper(1); });
  await pas(1); await photo('2-fin');
  notes = (await etat()).notes.map(x => ({ titre: x.titre, coups: x.coups, etoiles: x.etoiles }));
  await jusque(`!document.querySelector('#fin').hidden`, 30, "l'écran de fin"); if (notes.length !== 6) throw Error('Il manque des notes'); dire('Écran de fin affiché');

  // Après la fin : l'établi libre, la pause, puis Quitter.
  await lire(`document.querySelector('#libre').click()`); if (!reel) await lire('__scene.geler(false)'); await dormir(300);
  await taper('Escape'); await dormir(500); const t = (await etat()).temps; await dormir(600); if ((await etat()).temps !== t) throw Error('La pause n’arrête pas le jeu'); dire('Pause : le jeu est arrêté');
  const avant = await lire('location.href');
  await taper('ArrowRight'); const quitte = await lire(`(()=>{let a=document.activeElement;while(a?.shadowRoot)a=a.shadowRoot.activeElement;const t=a?.textContent.trim()??'';return /^(quitter|quit|retour à la galerie|back to games)$/i.test(t)?'':t||'aucun'})()`);
  if (quitte) throw Error('Bouton de sortie : ' + quitte); await taper('Enter'); await jusque(`location.href!==${JSON.stringify(avant)} && document.readyState==='complete'`, 30, 'la sortie'); dire('Sortie : ' + (await lire('location.pathname')));
  if (defauts.length) throw Error(defauts.length + ' défaut(s) relevé(s)');
  dire(notes.map(x => `${x.titre} ${'★'.repeat(x.etoiles)}`).join(' · ')); await fermer(0);
} catch (x) { dire('ÉCHEC : ' + x.message); defauts.push(x.message); for (const d of defauts) console.log(' ', d); await fermer(1); }
