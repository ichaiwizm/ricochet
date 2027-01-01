import { grain, haut, tour, tube, V } from './volume.js';

const verts = [0x56834a, 0x9ca747, 0x357563, 0x718f44, 0xb5aa49];
const argent = [0xc3cfab, 0xe9dfa8, 0xafc4a4, 0xe5e6bf];
const rameaux = [0x766138, 0x76643b, 0x655237];
const bois = [0x865337, 0x805038, 0x835837];
const choisir = (gamme, tirer) => gamme[Math.floor(tirer(0, gamme.length))];
const radial = (a, r, h) => new V(Math.cos(a)*r, h, Math.sin(a)*r);

// Deux sections en losange. Le limbe se creuse le long de la nervure et
// s'amincit aux deux extrémités. Le revers argenté a sa propre crête.
export function feuille(jardin, base, direction, longueur, largeur, torsion,
                         face, revers, bord, flexion, tirer, ronde = false) {
  const d = direction.clone().normalize();
  const u = new V().crossVectors(Math.abs(d.y) < 0.98 ? haut : new V(1,0,0), d)
    .normalize().applyAxisAngle(d, torsion);
  const v = new V().crossVectors(d, u);
  const courbe = tirer(0.055, 0.135) * longueur;
  const frisson = longueur * tirer(0.07, 0.11);
  const racine = jardin.point(base, face, 0.62, flexion);
  for (const t of ronde ? [0.26, 0.73] : [0.32, 0.69]) {
    const premier = t < 0.5;
    const c = base.clone().addScaledVector(d, longueur*t)
      .addScaledVector(v, courbe*4*t*(1-t));
    const a = largeur * (premier ? 1 : ronde ? 0.91 : 0.82);
    const f = frisson*t;
    const k = premier ? 0.94 : 1.11;
    const etendre = (x, y, couleur, lumiere, vent) =>
      jardin.point(c.clone().addScaledVector(u, x*a).addScaledVector(v, y*a),
        couleur, lumiere, flexion, vent, 0, ronde ? 0.76 : y > 0 ? 0.46 : 0.65);
    etendre(1, 0, bord, k*0.94, f*1.14);
    etendre(0, 0.28, face, k, f);
    etendre(-1, 0, bord, k, f*0.83);
    etendre(0, -0.07, revers, k*1.15, f);
  }
  const bout = jardin.point(base.clone().addScaledVector(d, longueur), bord, 1.21, flexion, frisson);
  jardin.bande(racine+1, racine+5, 4);
  for (let i = 0; i < 4; i++) {
    const j = (i+1)%4;
    jardin.indices.push(racine, racine+1+j, racine+1+i, bout, racine+5+i, racine+5+j);
  }
}

function grappe(jardin, base, force, taille, tirer) {
  const phase = tirer(0, tour);
  const centre = base.clone().add(radial(phase, 0.018*taille, -0.039*taille));
  const n = tirer() < 0.65 ? 2 : 3;
  tube(jardin, [base, centre], [0.004*taille, 0.003*taille], 0x736026, 4, [force, force]);
  for (let i = 0; i < n; i++) {
    const a = phase + tour*i/n, r = taille*tirer(0.024, 0.031);
    const p = centre.clone().add(radial(a, r*1.28, -r*tirer(1.7, 3.1)));
    const pente = Math.cos(a)*r*(-0.39);
    const oeil = p.clone().add(new V(pente, 1.4*r, 0));
    tube(jardin, [centre, oeil], [0.0032*taille, 0.0026*taille], 0x736026, 4, [force, force]);
    grain(jardin, p, r, 1.41*r, r, choisir([0x8e9028, 0x9a9527, 0xb5ab39], tirer), force, 7, pente, 0.34);
  }
}

// Les feuilles opposées tournent d'un quart de tour à chaque nœud.
// Les points d'insertion sont les mêmes sommets que ceux du petit bois.
function pousse(jardin, depart, direction, longueur, taille, flexion, tirer, fruits = false) {
  const d = direction.clone().normalize();
  const phase = tirer(0, tour);
  const axe = new V().crossVectors(Math.abs(d.y) < 0.98 ? haut : new V(1,0,0), d).normalize();
  const n = Math.floor(tirer(4, 7));
  const chemin = [depart], epaisseurs = [0.009*taille], vent = [flexion];
  const inclinaison = tirer(-0.2, 0.7);
  const couleur = choisir(verts, tirer);
  for (let i = 0; i < n; i++) {
    const t = (i+1)/n;
    const p = depart.clone().addScaledVector(d, t*longueur)
      .addScaledVector(axe, inclinaison*t*(1-t)*longueur*0.37);
    const souplesse = flexion + 0.047*taille*t*t;
    chemin.push(p);
    vent.push(souplesse);
    epaisseurs.push((0.008 - 0.006*t) * taille);
    if (fruits && i === 1) grappe(jardin, p, souplesse, taille, tirer);
    const cote = axe.clone().applyAxisAngle(d, phase + 1.59*i + tirer(-0.17, 0.17));
    for (const signe of [-1, 1]) {
      const longueurFeuille = taille * tirer(0.147, 0.236) * (i === n-1 ? 0.88 : 1);
      const longueurAxe = tirer(0.42, 0.9) + t*0.51;
      const branche = d.clone().multiplyScalar(longueurAxe).addScaledVector(cote, signe);
      const nouvelle = i === n-1;
      feuille(jardin, p, branche, longueurFeuille, longueurFeuille*tirer(0.179, 0.237),
        tirer(-1.2, 1.2), nouvelle ? 0xa2a758 : couleur, choisir(argent, tirer),
        nouvelle ? 0xc3bb72 : 0x989956, souplesse, tirer);
    }
  }
  tube(jardin, chemin, epaisseurs, choisir(rameaux, tirer), 4, vent);
}

function racines(jardin, terre, k, tirer) {
  const phase = tirer(0, tour);
  for (let i = 0; i < 6; i++) {
    const a = phase+i*tour/6 + tirer(-0.21, 0.21);
    const g = terre.clone().add(radial(a, 0.048*k, tirer(0.09, 0.15)*k));
    const e = terre.clone().add(radial(a+0.19, 0.133*k, 0.024*k));
    const fin = terre.clone().add(radial(a-0.05, 0.207*k, -0.014*k));
    tube(jardin, [g,e,fin], [0.073*k, 0.039*k, 0.013*k], choisir(bois, tirer), 6, [], 0.95);
  }
}

function coupe(jardin, depart, axe, r, force, couleur) {
  const fin = depart.clone().addScaledVector(axe, 1.35*r);
  const face = fin.clone().addScaledVector(axe, 0.05*r);
  tube(jardin, [depart, fin], [r, r*0.8], couleur, 8, [force, force], 0.61);
  tube(jardin, [fin, face], [r*0.58, r*0.54], 0xc28959, 8, [force, force]);
}

function couronne(jardin, fourche, angle, rayon, hauteur, k, tirer, grosse, couleur) {
  const coude = fourche.clone().add(radial(angle-0.18, rayon*0.52, hauteur*0.32));
  const tete = fourche.clone().add(radial(angle, rayon, hauteur));
  const ampleur = grosse ? 0.094 : 0.071;
  const force = 0.016*k;
  tube(jardin, [fourche,coude,tete], [ampleur*k, ampleur*k*0.86, 0.040*k],
    couleur, 8, [0, force*0.35, force], 0.88);
  if (grosse) coupe(jardin, coude, radial(angle-1.6, 0.94, 0.32), 0.056*k, force*0.35, couleur);
  // Deux éventails décalés et un bouquet redressé laissent voir les fourches.
  for (let i = 0; i < 3; i++) {
    const a = angle + (i-1)*1.44 + tirer(-0.4, 0.4);
    const t = i === 0 ? 0.54 : 1;
    const bas = coude.clone().lerp(tete, t);
    const extremite = bas.clone().add(radial(a, k*tirer(0.14, 0.26), k*tirer(0.11, 0.30)));
    const f = force + 0.018*k;
    tube(jardin, [bas,extremite], [0.031*k, 0.012*k], couleur, 6, [force*(0.35+0.65*t), f], 0.68);
    for (let j = 0; j < 5; j++) {
      const azimut = a + (j-2)*1.37 + tirer(-0.55, 0.55);
      const axe = radial(azimut, j === 1 ? 0.58 : 1, tirer(0.34, 1.42));
      pousse(jardin, extremite, axe, tirer(0.245, 0.44)*k, k, f, tirer, i === 0 && j === 0);
    }
  }
}

// La taille de la plante se règle indépendamment du diamètre de la jarre.
export function olivier(jardin, terre, taille, hauteur, tirer) {
  const k = taille;
  const initial = terre.clone().addScaledVector(haut, -0.062*k);
  if (hauteur < 0.5) {
    // Une jeune bouture sur le bord du large, au-dessous de l'horizon.
    const courbe = terre.clone().add(radial(1.75, 0.036*k, 0.18*k));
    tube(jardin, [initial, courbe], [0.047*k, 0.033*k], 0x795335, 7, [], 0.5);
    for (let i = 0; i < 6; i++) {
      const a = i*tour/6 + tirer(-0.15, 0.15);
      const p = courbe.clone().add(radial(a, 0.14*k, tirer(0.05, 0.19)*k));
      tube(jardin, [courbe, p], [0.017*k, 0.01*k], 0x715235, 5, [0, 0.018*k]);
      pousse(jardin, p, radial(a, 0.7, tirer(0.66, 2.4)), tirer(0.36, 0.56)*k, k, 0.018*k, tirer);
    }
    return;
  }
  racines(jardin, terre, k, tirer);
  const angle = tirer(0, tour);
  const h = hauteur*k;
  const deviation = new V(Math.sign(terre.x)*0.064, 0, tirer(-0.11, 0.11)).multiplyScalar(k);
  const premier = terre.clone().add(radial(angle, 0.073*k, 0.23*h));
  const milieu = terre.clone().add(radial(angle+0.68, 0.106*k, 0.57*h));
  const col = terre.clone().addScaledVector(haut, 0.9*h).addScaledVector(deviation, 0.72);
  const fourche = terre.clone().addScaledVector(haut, h).add(deviation);
  const couleur = choisir(bois, tirer);
  tube(jardin, [initial,premier,milieu,col,fourche],
    [0.131*k, 0.108*k, 0.095*k, 0.114*k, 0.097*k], couleur, 10, [], 1.13);
  coupe(jardin, milieu, radial(angle+0.5, 0.9, 0.44), 0.071*k, 0, couleur);
  for (let i = 0; i < 4; i++) {
    const a = angle + tour*i/4 + tirer(-0.24, 0.24);
    const portee = (i === 0 ? tirer(0.39, 0.51) : tirer(0.28, 0.46))*k;
    const montee = (i === 0 ? 0.52 : i === 2 ? 0.34 : tirer(0.39, 0.63))*k;
    couronne(jardin, fourche, a, portee, montee, k, tirer, i === 0 || i === 2, couleur);
  }
}
