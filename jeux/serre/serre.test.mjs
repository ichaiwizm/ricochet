import { test } from "node:test";
import assert from "node:assert/strict";
import { readFileSync } from "node:fs";
test("Le Renard et le Village gardent le même lecteur de maquettes", () => {
  for (const jeu of ["renard", "village"]) for (const nom of ["serre.js", "serre.wasm"])
    assert.ok(readFileSync(new URL(nom, import.meta.url)).equals(readFileSync(new URL(`../${jeu}/scene/${nom}`, import.meta.url))), jeu + " " + nom);
});
