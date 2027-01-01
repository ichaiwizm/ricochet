// Plan en mètres. Les appuis d’Ajian restent intacts dans la bande centrale.
// Les rives, les deux accès et les passerelles élargissent ce même sol.
import { terrain } from '../terrains/index.js';

export const rive = 4.60;
export const entree = -20;
export const sortie = 55;
export const parapet = 0.22;
export const fond = -1.22;

const horizontal = z => () => z;
export const entre = (a, b, t) => a + (b - a) * t;
export const section = (a, b, t) => x => entre(a(x), b(x), t);

// Une ligne de nez de marche donne Z à toute abscisse X. Les deux volées
// n’ont pas le même cap. Un escalier aligné sur l’axe Z raterait les appuis.
function bord(r, sens) {
  const biais = Math.tan(r.angle);
  const cote = r.z + sens * r.profondeur / (2 * Math.cos(r.angle));
  return x => cote - biais * (x - r.x);
}

function coupe(sols) {
  const bandes = [];
  for (const r of [...sols].sort((a,b) => a.z - b.z)) {
    const a = bord(r, -1), b = bord(r, 1), avant = bandes.at(-1);
    // Les paliers d’élan se recouvrent. Garder la première rive et la dernière.
    if (avant && Math.abs(avant.y - r.y) < 1e-5 && a(0) < avant.b(0) + 1e-4) {
      if (b(0) > avant.b(0)) avant.b = b;
    } else {
      const joint = avant && Math.abs(a(0) - avant.b(0)) < 1e-4;
      bandes.push({ a:joint ? avant.b : a, b, y:r.y, marche:r.genre === 'marche', origine:r });
    }
  }
  bandes[0].a = horizontal(entree);
  bandes.at(-1).b = horizontal(sortie);
  return bandes;
}

function trouverVide(bandes) {
  const i = bandes.findIndex((r, k) => k && r.a(0) - bandes[k-1].b(0) > 0.1);
  if (i < 1) throw new Error('Terrasses · La prise doit comporter une ouverture à franchir.');
  const avant = bandes[i-1], apres = bandes[i];
  const a = avant.b, b = apres.a;
  const r = apres.origine;
  // Le vide est oblique et les passages sont droits. Conserver jusqu’aux
  // deux coins opposés de la largeur libre prévue pour la course.
  const s = Math.sin(r.angle), c = Math.cos(r.angle);
  const profondeur = c*(b(0)-a(0));
  const x = r.x - s*(r.profondeur + profondeur)/2;
  const demi = (c*r.largeur + Math.abs(s)*profondeur)/2;
  return { a, b, x, y:apres.y, z:(a(x) + b(x))/2, gauche:x + demi, droite:x - demi };
}

function rectangle(x1, x2, z1, z2, y) {
  return { x:(x1+x2)/2, z:(z1+z2)/2, largeur:x2-x1, profondeur:z2-z1, y, angle:0 };
}

export function tracer({ sols, obstacles }) {
  const bandes = coupe(sols);
  const vide = trouverVide(bandes);
  const ponts = [[-rive, vide.droite], [vide.gauche, rive]];
  const retour = {
    x:1.23, y:0.74, z:-10.98, largeur:3.90, profondeur:0.22, angle:Math.PI / 2,
  };
  const murets = [...obstacles, retour];

  // Élargir la même assise perpendiculairement à son propre cap. Les murs
  // bornent le chemin en X, même si les dalles dépassent derrière les murs.
  const surfaces = sols.map(r => ({ ...r, largeur:2 * (rive + Math.abs(r.x) + 0.2) }));
  const debut = bandes[0].origine;
  const fin = [...sols].sort((a,b) => b.z - a.z)[0];
  surfaces.push(rectangle(-rive,rive,entree,debut.z,debut.y),
                rectangle(-rive,rive,fin.z,sortie,fin.y));
  // Chaque tête de pont pénètre dans le palier. Le vide central reste libre.
  for (const [x0,x1] of ponts)
    surfaces.push(rectangle(x0,x1,Math.min(vide.a(x0),vide.a(x1))-0.12,
      Math.max(vide.b(x0),vide.b(x1))+0.12,vide.y));

  const limites = [
    rectangle(-rive, -rive+parapet, entree, sortie, 1),
    rectangle(rive-parapet, rive, entree, sortie, 1),
    rectangle(-rive, rive, entree, entree+parapet, 1),
    rectangle(-rive, rive, sortie-parapet, sortie, 1),
  ];
  const marche = terrain({ sols:surfaces, obstacles:[...murets, ...limites] });
  const ici = (x,z) => Math.abs(x) <= rive && z >= entree && z <= sortie;
  return {
    bandes, vide, ponts, murets, retour,
    sol:(x,z) => ici(x,z) ? marche.sol(x,z) : -Infinity,
    bloque:(x,z,rayon) => !ici(x,z) || marche.bloque(x,z,rayon),
  };
}
