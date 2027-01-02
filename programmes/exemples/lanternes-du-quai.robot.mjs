// Un robot pour « Les lanternes du quai ». Il suit la lanterne qui descend.
// « pas » compte les soixantièmes de seconde, « valeurs » lit les variables du jeu.
export default (pas, valeurs) => {
  if (pas < 60) return "";
  const ecart = valeurs.get("lx") - valeurs.get("bx");
  if (pas === 60) return "droite";
  return ecart > 30 ? "droite" : ecart < -30 ? "gauche" : "";
};
