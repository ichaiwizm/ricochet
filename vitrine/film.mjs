// Le film à partager vit dans une version du dépôt, pour ne pas alourdir l’archive des sources.
import { telecharger } from "../telecharger.mjs";
import { createHash } from "node:crypto";
import { existsSync, readFileSync, writeFileSync } from "node:fs";

const nom = "film-32d5ed4b016962ad.mp4";
const octets = 15303950;
const sha256 = "32d5ed4b016962ade8533d4b1bb4f9e9a4a34be3a50073ab67630381b6702f48";
const local = new URL("./" + nom, import.meta.url);

const present = existsSync(local);
if (!present) console.log("Téléchargement de la vidéo…");
const contenu = present
  ? readFileSync(local)
  : await telecharger("https://github.com/ichaiwizm/ricochet/releases/download/film-32d5ed4b016962ad/" + nom, octets);
if (contenu.length !== octets || createHash("sha256").update(contenu).digest("hex") !== sha256)
  throw Error("Film endommagé ou différent de la version attendue.");
if (!present) writeFileSync(local, contenu, { flag: "wx" });
export const film = contenu;
