import { haut, tour, tube, V } from './volume.js';

const tons = [0xff742d, 0xffb516, 0xfff0cc, 0xff5b22, 0xff8e15, 0xffefcf, 0xff682b];
const fer = { pied:0x273b63, mat:0x233d67, bague:0x192f54, jonc:0xb6824c,
  chapeau:0x27426b, oeil:0xb48353 };

function mat(jardin, ancrages, pied, sens, rallonge) {
  ancrages.ajouter(pied, 0.116);
  for (const [partie, teinte] of Object.entries(fer)) {
    const a = partie === 'oeil' ? Math.atan2(sens.z, sens.x) :
      partie === 'pied' || partie === 'chapeau' ? Math.PI/4 : Math.PI/8;
    const c = Math.cos(a)*0.001, s = Math.sin(a)*0.001;
    jardin.piece(partie, (x, y, z) => {
      const h = y*0.001 + Math.min(1, Math.max(0, (y-190)/2900)) * rallonge;
      const p = new V(pied.x + x*c - z*s, pied.y+h, pied.z + x*s + z*c);
      const eclat = partie === 'chapeau' && y >= 3554 ? 1.24 : 1;
      jardin.point(p, teinte, y < 46 ? 0.75 : eclat, 0, 0, 0, partie === 'oeil' ? 0.39 : 0.51);
    });
  }
  for (const x0 of [-0.063, 0.063]) {
    for (const z0 of [-0.063, 0.063]) {
      jardin.piece('clou', (x, y, z) => {
        jardin.point(new V(pied.x+x0+x*0.001, pied.y+y*0.001, pied.z+z0+z*0.001), 0x51637a);
      });
    }
  }
  return pied.clone().addScaledVector(sens, 0.107).addScaledVector(haut, 3.27+rallonge);
}

function amarre(jardin, origine, direction) {
  const biais = new V().crossVectors(haut, direction).normalize();
  const levee = new V().crossVectors(direction, biais);
  for (let i = 0; i < 3; i++) {
    jardin.piece('noeud', (x,y,z) => {
      const p = origine.clone().addScaledVector(biais, x*0.001)
        .addScaledVector(direction, 0.018 + i*0.014 + y*0.001)
        .addScaledVector(levee, -z*0.001);
      jardin.point(p, 0xe4bd85, i === 1 ? 0.9 : 1.07);
    });
  }
}

function pan(jardin, fil, u, portee, normale, couleur, tirer) {
  const largeur = tirer(0.87, 1.14);
  const longueur = tirer(0.89, 1.12);
  const phase = tirer(0, tour);
  const biais = tirer(-0.027, 0.027);
  jardin.piece('toile', (x,y,z) => {
    const t = -z/380;
    const hauteur = t * 0.38 * longueur;
    const abscisse = x * 0.001 * largeur * (1 - 0.975*t) + t*t*biais;
    const ourlet = -z <= 14, bord = Math.abs(x) > 145;
    // Le fourreau recouvre le cordage et la pointe est libre. L'épaisseur
    // de la toile et les deux coutures restent en volume quand on se retourne.
    const profondeur = y * (ourlet ? 0.0068 : bord ? 0.00145 : 0.001);
    const plis = t * (0.023*Math.sin(phase + x*0.012 + t*4) +
      0.016*Math.sin(x*0.024 + phase - t*3)) * (1-0.58*t);
    const p = fil(u + abscisse/portee).addScaledVector(normale, profondeur + plis);
    p.y += 0.005 - hauteur;
    const lumiere = ourlet ? 0.84 : bord ? 0.88 : 1.02 + 0.13*t;
    jardin.point(p, couleur, lumiere, 0, 0, Math.max(0, hauteur-0.022));
  });
}

export function guirlande(jardin, ancrages, a, b, fleche, premier, tirer) {
  const direction = b.clone().sub(a);
  direction.y = 0;
  direction.normalize();
  const normale = new V().crossVectors(haut, direction);
  const debut = mat(jardin, ancrages, a, direction, 0.34);
  const fin = mat(jardin, ancrages, b, direction.clone().negate(), 0.26);
  const portee = Math.hypot(fin.x-debut.x, fin.z-debut.z);
  function fil(t) {
    const p = debut.clone().lerp(fin, t);
    p.y -= fleche * t * (1-t) * 4;
    return p;
  }
  const n = Math.ceil(portee/0.24);
  const points = Array.from({length:n+1}, (_,i) => fil(i/n));
  tube(jardin, points, new Array(n+1).fill(0.012), 0xf1d1a0, 7);
  amarre(jardin, debut, points[1].clone().sub(debut).normalize());
  amarre(jardin, fin, points[n-1].clone().sub(fin).normalize());
  const nombre = Math.floor(portee/0.525);
  for (let i = 0; i < nombre; i++) {
    const u = (i + 0.5 + tirer(-0.038, 0.038)) / nombre;
    pan(jardin, fil, u, portee, normale, tons[(premier+i)%tons.length], tirer);
  }
}
