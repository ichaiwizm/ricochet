import { feuille } from './oliviers.js';
import { grain, haut, tour, tube, V } from './volume.js';

const boutons = {
  corail: [0xed3c42, 0xff6a4b, 0xc42241],
  fuchsia:[0xdc2261, 0xfa5b8c, 0xb61c54],
  safran: [0xffc326, 0xffdf74, 0xe68924],
  creme:  [0xfff0cc, 0xfffcf0, 0xf6be58],
};

function fleur(jardin, centre, azimut, taille, couleur, force, tirer) {
  const d = new V(Math.cos(azimut), tirer(0.6, 1.65), Math.sin(azimut)).normalize();
  const u = new V().crossVectors(d, haut).normalize();
  const [face,bord,dos] = boutons[couleur];
  const phase = tirer(0, tour);
  const diametre = tirer(0.06, 0.091)*taille;
  for (let i = 0; i < 5; i++) {
    const cote = u.clone().applyAxisAngle(d, phase + tour*i/5);
    const axe = cote.clone().addScaledVector(d, tirer(0.32, 0.78)).normalize();
    const normale = new V().crossVectors(Math.abs(axe.y) < 0.98 ? haut : new V(1,0,0), axe);
    const largeur = new V().crossVectors(d, axe);
    const torsion = Math.atan2(new V().crossVectors(normale, largeur).dot(axe), normale.dot(largeur));
    feuille(jardin, centre, axe, diametre*0.56, diametre*0.216, torsion,
      face, dos, bord, force, tirer, true);
  }
  grain(jardin, centre.clone().addScaledVector(d, 0.089*diametre),
    0.116*diametre, 0.121*diametre, 0.11*diametre, 0xffb123, force, 5);
}

// Des ombelles distinctes émergent du feuillage large, à différentes hauteurs.
export function fleurir(jardin, terre, k, ton, tirer) {
  for (let i = 0; i < 4; i++) {
    const pied = terre.clone().add(new V((i%2 ? 0.064 : -0.064)*k, -0.011*k, (i-1.5)*0.194*k));
    const a = i*2.39;
    const coeur = pied.clone().add(new V(0.036*k*Math.cos(a), tirer(0.08, 0.14)*k, 0.032*k*Math.sin(a)));
    tube(jardin, [pied,coeur], [0.023*k, 0.012*k], 0x485c33, 6, [0, 0.009*k]);
    for (let j = 0; j < 11; j++) {
      const t = a + j*2.39;
      const d = new V(Math.sin(t), tirer(-0.2, 1.53), Math.cos(t));
      const l = tirer(0.126, 0.216)*k;
      feuille(jardin, coeur, d, l, l*tirer(0.32, 0.47), tirer(-0.44, 0.44),
        j%2 === 0 ? 0x5c772c : 0x678836, 0x9ca64d, 0x80963e, 0.009*k, tirer, true);
    }
    for (let j = 0; j < 3; j++) {
      const h = a + tour*j/3, r = tirer(0.046, 0.11)*k;
      const sommet = coeur.clone().add(new V(Math.sin(h)*r, tirer(0.105, 0.239)*k, Math.cos(h)*r));
      const milieu = coeur.clone().lerp(sommet, 0.49);
      const force = tirer(0.026, 0.045)*k;
      tube(jardin, [coeur,milieu,sommet], [0.006*k, 0.005*k, 0.004*k], 0x65772b, 4,
        [0.009*k, 0.018*k, force]);
      feuille(jardin, milieu, new V(Math.sin(h), 0.7, Math.cos(h)), 0.13*k, 0.044*k,
        tirer(-0.35, 0.35), 0x668338, 0x8e9e4a, 0x91a646, 0.018*k, tirer, true);
      for (let m = 0; m < 3; m++) {
        const angle = h + tour*m/3;
        const bouton = sommet.clone().add(new V(0.042*k*Math.cos(angle), tirer(0.035, 0.082)*k,
          0.042*k*Math.sin(angle)));
        tube(jardin, [sommet,bouton], [0.003*k, 0.002*k], 0x81923d, 3, [force, force]);
        fleur(jardin, bouton, angle, k, ton, force, tirer);
      }
    }
  }
}
