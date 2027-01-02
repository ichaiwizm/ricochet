import { test, after } from "node:test";
import assert from "node:assert/strict";
import { readFileSync } from "node:fs";
import { once } from "node:events";
import { servir } from "./jouer.mjs";
const s = servir();
after(() => s.close());
await once(s, "listening");
const base = "http://127.0.0.1:" + s.address().port;
test("Les fichiers du jeu répondent depuis la boucle locale", async () => {
  const noms = JSON.parse(
    readFileSync(new URL("./scene/fichiers.json", import.meta.url)),
  ).fichiers;
  for (const nom of noms) {
    if (nom.endsWith(".txt")) continue;
    const r = await fetch(base + "/" + nom);
    assert.equal(r.status, 200, nom);
    assert.ok((await r.arrayBuffer()).byteLength > 0);
  }
  const page = await fetch(base + "/");
  assert.match(await page.text(), /commandes.js/);
  assert.match(
    page.headers.get("Content-Security-Policy"),
    /frame-ancestors 'none'/,
  );
});
test("Le serveur local ne reçoit ni modification ni ressources non déclarées", async () => {
  assert.equal((await fetch(base + "/", { method: "POST" })).status, 403);
  assert.equal((await fetch(base + "/LICENSE")).status, 404);
  assert.equal(
    (
      await fetch(base + "/", {
        headers: { Origin: "https://example.invalid" },
      })
    ).status,
    403,
  );
});

test("Les trois découvertes et le moteur WebAssembly sont disponibles", async () => {
  for (const lieu of ["postier","rouages","estuaire"]) {
    const rep = await fetch(base + "/?lieu=" + lieu);
    assert.ok(rep.ok);
    assert.match(await rep.text(), /src="\.\/promenade\.js"/);
    const plan = await fetch(base + "/mondes/" + lieu + "/monde.bin");
    assert.equal(Buffer.from(await plan.arrayBuffer()).subarray(0,7).toString(),"JPPLI01");
  }
  const binaire=await fetch(base+"/lecteur.wasm");
  assert.equal(binaire.headers.get("content-type"),"application/wasm");
  const web = await WebAssembly.compile(await binaire.arrayBuffer());
  assert.ok(WebAssembly.Module.imports(web).length);
});
test("Les 37 variantes de la rive concordent avec les crédits", async () => {
  const {createHash}=await import("node:crypto");
  const chemin=base+"/mondes/commun/sons/";
  const banque=await (await fetch(chemin+"sons.json")).json();
  const variantes=Object.values(banque.sons).flatMap(s=>s.variantes);
  assert.equal(new Set(variantes.map(v=>v.fichier)).size,37);
  for (const f of variantes) {
    const b=Buffer.from(await (await fetch(chemin+f.fichier)).arrayBuffer());
    assert.equal(b.subarray(0,4).toString(),"RIFF");
    assert.equal(createHash("sha256").update(b).digest("hex"),f.sha256);
    if(f.auteur==="Pierrot Desperes"){
      assert.equal(f.source,"https://archive.org/details/aporee_51993_59367");
      assert.equal(f.licence,"Domaine public");
    }else assert.equal(f.licence,"CC0 1.0");
    assert.ok(f.auteur && f.source);
    if(f.fichier.startsWith("pas-ponton"))assert.equal(f.auteur,"Nicholas A. Judy");
  }
});
test("Les pas respectent la matière et le chemin de terre au bord de l’eau", async () => {
  const {varianteDeSol}=await import("./scene/rivage.js");
  const {pas}=await (await fetch(base+"/mondes/estuaire/sons.json")).json();
  for(const [matiere,nom] of [[0,"pierre"],[1,"ponton"],[3,"pierre"],[5,"mousse"],[-1,"terre"]]){
    assert.equal(varianteDeSol(pas,[0,0,0,matiere]).son,"pas-"+nom);
    assert.equal(varianteDeSol(pas,[-3,-4,.2,matiere]).son,"pas-terre");
  }
});

test("Chaque phrase d’une promenade existe en anglais", () => {
  const lire = (f) => readFileSync(new URL("./scene/" + f, import.meta.url), "utf8");
  const connues = new Set([...lire("langue.js").matchAll(/^    "((?:[^"\\]|\\.)*)": "/gm)].map((m) => m[1]));
  const manquent = [];
  const voir = (x, cle = "") => {
    if (typeof x === "string") { if (["titre", "conseil", "nom", "fin", "adresse", "indice"].includes(cle) && !connues.has(x)) manquent.push(x); }
    else if (Array.isArray(x)) x.forEach((v) => voir(v, cle));
    else if (x && typeof x === "object") for (const [k, v] of Object.entries(x)) voir(v, k);
  };
  for (const lieu of ["estuaire", "postier", "rouages"]) { voir(JSON.parse(lire(`mondes/${lieu}/decouverte.json`))); voir(JSON.parse(lire(`mondes/${lieu}/monde.json`)).nom, "nom"); }
  // Les phrases du moteur : celles qu'il affiche, pas les refus d'un fichier mal écrit.
  for (const f of ["Constellations", "Courrier", "Traversee"]) for (const ligne of readFileSync(new URL(`./moteur-web/moteur/escales/${f}.cpp`, import.meta.url), "utf8").split("\n"))
    if (/titre|phrase|commentaire|\?\s*$|^\s*"|type==/.test(ligne)) for (const [, t] of ligne.matchAll(/"([^"]{5,})"/g)) for (const m of t.split(/ {3,}/)) if (/[a-zé] [a-zàé]/i.test(m) && !connues.has(m.replace(/^·\s*/, "")) && !/throw|attendue|Il (faut un mouvement|manque une consigne)/.test(ligne + "\n" + m)) manquent.push(m);
  assert.deepEqual(manquent, []);
});
