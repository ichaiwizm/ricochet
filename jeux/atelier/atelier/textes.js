// Tout ce qui se lit dans la partie, dans les deux langues.
const anglais = window.ricochetEntrees.anglais; export const d = (fr, en) => anglais ? en : fr;
export const OUTILS = [["main", "Main", "Hand"], ["marteau", "Marteau", "Hammer"], ["lame", "Lame", "Blade"], ["pistolet", "Pistolet", "Pistol"], ["allumette", "Allumette", "Match"], ["dynamite", "Dynamite", "Dynamite"]].map(([id, f, e]) => ({ id, nom: d(f, e) }));
export const GESTES = {
  main: d("Attrape un objet, déplace-le, lâche-le en plein élan pour le lancer.", "Grab an object, move it, let go mid-swing to throw it."),
  marteau: d("Clique sur un objet. Garde le clic appuyé pour frapper plus fort.", "Click an object. Hold the click to hit harder."),
  lame: d("Trace un trait à travers l’objet, d’un bord à l’autre.", "Draw a line across the object, from side to side."),
  pistolet: d("Clique là où la balle doit aller.", "Click where the bullet should go."),
  allumette: d("Clique sur ce que tu veux allumer, puis laisse prendre.", "Click what you want to light, then let it catch."),
  dynamite: d("Clique où la poser. Garde le clic appuyé pour une plus grosse charge.", "Click where to set it. Hold the click for a bigger charge."),
};
export const OBJETS = { pomme: d("Pomme", "Apple"), pasteque: d("Pastèque", "Watermelon"), caisse: d("Caisse", "Crate"), baril: d("Baril", "Barrel"), jarre: d("Jarre", "Jar"), table: d("Table", "Table"), tabouret: d("Tabouret", "Stool"), vitre: d("Vitre", "Glass"), coffre: d("Coffre", "Chest"), etagere: d("Étagère", "Shelf"), lanterne: d("Lanterne", "Lantern"), bidon: d("Bidon", "Can"), mur: d("Mur", "Wall") };
