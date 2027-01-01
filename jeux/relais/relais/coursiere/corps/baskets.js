import { tau, ligne, doux, arrondi, entre, poids, lerp } from './coupe.js';
import { oeillet } from './ferrures.js';

const { sin, cos, abs, PI } = Math;
const orange = 0xff5d0c, orangeSombre = 0xd84008;
const vanille = 0xffebc3, lacet = 0xfff0d7, gomme = 0xeec897;

// Chaque section est prise dans le sens du pas, du talon à la pointe.
// Longueur, demi-largeur, hauteur du dessous et sommet de l’empeigne.
// Le repère des orteils tombe dans la partie plate, avant la remontée.
const forme = [
  [-63,0,9,65], [-61,16,6,79], [-54,30,3,90], [-44,38,1,95],
  [-28,43,1,99], [0,45,1,102], [24,45,2,110], [39,45,6,113],
  [52,46,8,108], [66,48,5,97], [81,51,2,88], [96,54,1,80],
  [112,55,1,74], [130,54,1,69], [146,50,3,65], [161,43,6,59],
  [172,32,10,52], [178,21,13,47], [181,10,14,42], [182,0,15,37],
];

function pointure(z) {
  if (z<=forme[0][0]) return forme[0];
  for (let i=1;i<forme.length;i++) if (z<=forme[i][0])
    return entre(forme[i-1],forme[i],(z-forme[i-1][0])/(forme[i][0]-forme[i-1][0]));
  return forme.at(-1);
}

function paire({corps,tissu,metal},s) {
  const cote = s===1 ? 'right' : 'left';
  const pied = cote+'Foot', orteils = cote+'Toes', tibia = cote+'LowerLeg';
  const attache = z => poids(pied,orteils,doux(82,134,z));
  const suivre = (_,p) => attache(p[2]);
  const placer = (x,y,z) => [s*(90+.056*z+x),y,z];

  // Cheville et malléoles au-dessus du rembourrage de la chaussure.
  const peau = [[54,30,33,1,.65],[74,32,33,1,.84],[84,32,34,2,.87],
    [96,29,30,2,.9],[118,28,30,3,.99],[151,31,34,5,.88],[170,32,34,6,.79]];
  corps.assembler(peau.map(([h,r,d,z,k])=>ligne(18,i=>{
    const a=i*tau/18;
    const os=poids(pied,tibia,doux(58,113,h));
    const p=placer(r*sin(a),h,z+d*cos(a));
    return corps.point(p,os,0xbc6443,k);
  })),{inverse:s<0});

  // La semelle garde son talon et sa pointe arrondis en vue de dessous.
  const tour = forme.slice().reverse().concat(forme.slice(1,-1).map(([z,r,y,h])=>[z,-r,y,h]));
  const semelle = [[0,-3,0xba7244],[1.3,-1,0xc78046],[5,.3,0xdfab71],
    [6,1,gomme],[8,1.3,vanille],[20,1.1,vanille],[23,1.1,0xffefd0],
    [24.5,.1,vanille],[25,-1.7,0xf6d095]];
  const bouts = semelle.map(([haut,marge,c])=>tour.map(([z,r,y])=>{
    const biais = marge*(doux(145,182,z)-doux(-28,-63,z));
    const sommet = haut>10 ? (haut-10)/15 : 0;
    const h = y+haut+sommet*(6*doux(151,180,z)-5*doux(27,52,z)*doux(81,52,z));
    const p=placer(r+Math.sign(r)*marge*doux(0,28,abs(r)),h,z+biais);
    return tissu.point(p,attache(p[2]),c);
  }));
  tissu.assembler(bouts,{inverse:s<0,bouts:false});
  // Les bandes transversales sous la voûte conservent sa concavité.
  for (const [j,haut] of [[0,false],[bouts.length-1,true]]) {
    const anneau=bouts[j], n=forme.length;
    const piedDroit=anneau.slice(0,n);
    const piedGauche=[anneau[0],...anneau.slice(n).reverse(),anneau[n-1]];
    tissu.coudre(piedGauche,piedDroit,false,haut ? s>0 : s<0);
  }
  for(const z of [-38,-24,-10,5,20,76,92,107,122,137,152,165]) {
    const [,r,h]=pointure(z);
    const trajet=[placer(-r*.76,h,z-3),placer(0,h,z+3),placer(r*.76,h,z-3)];
    tissu.cordon(trajet,1.15,suivre,0x985e3a,5);
  }

  function cuir(z,a,e=0) {
    const [,r,h,haut]=pointure(z);
    const bas=h+17;
    const largeur=r-3.7;
    const y=lerp(bas,haut,(1+arrondi(cos(a),.78))*.5)+e*cos(a);
    return placer((largeur+e)*arrondi(sin(a),.82),y,z);
  }
  const empeigne=forme.slice(1,-1).map(([z])=>ligne(24,i=>{
    const a=i*tau/24;
    const k=1-.19*doux(0,-1,cos(a));
    return tissu.point(cuir(z,a),attache(z),z<0?orangeSombre:orange,k);
  }));
  tissu.assembler(empeigne,{inverse:s>0});

  // Protection avant et surpiqûre en U, rapportées sur la même forme.
  tissu.panneau(18,3,(u,v,e)=>{
    const a=(u-.5)*3.66;
    const z=lerp(150+11*cos(a),178,v);
    return [cuir(z,a,2.1*e),attache(z),0xff731a];
  },s>0);
  tissu.cordon(ligne(19,i=>{
    const a=(i/18-.5)*3.66;
    return cuir(150+11*cos(a),a,2.25);
  }),1.2,suivre,orangeSombre,5);
  for (const lateral of [-1,1]) {
    // Une bande de toile claire en biais de chaque côté de la chaussure.
    tissu.panneau(4,9,(u,v,e)=>{
      const z=lerp(35,81,v)+31*u;
      const a=lateral*lerp(1.97,.56,v);
      return [cuir(z,a,3.8*e),attache(z),vanille];
    },lateral*s>0);
    tissu.panneau(6,5,(u,v,e)=>{
      const z=lerp(-58,32,u);
      const a=lateral*lerp(1.35+.19*u,.49,v);
      return [cuir(z,a,3*e),pied,vanille];
    },lateral*s>0);
  }
  const tourCheville = [
    [74,41,50,-1,0xe44c08],[87,44,53,-2,0xf05a07],[98,45,54,-3,gomme],
    [103,44,52,-3,vanille],[106,40,47,-2,vanille],[104,34,38,0,0xf4c48f],
    [95,30,34,0,0xc77532],[82,24,30,0,0xaa4912],
  ];
  tissu.assembler(tourCheville.map(([y,r,d,z,c])=>ligne(22,i=>{
    const a=i*tau/22;
    const p=placer(r*sin(a),y-6*abs(sin(a))**2+4*cos(a),z+d*cos(a));
    return tissu.point(p,pied,c);
  })),{inverse:s<0,bouts:false});
  // Languette de tirage visible dans la course de dos.
  tissu.panneau(2,7,(u,v,e)=>{
    const z=-55-9*sin(PI*v)-2*e;
    return [placer(15*(u-.5),78+35*v,z),pied,orangeSombre];
  },s>0);
  tissu.cordon([placer(-7,110,-60),placer(0,113,-57),placer(7,110,-60)],1.9,pied,vanille);

  // Languette rembourrée, passe-lacets et œillets sertis.
  function dessus(z,x,e) {
    const [,r]=pointure(z);
    const a=Math.asin(arrondi(x/(r-3.7),1/.82));
    const p=cuir(z,a,0);
    p[1]+=e+.47*Math.max(0,54-z);
    return p;
  }
  tissu.panneau(6,10,(u,v,e)=>{
    const z=lerp(127,26+3*abs(2*u-1),v);
    const x=(u-.5)*lerp(44,55,v);
    return [dessus(z,x,2+e*5),attache(z),v>.79 ? vanille : orange];
  },s<0);
  tissu.panneau(4,2,(u,v,e)=>{
    const z=lerp(43,31,v);
    return [dessus(z,31*(u-.5),7.2+e),pied,orange];
  },s<0);
  for (const l of [-1,1]) {
    tissu.panneau(2,8,(u,v,e)=>{
      const z=lerp(123,44,v), x=l*(19+13*u+2*v);
      return [dessus(z,x,1+e*5),attache(z),0xef4809];
    },l*s<0);
  }
  const zets=[51,67,84,101,117];
  for (const l of [-1,1]) for (const z of zets) {
    const p=dessus(z,l*25,6.6);
    metal.ferrure(oeillet,p,[1,-.38*l*s,0],[0,.54,-1],attache(z),0xffdba0,1.09);
  }
  for (let j=0;j<zets.length;j++) {
    for (const l of (j===zets.length-1 ? [1] : [-1,1])) {
      const chemin=ligne(7,i=>{
        const t=i/6, z=lerp(zets[j],zets[Math.min(j+1,zets.length-1)],t);
        return dessus(z,l*(25-50*t),7.4+(l>0?7:4)*sin(PI*t));
      });
      tissu.cordon(chemin,2.65,suivre,lacet,6);
    }
  }
  // Deux boucles d’inégales longueurs et les bouts qui retombent de côté.
  for (const l of [-1,1]) {
    const boucle = ligne(11,i=>{
      const a=tau*i/10, x=l*(1-cos(a))*(16+l);
      return dessus(54+8*sin(a),x,15+6*sin(PI*i/10));
    });
    tissu.cordon(boucle,2.4,suivre,lacet,6);
    const libre = ligne(7,i=>{
      const t=i/6;
      return dessus(54+(29+6*l)*t,l*(30*t+9*sin(PI*t)),15-8*t+3*sin(PI*t));
    });
    tissu.cordon(libre,2.3,suivre,lacet,6);
  }
}

export function baskets(ateliers) {
  for (const s of [-1,1]) paire(ateliers,s);
}
