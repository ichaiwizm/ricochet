// Tout ce qui se lit dans la partie, dans les deux langues.
const anglais = window.ricochetEntrees.anglais; export const d = (fr, en) => anglais ? en : fr;
const EN = {
  "Ta propre roquette t'a tué": "Your own rocket killed you.", "Un soldat t'a tué": "A soldier shot you.", "Une balle t'a tué": "A bullet hit you.", "Une explosion t'a tué": "An explosion killed you.", "Une roquette t'a tué": "A rocket killed you.", "Tu as été touché trop de fois.": "You were hit too many times.",
  "Le camion s'est échappé.": "The truck got away.", "Un camion s'est échappé.": "A truck got away.", "La jeep s'est échappée.": "The jeep got away.", "Tu n'as plus de balles.": "You are out of ammunition.", "Des renforts sont arrivés.": "Reinforcements have arrived.", "Le convoi est arrêté, plus personne ne combat.": "The convoy is stopped and no one is fighting any more.",
};
export const dire = t => anglais ? EN[t] ?? t : t.replace(/'/g, "’").replace(/([^.])$/, "$1.");
export const ARMES = { "fusil-assaut": d("Fusil d’assaut", "Assault rifle"), "fusil-sniper": d("Fusil à lunette", "Scoped rifle"), "lance-roquettes": d("Lance-roquettes", "Rocket launcher"), "pistolet": d("Pistolet", "Pistol"), "fusil-pompe": d("Fusil à pompe", "Shotgun") };
export const nombre = (x, n = 0) => x.toLocaleString(anglais ? "en" : "fr", { maximumFractionDigits: n, minimumFractionDigits: n });
