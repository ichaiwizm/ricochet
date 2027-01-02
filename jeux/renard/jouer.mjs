#!/usr/bin/env node
// Serveur de lecture limité aux fichiers de cette édition.
import { ressources } from "./ressources.mjs";
import { createServer } from "node:http";
import { readFileSync, realpathSync, lstatSync } from "node:fs";
import { fileURLToPath, pathToFileURL } from "node:url";
import { join, relative, sep, extname } from "node:path";
import { spawn } from "node:child_process";
const base = realpathSync(
  fileURLToPath(new URL("./scene/", import.meta.url)),
);
const types = {
  ".html": "text/html; charset=utf-8",
  ".js": "text/javascript; charset=utf-8",
  ".mjs": "text/javascript; charset=utf-8",
  ".css": "text/css",
  ".json": "application/json",
  ".bin": "application/octet-stream",
  ".wasm": "application/wasm",
  ".jpg": "image/jpeg",
  ".wav": "audio/wav",
  ".flac": "audio/flac",
};
const chemins = JSON.parse(
  readFileSync(join(base, "fichiers.json"), "utf8"),
).fichiers;
const fichiers = new Map();
for (const nom of chemins) {
  if (!Object.hasOwn(types, extname(nom))) continue;
  if (ressources.has(nom)) {
    fichiers.set("/" + nom, {
      type: types[extname(nom)],
      contenu: ressources.get(nom),
    });
    continue;
  }
  const f = join(base, nom);
  if (
    !/^[a-zA-Z0-9._/-]+$/.test(nom) ||
    nom.split("/").some((s) => s === "" || s === "." || s === "..") ||
    !lstatSync(f).isFile() ||
    relative(base, realpathSync(f)).split(sep).join("/") !== nom
  )
    throw Error("Ressource invalide.");
  fichiers.set("/" + nom, {
    type: types[extname(nom)],
    contenu: readFileSync(f),
  });
}
export function servir() {
  const s = createServer((req, res) => {
    const origine = "127.0.0.1:" + s.address().port;
    if (
      req.headers.host !== origine ||
      req.method !== "GET" ||
      (req.headers.origin && req.headers.origin !== "http://" + origine)
    ) {
      res.writeHead(403).end();
      return;
    }
    const route = req.url.split("?")[0];
    const f = fichiers.get(route === "/" ? "/visite.html" : route);
    if (!f) {
      res.writeHead(404).end();
      return;
    }
    res.writeHead(200, {
      "Content-Type": f.type,
      "Content-Length": f.contenu.length,
      "X-Content-Type-Options": "nosniff",
      "Cross-Origin-Resource-Policy": "same-origin",
      "Content-Security-Policy":
        "default-src 'none'; script-src 'self' 'wasm-unsafe-eval'; connect-src 'self' data: blob:; style-src 'self' 'unsafe-inline'; img-src 'self' data: blob:; media-src 'self' blob:; frame-ancestors 'none'; base-uri 'none'; form-action 'none'",
    });
    res.end(f.contenu);
  });
  return s.listen(0, "127.0.0.1");
}
if (
  process.argv[1] &&
  pathToFileURL(realpathSync(process.argv[1])).href === import.meta.url
) {
  const s = servir();
  s.once("listening", () => {
    const lieu = process.argv.slice(2).find((m) => /^[a-z][a-z-]*$/.test(m));
    const adresse = "http://127.0.0.1:" + s.address().port + (lieu ? "/?lieu=" + lieu : "/");
    console.log(adresse);
    if (process.argv.includes("--sans-ouvrir")) return;
    const mac = process.platform === "darwin",
      pc = process.platform === "win32";
    const p = spawn(
      mac ? "/usr/bin/open" : pc ? "rundll32.exe" : "xdg-open",
      pc ? ["url.dll,FileProtocolHandler", adresse] : [adresse],
      { stdio: "ignore" },
    );
    p.on("error", () =>
      console.error("Ouvre le lien affiché dans ton navigateur."),
    );
  });
}
