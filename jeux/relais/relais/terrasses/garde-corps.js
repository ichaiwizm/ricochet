import { rive, entree, sortie, parapet, entre } from './plan.js';
import { profil } from './matieres.js';

const nuit = 0x233555;
const marine = 0x30456b;
const reflets = 0x435b81;
const calcaire = [0xecc5a8,0xf2ccad,0xf6d8b7,0xf1c9a7,0xf4ccaa];
const ivoire = 0xffedc8;
const orange = 0xff7926;
const axe = rive - parapet/2;
const premier = entree + parapet/2;
const dernier = sortie - parapet/2;
const seuil = 0.18;

function relever([x,y,z], h) {
  return [x,y+h,z];
}

function poteau(fer, p, fort) {
  const section = fort ? 0.085 : 0.064;
  const cou = fort ? .843 : .824;
  const montant = (bas,haut,largeur,teinte,c) =>
    profil(fer,relever(p,bas),relever(p,haut),largeur,largeur,teinte,c);
  montant(seuil-0.017,seuil+0.032,0.139,nuit,0.009);
  montant(seuil+0.032,seuil+0.043,0.121,reflets,0.006);
  montant(seuil+0.043,cou,section,marine,0.005);
  montant(cou,cou+0.015,section+0.009,reflets,0.005);
  if (fort) montant(seuil+0.043,seuil+0.095,0.099,nuit,0.008);
}

// Chaque travée reprend les mêmes points que sa main courante. Sur les
// volées, le soubassement plus profond descend sous le nez de chaque marche.
function parapets(pierre, a, b, nombre, debut, fin) {
  const [dx,dy,dz] = b.map((v,i) => v-a[i]);
  const distance = Math.hypot(dx,dz);
  const position = (s,h) => {
    const t = s/distance;
    return [a[0]+t*dx, a[1]+t*dy+h, a[2]+t*dz];
  };
  const plat = Math.abs(dy) < 0.001;
  const poser = (s,t,h0,h1,largeur,couleur,c) => {
    const h = (h0+h1)/2;
    profil(pierre,position(s,h),position(t,h),largeur,h1-h0,couleur,c,true);
  };
  const n = nombre*2;
  for (let i=0; i<n; i++) {
    const u = i ? i*distance/n+0.002 : debut;
    const v = i+1===n ? distance+fin : (i+1)*distance/n-0.002;
    const milieu = (u+v)/2;
    const pied = plat ? -0.02 : -0.20;
    const ton = calcaire[(i+2)%calcaire.length];
    if (plat && i%5 === 3 && i+1 < n) {
      // Barbacane ouverte au niveau du dallage, sous le linteau de pierre.
      poser(u,milieu-0.065,pied,0.135,0.21,ton,0.007);
      poser(milieu+0.065,v,pied,0.135,0.21,ton,0.007);
      poser(milieu-0.065,milieu+0.065,0.06,0.135,0.21,ton,0.005);
    } else poser(u,v,pied,0.135,0.21,ton,0.007);
    poser(u,v,0.135,seuil,parapet,calcaire[i%calcaire.length],0.008);
  }
}

// Une arête ne porte que le premier des deux poteaux d’angle. La suivante
// fournit le second, ce qui ferme le pourtour sans doubler les montants.
function cloture(lots, a, b, debut=0, fin=0) {
  const {pierre,fer} = lots;
  const distance = Math.hypot(b[0]-a[0], b[2]-a[2]);
  const n = Math.max(1,Math.round(distance / 1.86));
  parapets(pierre,a,b,n,debut,fin);
  for (let i=0; i<n; i++) {
    const p = a.map((v,j) => entre(v,b[j],i/n));
    poteau(fer,p,i===0);
  }
  profil(fer,relever(a,.77),relever(b,.77),0.047,0.048,marine,0.009);
  profil(fer,relever(a,.455),relever(b,.455),0.036,0.037,nuit,0.007);
}

function riveLaterale(lots, paliers, x) {
  const points = [[x,paliers[0].y,premier]];
  // La pente démarre une demi-marche en amont et finit une demi-marche
  // en aval. De part et d’autre du vide, la lisse reste au-dessus du pont.
  for (let i=1; i<paliers.length; i++) {
    const a = paliers[i-1], b = paliers[i];
    const retrait = Math.abs(a.y-b.y) > 0.001 ? 0.155 : 0.27;
    points.push([x,a.y,a.b(x)-retrait],[x,b.y,b.a(x)+retrait]);
  }
  points.push([x,paliers.at(-1).y,dernier]);
  if (x < 0) points.reverse();
  for (let i=1; i<points.length; i++)
    cloture(lots,points[i-1],points[i],i===1 ? parapet/2 : 0,
      i===points.length-1 ? -parapet/2 : 0);
}

// Deux parements complets. La diagonale garde sa direction de lecture
// quand le marcheur fait demi-tour et découvre l’autre côté du muret.
function chevrons(peinture, point, centre, longueur, hauteur, profondeur) {
  const bas = 0.107, haut = hauteur-0.095;
  const largeur = longueur*0.098, biais = (haut-bas)*0.56;
  for (const sens of [-1,1]) {
    const v = sens*(profondeur/2+0.0007);
    function bande(x0,x1,teinte) {
      const coin = (x,h) => point(centre+x+sens*(h-bas)*0.56,h,v);
      const points = [coin(x0,bas),coin(x1,bas),coin(x1,haut),coin(x0,haut)];
      peinture.face(sens>0 ? points : points.reverse(),teinte);
    }
    const depart = -sens*biais/2 - largeur*1.5;
    for (let i=0; i<3; i++)
      bande(depart+i*largeur,depart+(i+1)*largeur,i===1 ? orange : ivoire);
  }
}

function muret(lots, obstacle) {
  const {x,z,y,largeur,profondeur,angle} = obstacle;
  const {pierre,peinture} = lots;
  const c = Math.cos(angle), s = Math.sin(angle);
  const point = (u,h,v) => [x+c*u+s*v,h,z-s*u+c*v];
  const n = Math.ceil(largeur/2);
  const l = largeur/n;

  // Le dessus utile est plan, à la hauteur de la main de la prise.
  // Les cassures aux deux bouts reviennent sur les chants et le revers.
  for (let i=0; i<n; i++) {
    const centre = (i+0.5)*l-largeur/2;
    const contour = (h,retrait,coin) => {
      const a = l/2-retrait-(n>1 ? 0.002 : 0), b = profondeur/2-retrait;
      return [[coin-a,-b],[a-coin,-b],[a,coin-b],[a,b-coin],
        [a-coin,b],[coin-a,b],[-a,b-coin],[-a,coin-b]].map(([u,v]) => point(centre+u,h,v));
    };
    let anneau = contour(-0.006,0.002,0.009);
    for (const [h,retrait,coin,teinte,pied] of [
      [0.087,0.002,0.009,0x557091,0.65],
      [0.092,0,0.014,0x6683a4,0.88],
      [y-0.054,0,0.014,i%2 ? 0x849fbb : 0x7d99b6,0.87],
      [y-0.021,0.014,0.013,0x8ba9c6,0.98],
      [y,0.036,0.009,0x9ab8d3,1],
    ]) {
      const dessus = contour(h,retrait,coin);
      for (let j=0; j<8; j++) {
        const k = (j+1)%8;
        pierre.face([anneau[j],dessus[j],dessus[k],anneau[k]],teinte,[pied,1,1,pied]);
      }
      anneau = dessus;
    }
    pierre.face(anneau.reverse(),0x9ebad2);
    chevrons(peinture,point,centre,l,y,profondeur);
  }
}

export function fermer(lots, plan) {
  const paliers = plan.bandes.filter(b => !b.marche);
  const bas = paliers[0].y, haut = paliers.at(-1).y;
  riveLaterale(lots,paliers,axe);
  riveLaterale(lots,paliers,-axe);
  cloture(lots,[-axe,bas,premier],[axe,bas,premier],-parapet/2,parapet/2);
  cloture(lots,[axe,haut,dernier],[-axe,haut,dernier],-parapet/2,parapet/2);
  for (const obstacle of plan.murets) muret(lots,obstacle);
}
