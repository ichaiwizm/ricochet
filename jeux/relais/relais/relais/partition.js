// Les rôles, les événements et les réglages de cette partie. Aucun code de rendu ici.
// Le parcours a une position imposée. L’élan et le freinage se calent sur ses extrémités.
export const partition = {
  partenaire: 'Alma',
  gestes: [
    {id:'tendre', cap:180},
    {id:'demi-tour', cap:180, fondu:0.36},
    {id:'elan', fondu:0.34},
    {id:'parcours', origine:[0,0,0], fondu:0.35},
    {id:'freiner', fondu:0.025},
    {id:'demi-tour', fondu:0.34},
    {id:'tendre', cap:180, fondu:0.40},
    {id:'remercier', cap:180, fondu:0.36},
    {id:'saluer', cap:180, fondu:0.46},
    {id:'attendre', cap:180, fondu:0.56},
  ],
  parcours: 3,
  offre: 0,
  retour: 6,
  merci: 7,
  signe: 8,
  repos: 9,
  presentation: 1.4,
  accessoire: 'payload',
  portee: 2.26,
  transfert: 0.78,
  ralenti: 0.28,
  // Chaque événement garde le numéro d’origine, indépendant du nom en chinois.
  contacts: [
    { numero:0, bruit:'saut' },
    { numero:1, bruit:'appui' },
    { numero:2, bruit:'reception' },
    { numero:17, bruit:'saut' },
    { numero:19, bruit:'reception' },
  ],
  // Le pied et le regard du visiteur s’expriment dans le repère du lieu.
  // `titre` est une clé de langues/, sous « visite ».
  instants: [
    {titre:'muret', indice:3, de:1.04, a:2.99, instant:2.1068,
      visiteur:[-2.06, 1.03], azimut:-1.55, hauteur:0.2, distance:2.52},
    {titre:'montee', indice:3, de:4.03, a:6.16, instant:4.63321,
      visiteur:[-2.69, 10.77], azimut:-1.18, hauteur:0.28, distance:3.05},
    {titre:'descente', indice:3, de:8.61, a:11.86, instant:10.22,
      visiteur:[-2.82, 24.48], azimut:-1.27, hauteur:0.17, distance:3.10},
    {titre:'saut', indice:3, de:13.12, a:14.94, instant:13.97123,
      visiteur:[-2.61, 34.68], azimut:-1.62, hauteur:0.18, distance:2.83},
    {titre:'remise', indice:0, de:0, a:2.44, instant:1.4,
      visiteur:[-1.42, -15.10], azimut:-2.76, hauteur:0.11, distance:1.98},
  ],
};
