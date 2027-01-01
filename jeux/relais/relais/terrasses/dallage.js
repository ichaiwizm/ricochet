import { rive, fond, entre, section } from './plan.js';
import { graine, profil } from './matieres.js';

const chaux = 0xfff1d0;
const safran = 0xf58a36;
const ferrure = 0x394d67;
const pierres = [0xeac09d,0xf0c7a6,0xf6d0ac,0xecc5a8,0xf1c7a0,0xf3cbab,0xf5cda9];
const marches = [0xf8d9b8,0xf6d2b2,0xf2cfad,0xf3d1b3,0xf5d3b1];
const bois = [0xbe7541,0xc17b4e,0xd18c52,0xc57a49,0xd48b5e];

function chant(surface, bas, haut, teinte, pied = 0.72) {
  for (let i=0; i<bas.length; i++) {
    const j = (i+1)%bas.length;
    surface.face([bas[i],haut[i],haut[j],bas[j]],teinte,[pied,1,1,pied]);
  }
}

// Plan de fuite oblique hérité des marches. Les chaperons du dernier toit
// suivent le bord réel de la coupure, jusque dans les deux passages en bois.
function assise(pierre, a, b, y, bas, teinte) {
  const cadre = h => [[-rive,h,a(-rive)],[rive,h,a(rive)],[rive,h,b(rive)],[-rive,h,b(-rive)]];
  const haut = cadre(y);
  chant(pierre,cadre(bas),haut,teinte,0.63);
  pierre.face(haut.reverse(),teinte,0.74);
}

// Chaque coin retiré fait un petit pan. Les joints ne montent pas jusqu’à
// la surface polie. L’œil proche voit les bords biseautés et le fond de joint.
function dalle(pierre, x0, x1, a, b, y, epaisseur, teinte, chanfrein, hasard, dessous = false) {
  const coin = Array.from({length:4}, () => 0.005 + 0.013*hasard()**3);
  function rang(h,retrait) {
    const g = x0+retrait, d = x1-retrait;
    return [
      [g+coin[0],h,a(g+coin[0])+retrait], [d-coin[1],h,a(d-coin[1])+retrait],
      [d,h,a(d)+retrait+coin[1]], [d,h,b(d)-retrait-coin[2]],
      [d-coin[2],h,b(d-coin[2])-retrait], [g+coin[3],h,b(g+coin[3])-retrait],
      [g,h,b(g)-retrait-coin[3]], [g,h,a(g)+retrait+coin[0]],
    ];
  }
  const bas = rang(y-epaisseur,0), taille = rang(y-chanfrein,0), dessus = rang(y,chanfrein);
  chant(pierre,bas,taille,teinte,0.73);
  chant(pierre,taille,dessus,teinte,0.90);
  const surface = dessus.reverse();
  const nuance = 0.95 + 0.06*hasard();
  const couleurs = surface.map(([x]) => nuance*(1 - Math.max(0, Math.abs(x)-3.7)*0.18));
  pierre.face(surface,teinte,couleurs);
  if (dessous) pierre.face(bas,teinte,0.58);
}

function courbe(z, sens, plan) {
  const lobe = (centre, plateau, pente) => {
    const t = Math.min(1,Math.max(0,(Math.abs(z-centre)-plateau)/pente));
    return 1 - t*t*(3-2*t);
  };
  const detour = lobe(plan.vide.z,1.10,4.90);
  const mur = lobe(plan.murets[0].z,0.45,3.55);
  const bord = sens > 0 ? lobe(plan.retour.z,plan.retour.largeur/2+0.15,3.55) : 0;
  return sens*(1.16 + 0.52*mur + 1.48*detour + 0.11*bord)
    + 0.12*Math.sin(z*0.44) + plan.vide.x*detour;
}

// Reprendre chaque marque entre les joints, sans remplir le vide. Sur les
// marches la ligne finit au nez, la contremarche reste couleur de pierre.
function tracerLigne(peinture, plan, a, b, y, sens, graine) {
  const n = Math.max(1,Math.ceil((b(0)-a(0))/0.20));
  const bord = t => {
    const f = section(a,b,t);
    const x = courbe(f(0),sens,plan);
    const ep = 0.034 + 0.002*Math.sin(29*f(0));
    return [[x-ep,y+0.0007,f(x-ep)],[x+ep,y+0.0007,f(x+ep)]];
  };
  const teinte = graine() < 0.24 ? 0xfbe8c4 : chaux;
  let front = bord(0);
  for (let k=1; k<=n; k++) {
    const arriere = bord(k/n);
    peinture.face([front[0],arriere[0],arriere[1],front[1]],teinte);
    front = arriere;
  }
}

function paver(lots, plan, bande, indice) {
  const {pierre,peinture} = lots, {a,b,y,marche} = bande;
  const avant = plan.bandes[indice-1], apres = plan.bandes[indice+1];
  const montee = avant && avant.y < y-0.001;
  const descente = apres && apres.y < y-0.001;
  // Au sommet de chaque volée, la dalle du palier fait la dernière marche.
  // Le retrait laisse lire les joints de sa contremarche depuis le bas.
  const h = montee || descente ? 0.175 : 0.085;
  const aMur = montee || a===plan.vide.b ? x => a(x)+0.014 : a;
  const bMur = descente || b===plan.vide.a ? x => b(x)-0.014 : b;
  assise(pierre,a,b,y-h,fond,0xc79576);
  assise(pierre,aMur,bMur,y-0.012,y-h,0xc79576);
  const hasard = graine(113+indice*8317);
  const tons = marche ? marches : pierres;
  const nb = marche ? 1 : Math.max(1,Math.round((b(0)-a(0))/0.71));
  let debut = a;
  for (let i=1; i<=nb; i++) {
    const fin = i===nb ? b : section(a,b,(i + (hasard()-0.5)*0.20)/nb);
    const premier = x => debut(x)+0.0025;
    const dernier = x => fin(x)-0.0025;
    let x = -rive;
    while (x < rive) {
      const w = 0.76 + 0.58*hasard() - (x===-rive && i%2 ? 0.36 : 0);
      const prochain = x+w > rive-0.36 ? rive : x+w;
      const ton = tons[Math.floor(hasard()*tons.length)];
      dalle(pierre,x+0.002,prochain-0.002,premier,dernier,y,h,ton,
        marche ? 0.008 : 0.003+0.002*hasard(),hasard);
      x = prochain;
    }
    const aPeint = x => premier(x) + 0.006;
    const bPeint = x => dernier(x) - 0.006;
    for (const sens of [-1,1]) tracerLigne(peinture,plan,aPeint,bPeint,y,sens,hasard);
    debut = fin;
  }
}

function passage(lots, plan, x0, x1) {
  const {pierre,fer,peinture} = lots;
  const {a,b,y} = plan.vide;
  const hasard = graine(x0 === -rive ? 507 : 7832);
  // Deux poutres sous chaque tablier, reprises dans le chant des toits.
  for (const x of [x0+0.16,x1-0.16])
    profil(fer,[x,y-0.17,a(x)-0.12],[x,y-0.17,b(x)+0.12],0.13,0.20,ferrure);
  const n = Math.max(2,Math.round((b(0)-a(0))/0.17));
  for (let i=0; i<n; i++) {
    const avant = section(a,b,i/n), apres = section(a,b,(i+1)/n);
    const nez = x => avant(x)+0.003, talon = x => apres(x)-0.003;
    const couleur = bois[Math.floor(hasard()*bois.length)];
    dalle(pierre,x0,x1,nez,talon,y,0.075,couleur,0.004,hasard,true);
    // Fils du bois de bout et têtes de fixation à l’aplomb des poutres.
    for (let k=0; k<4; k++) {
      const x = entre(x0,x1,0.12+0.66*hasard()), l = 0.07+0.43*hasard();
      const p = section(nez,talon,0.12+0.76*hasard());
      peinture.face([[x,y+0.0004,p(x)],[x+l*0.38,y+0.0004,p(x)+0.005],
        [x+l,y+0.0004,p(x+l)]],couleur,0.71);
    }
    for (const x of [x0+0.16,x1-0.16]) {
      const z = (avant(x)+apres(x))/2;
      profil(fer,[x,y-0.002,z],[x,y+0.002,z],0.026,0.026,0x596071,0.007);
    }
    tracerLigne(peinture,plan,x=>nez(x)+0.004,x=>talon(x)-0.004,y,(x0+x1)>0?1:-1,hasard);
  }
  const x = x0 === -rive ? x1-0.024 : x0+0.024;
  profil(fer,[x,y-0.034,a(x)],[x,y-0.034,b(x)],0.05,0.082,ferrure,0.007);
}

// Appareil en pierres décalées sur le chant, y compris derrière les poutres.
// Chaque assise rentre dans le mur et ressort d’un centimètre sous le bord.
function habillerVide(pierre, vide) {
  const {a,b,y} = vide;
  const teintes = [0xe3b796,0xd5a685,0xd9ac8e,0xe6b392,0xe7bd9e];
  const hasard = graine(47362);
  for (const [front,s] of [[a,1],[b,-1]]) {
    let haut = y-0.085;
    for (let i=0; i<5; i++) {
      const bas = i===4 ? fond : haut - (i ? 0.237 : 0.182);
      const point = x => [x,(bas+haut)*0.5,front(x)-s*0.022];
      let x = -rive;
      while (x < rive) {
        const largeur = 0.66 + 0.40*hasard() - (x===-rive && i%2 ? 0.31 : 0);
        const fin = x+largeur > rive-0.30 ? rive : x+largeur;
        const teinte = teintes[Math.floor(hasard()*teintes.length)];
        profil(pierre,point(x+0.0025),point(fin-0.0025),0.065,haut-bas-0.005,teinte,0.007);
        x = fin;
      }
      haut = bas;
    }
  }
}

function signalerVide(peinture, vide) {
  // Deux liserés symétriques se lisent à l’aller comme au retour.
  const {a,b,y,droite,gauche} = vide, h = y + 0.0008;
  const n = 15, pas = (gauche-droite-0.046)/n;
  for (const [front,s] of [[a,-1],[b,1]]) {
    for (let i=0; i<n; i++) {
      const x = droite+i*pas, u = x+pas;
      const p = (x,k) => [x,h,front(x)+s*k];
      const face = [p(x,0.019),p(x+0.046,0.122),p(u+0.046,0.122),p(u,0.019)];
      peinture.face(s===1 ? face : face.reverse(), i%2 ? safran : chaux);
    }
  }
}

function rose(peinture, x, y, z) {
  const point = (angle,r) => [x + r*Math.sin(angle), y+0.0008, z + r*Math.cos(angle)];
  const centre = point(0,0);
  for (let i=0; i<16; i++) {
    const a = i*Math.PI/8, b = (i+1)*Math.PI/8;
    const rayon = k => k%2 ? 0.165 : k%4 ? 0.36 : 0.56;
    peinture.face([centre,point(a,rayon(i)),point(b,rayon(i+1))],
      i%2 ? chaux : (i===0 ? safran : 0x487887));
    for (let j=0; j<4; j++) {
      const u = entre(a,b,j/4), v = entre(a,b,(j+1)/4);
      peinture.face([point(u,0.62),point(u,0.65),point(v,0.65),point(v,0.62)],chaux);
    }
  }
}

export function daller(lots, plan) {
  plan.bandes.forEach((bande,i) => paver(lots,plan,bande,i));
  for (const [x0,x1] of plan.ponts) passage(lots,plan,x0,x1);
  habillerVide(lots.pierre,plan.vide);
  signalerVide(lots.peinture,plan.vide);
  rose(lots.peinture,0,plan.bandes.at(-1).y,48);
}
