import { telecharger } from "../../telecharger.mjs";
import { readFileSync, existsSync, writeFileSync } from "node:fs";
import { createHash } from "node:crypto";
import { gunzipSync } from "node:zlib";
const cle = (x) => createHash("sha256").update(x).digest("hex");
const plan = JSON.parse(
  readFileSync(new URL("./ressources.json", import.meta.url)),
);
async function verifier() {
  const local = new URL("./" + plan.nom, import.meta.url);
  let lot;
  if (existsSync(local)) lot = readFileSync(local);
  else {
    const url =
      "https://github.com/ichaiwizm/ricochet/releases/download/" +
      plan.tag +
      "/" +
      plan.nom;
    console.log("Téléchargement des ressources de La route aux pastèques…");
    lot = await telecharger(url, plan.octets);
  }
  if (lot.length !== plan.octets || cle(lot) !== plan.sha256)
    throw Error(
      "Ressources endommagées ou différentes de la version attendue.",
    );
  const brut = gunzipSync(lot, { maxOutputLength: plan.taille });
  if (brut.length !== plan.taille) throw Error("Lot de ressources incomplet.");
  const resultat = new Map();
  let i = 0;
  for (const [nom, n, sha] of plan.contenus) {
    const data = brut.subarray(i, i + n);
    if (cle(data) !== sha) throw Error("Ressource illisible.");
    resultat.set(nom, data);
    i += n;
  }
  if (i !== brut.length) throw Error("Données inattendues.");
  if (!existsSync(local)) writeFileSync(local, lot, { flag: "wx" });
  return resultat;
}
export const ressources = await verifier();
