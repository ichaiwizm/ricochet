import {test, after} from "node:test";
import assert from "node:assert/strict";
import {mkdtempSync, readFileSync, rmSync, writeFileSync} from "node:fs";
import {tmpdir} from "node:os";
import {join} from "node:path";
import {pathToFileURL} from "node:url";
import {createHash} from "node:crypto";
import {once} from "node:events";
import {servir} from "./jouer.mjs";
import {ressources} from "./ressources.mjs";
import {deplier} from "./scene/pli.js";
import {partie} from "./essais/partie.js";
import {hoteSeul} from "./essais/hote.js";

const s=servir(ressources); after(()=>s.close()); await once(s, "listening");
const base="http://127.0.0.1:"+s.address().port, ici=n=>new URL("./"+n, import.meta.url);
const lire=n=>JSON.parse(readFileSync(ici("scene/"+n))), sha=x=>createHash("sha256").update(x).digest("hex");
const {mondes}=lire("mondes.json");

test("Chaque fichier de la page répond depuis la boucle locale", async()=>{
  for(const nom of lire("fichiers.json").fichiers) {
    const r=await fetch(base+"/"+nom);
    assert.equal(r.status, 200, nom); assert.ok((await r.arrayBuffer()).byteLength>0);
  }
  const page=await fetch(base+"/");
  assert.match(await page.text(), /visite\.js/);
  assert.match(page.headers.get("Content-Security-Policy"), /frame-ancestors 'none'/);
  assert.equal((await fetch(base+"/", {method:"POST"})).status, 403);
  assert.equal((await fetch(base+"/ressources.json")).status, 404);
});
test("Les sons concordent avec les crédits", ()=>{
  const variantes=Object.values(lire("mondes/commun/sons/sons.json").sons).flatMap(x=>x.variantes);
  const tableau=readFileSync(ici("SONS.md"), "utf8"), page=readFileSync(ici("scene/credits.html"), "utf8");
  for(const v of variantes) {
    assert.equal(sha(ressources.get("mondes/commun/sons/"+v.fichier)), v.sha256, v.fichier);
    assert.ok(["CC0 1.0", "Domaine public"].includes(v.licence) && v.auteur && v.source, v.fichier);
    assert.ok(tableau.includes(v.fichier) && tableau.includes(v.source) && tableau.includes(v.sha256), v.fichier);
    assert.equal(page.split(v.auteur).length, 3, v.auteur+" dans les deux langues des crédits");
  }
});
test("Chaque monde a ses noms et ses textes dans les deux langues", ()=>{
  for(const {id, noms} of mondes) {
    const mots=lire(`mondes/${id}/anglais.json`);
    assert.equal(mots[noms[0]], noms[1], id);
    for(const [fr, en] of Object.entries(mots)) assert.ok(en && !/[—–]/.test(fr+en), id+" : "+fr);
  }
});
test("Les sept parties vont jusqu’au bout avec le moteur du navigateur", async t=>{
  const temporaire=mkdtempSync(join(tmpdir(), "petits-mondes-"));
  after(()=>rmSync(temporaire, {recursive:true}));
  const lecteur=join(temporaire, "lecteur.mjs");
  writeFileSync(lecteur, ressources.get("lecteur.mjs"));
  const {default:charger}=await import(pathToFileURL(lecteur));
  for(const {id} of mondes) await t.test(id, async()=>{
    const m=await charger({wasmBinary:ressources.get("lecteur.wasm")}), fiche=lire(`mondes/${id}/monde.json`), style=lire(`rendus/${fiche.rendu}.json`);
    m.FS.mkdir("/lieu");
    for(const f of ["monde.json", "decouverte.json", "anglais.json", ...fiche.effets?.fenetres ? ["fenetres.json"] : []])
      m.FS.writeFile("/lieu/"+f, readFileSync(ici(`scene/mondes/${id}/${f}`)));
    const brut=new Uint8Array(await deplier(new Response(ressources.get(`mondes/${id}/monde.bin`)))), ou=m._reserver(brut.length);
    m.HEAPU8.set(brut, ou);
    assert.ok(m._demarrer((style.palette?.bassin?.[0]??0)>0), m.UTF8ToString(m._refus()));
    await partie(m, readFileSync(ici(`essais/parties/${id}.txt`), "utf8"), hoteSeul(m));
  });
});
