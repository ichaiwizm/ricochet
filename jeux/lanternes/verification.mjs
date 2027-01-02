import {test, after} from "node:test"; import {Worker} from "node:worker_threads"; import assert from "node:assert/strict"; import {readFileSync, readdirSync} from "node:fs"; import {once} from "node:events"; import {servir} from "./jouer.mjs";
import {skieur, avancer, pilote, doigt, chuter, PAS} from "./scene/glisse.js"; import {portes, sapins, centre, demiLargeur, hauteur, TREMPLINS, ARRIVEE} from "./scene/piste.js";
const s=servir(); after(()=>s.close()); await once(s, "listening"); const base="http://127.0.0.1:"+s.address().port, ici=n=>new URL("./scene/"+n, import.meta.url), fichiers=JSON.parse(readFileSync(ici("fichiers.json"))).fichiers;
const descendre=(soin, surveiller=()=>{})=>{ const k=skieur(), vu={}; k.parti=true; for(let i=0;i<30000 && !k.fini;i++) { avancer(k, pilote(k, soin)); surveiller(k); for(const [q, x] of k.evenements) (vu[q]??=[]).push(x); k.evenements.length=0; } return {k, vu}; };
test("Chaque fichier de la page répond depuis la boucle locale, et rien d’autre", async()=>{
  for(const nom of fichiers) { const r=await fetch(base+"/"+nom); assert.equal(r.status, 200, nom); assert.ok((await r.arrayBuffer()).byteLength>0); }
  const page=await fetch(base+"/"); assert.match(await page.text(), /jeu\.js/); assert.match(page.headers.get("Content-Security-Policy"), /default-src 'none'/);
  assert.equal((await fetch(base+"/", {method:"POST"})).status, 403); assert.equal((await fetch(base+"/fichiers.json")).status, 404);
  assert.deepEqual(readdirSync(ici("."), {recursive:true}).map(x=>x.replaceAll("\\", "/")).filter(x=>x!=="vendor" && x!=="fichiers.json").sort(), [...fichiers].sort());
});
test("La descente se finit sans manquer une porte, à trois allures", ()=>{ for(const [soin, a, b] of [[1, 55, 68], [.4, 60, 74], [.05, 66, 82]]) { const {k}=descendre(soin); assert.ok(k.fini && k.temps>a && k.temps<b, soin+" : "+k.temps); assert.equal(k.passees, portes.length); assert.equal(k.ratees, 0); } });
test("La même descente donne toujours le même temps", ()=>assert.equal(descendre(.7).k.temps, descendre(.7).k.temps));
test("Chaque tremplin fait voler, et chaque vol retombe debout", ()=>{ const {vu}=descendre(.7), vols=vu.touche.filter(x=>x.air>.8); assert.ok(vols.length>=TREMPLINS.length, vols.length+" vols"); assert.ok(!vu.chute); });
test("Une main au clavier, avec son retard, arrive en bas dans les temps", ()=>{ const k=skieur(), file=[], d=doigt(); let c={tourner:0}, t=0, pr=0, cap=0, vc=0; k.parti=true; while(!k.fini && t<160) { if(t>=pr) { pr+=.12; const p=pilote(k, 1), w=p.tourner-vc*.8, q=Math.abs(w)>.3 ? Math.sign(w) : 0; file.push([t+.25, {tourner:q, elan:!q, frein:p.frein}]); } while(file[0]?.[0]<=t) c=file.shift()[1]; vc+=((k.cap-cap)/PAS-vc)*.1; cap=k.cap; avancer(k, {...c, tourner:d(c.tourner, PAS)}); k.evenements.length=0; t+=PAS; } assert.ok(k.fini && k.temps<100, k.temps); assert.ok(k.ratees<=2); });
test("On se relève sur la piste après une chute", ()=>{ let fait=false; const {k, vu}=descendre(.7, k=>{ if(!fait && -k.z>330) { fait=true; chuter(k); } }); assert.equal(vu.chute.length, 1); assert.equal(vu.debout.length, 1); assert.ok(k.fini); });
test("Aucun sapin sur la piste, toutes les portes dans la piste", ()=>{ for(const a of sapins) assert.ok(Math.abs(a.x-centre(a.d))>demiLargeur(a.d)+2); for(const p of portes) { assert.ok(Math.abs(p.x-centre(p.d))+p.large/2<demiLargeur(p.d)+1, p.d+""); assert.ok(p.d<ARRIVEE && Number.isFinite(hauteur(p.x, -p.d))); } });
test("Chaque mot de la page a son anglais, sans tiret long", ()=>{ const mots=readFileSync(ici("langue.js"), "utf8"), code=readFileSync(ici("jeu.js"), "utf8")+readFileSync(ici("index.html"), "utf8"); for(const [, m] of [...code.matchAll(/data-mot="([^"]+)"/g), ...code.matchAll(/dire\("([^"]+)"/g)]) assert.ok(mots.includes(`"${m}":"`), m); for(const f of ["langue.js", "index.html", "jeu.js", "credits.html", "sortie.html"]) assert.ok(!/[—–]/.test(readFileSync(ici(f), "utf8")), f); });
// Le ricochet du jour se calcule au chargement : chaque date s'ouvre dans son propre fil.
const jour=(date, corps)=>new Promise((oui, non)=>{ const f=new Worker(`globalThis.ricochetJour=${JSON.stringify(date)}; (async()=>{ const P=await import(${JSON.stringify(ici("piste.js").href)}), G=await import(${JSON.stringify(ici("glisse.js").href)}), J=await import(${JSON.stringify(ici("jour.js").href)});
  const descendre=soin=>{ const k=G.skieur(), trace=[]; let chutes=0; k.parti=true; for(let i=0;i<30000 && !k.fini;i++) { if(trace.length/2<=k.temps/.05-.0001) trace.push(Math.round(k.x*100), Math.round(-k.z*100)); G.avancer(k, G.pilote(k, soin)); for(const [q] of k.evenements) if(q==="chute") chutes++; k.evenements.length=0; } return {fini:k.fini, temps:k.temps, ratees:k.ratees, chutes, trace}; };
  require("node:worker_threads").parentPort.postMessage(await (${corps})({P, G, J, descendre})); })();`, {eval:true}); f.once("message", oui); f.once("error", non); });
test("Les cloches des lanternes montent sans jamais devenir perçantes, sur le grand parcours et sur celui du jour", async()=>{
  const duJour=await jour("2027-01-02", ({P})=>P.portes.length), {sons, montee}=await import("./scene/son.js"), lancees=[];
  // Un faux contexte audio : il garde la hauteur de chaque oscillateur lancé, rien ne sonne.
  const reglage=()=>new Proxy({value:0}, {get:(o, k)=>k in o ? o[k] : ()=>{}}), noeud=()=>new Proxy({}, {get:(o, k)=>o[k]??=k==="connect" ? x=>x : ["start", "stop"].includes(k) ? ()=>{} : k==="getChannelData" ? ()=>new Float32Array(1) : reglage(), set:(o, k, v)=>{ o[k]=v; return true; }});
  const avant=globalThis.AudioContext; try { for(const cadence of [22050, 44100, 48000]) for(const n of [portes.length, duJour]) {
    globalThis.AudioContext=class { sampleRate=cadence; currentTime=0; state="running"; destination=noeud(); constructor() { return new Proxy(this, {get:(o, k)=>k in o ? o[k] : k==="createOscillator" ? ()=>{ const o=noeud(); lancees.push(o); return o; } : ()=>noeud()}); } resume() {} suspend() {} };
    const s=sons(); lancees.length=0; for(let i=0;i<n;i++) s.jouer("porte"); s.jouer("part"); s.jouer("arrive");
    const f=lancees.map(o=>o.frequency.value); assert.ok(f.length>=3*n && f.every(x=>x>200 && x<cadence/2), `${Math.max(...f)} Hz à ${cadence}`);
  } } finally { globalThis.AudioContext=avant; }
  for(let r=0;r<200;r++) assert.ok(montee(r)<=10, "la lanterne "+(r+1)+" sonne trop haut");
  for(let r=1;r<portes.length;r++) assert.ok(r%5===0 || montee(r)===montee(r-1)+1); for(let r=5;r<20;r+=5) assert.ok(montee(r)>montee(r-5), "la vague ne part pas plus haut");
});
test("Chaque jour a sa piste, la même à chaque ouverture, finie sans chute ni porte manquée", async()=>{
  const lire=({P, descendre})=>{ const a=descendre(.7), b=descendre(.05); return {dessin:JSON.stringify([P.portes, P.TREMPLINS]), fini:a.fini && b.fini, ratees:a.ratees+b.ratees, chutes:a.chutes+b.chutes, temps:[a.temps, b.temps], portes:P.portes.length, jour:"" }; }, vus=new Set();
  for(const date of ["2027-01-02", "2027-01-03", "2027-02-28", "2028-02-29", "2031-12-31"]) { const r=await jour(date, lire); assert.ok(r.fini && !r.ratees && !r.chutes, date); assert.ok(r.temps[0]>30 && r.temps[1]<45, date+" : "+r.temps); assert.ok(r.portes>=9 && r.portes<=12, date); vus.add(r.dessin); }
  assert.equal(vus.size, 5); assert.equal((await jour("2027-01-02", lire)).dessin, [...vus][0]);
});
test("Le lien rend le passage, et refuse tout ce qui est abîmé", async()=>{
  const r=await jour("2027-01-02", ({P, J, descendre})=>{ const B={centre:P.centre, depart:P.DEPART, arrivee:P.ARRIVEE}, a=descendre(.5), t=J.coder(a), d=J.decoder(t, B); let ecart=0; for(let i=0;i<Math.min(d.trace.length, a.trace.length);i++) ecart=Math.max(ecart, Math.abs(d.trace[i]-a.trace[i]));
    let acceptes=0; for(let i=0;i<t.length;i++) for(const c of "Aq_") if(c!==t[i] && J.decoder(t.slice(0, i)+c+t.slice(i+1), B)) acceptes++; for(let i=0;i<t.length;i++) if(J.decoder(t.slice(0, i), B)) acceptes++;
    return {temps:[a.temps, d.temps], ecart, long:t.length, acceptes, faux:["", "x", "<script>", "A".repeat(4000), null, 12].filter(x=>J.decoder(x, B)).length, autre:!!J.decoder(t, {...B, arrivee:P.ARRIVEE+60}), adresse:J.lien(a)}; });
  assert.ok(Math.abs(r.temps[0]-r.temps[1])<.006); assert.ok(r.ecart<=25, r.ecart+" cm"); assert.ok(r.long<420, r.long+" lettres"); assert.deepEqual([r.acceptes, r.faux, r.autre], [0, 0, false]); assert.match(r.adresse, /\?jour=2027-01-02#f=[\w-]+$/);
});
test("Une date illisible ouvre la piste d'aujourd'hui", async()=>{ for(const d of ["", "hier", "2027-02-30", "2027-13-01"]) assert.ok(await jour(d, ({J})=>J.JOUR===J.aujourdhui()), d); });
