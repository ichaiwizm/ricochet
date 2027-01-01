// Les quartiers partagent les appuis de la coursière, jamais la règle de livraison.
export const tournee = [
  {
    nom:'Les terrasses', colis:'le courrier', but:'Suis Alma et livre le courrier au port',
    stores:[{z:16.5,x:1.1,demi:3.05},{z:41.5,x:-1.1,demi:3.05}],
    timbres:[{x:0,z:-6.1},{x:-2.75,z:14.5},{x:-.65,z:34.74,vol:true}],
  },
  {
    marche:true, nom:'Le marché aux agrumes', colis:'les commandes', but:'Prends les deux commandes aux étals',
    postes:[{x:-2.18,z:-3.35,nom:'Prendre la commande des oranges'},
            {x:2.18,z:18.8,nom:'Prendre la commande des citrons'}],
    stores:[{z:24.6,x:.9,demi:3.14}],
    timbres:[{x:-2.4,z:1.4},{x:2.35,z:11.2},{x:2.6,z:34.7}],
  },
  {
    ponton:true, nom:'Les voileries', colis:'les plans du bateau', but:'Le vent te pousse de côté · garde le cap sur Alma',
    vent:[{de:5,a:16,force:2.7},{de:20,a:30,force:-3.2}],
    stores:[{z:-5.5,x:1.1,demi:3.05},{z:13.9,x:-1.1,demi:3.05},{z:24.7,x:1.1,demi:3.05}],
    timbres:[{x:1.7,z:9},{x:-2.52,z:26.8},{x:-.34,z:34.74,vol:true}],
  },
  {
    fete:true, nom:'La fête du phare', colis:'le feu du phare', but:'Rallume les trois lanternes avant le bateau',
    postes:[{x:1.96,z:-4,nom:'Allumer la première lanterne'},
            {x:-2.32,z:13.3,nom:'Allumer la deuxième lanterne'},
            {x:2.37,z:37.8,nom:'Allumer la dernière lanterne'}],
    vent:[{de:19,a:28,force:2.4}],
    stores:[{z:8.7,x:1.12,demi:3.05},{z:25.7,x:-1.12,demi:3.05},{z:41.9,x:-1.05,demi:3.05}],
    timbres:[{x:1.9,z:2.3},{x:-2.55,z:12.5},{x:2.5,z:34.7}],
  },
];
export const course = {
  depart:-14.56, arrivee:46.25, bonus:1.5, or:60, argent:80,
  ...tournee[0],
};
export const souffle=(plan,z)=>(plan.vent||[]).find(v=>z>v.de&&z<v.a)?.force||0;

// Un sol commun à la collision, aux ombres des pieds et à la construction.
export function solDuQuartier(plan,sol,x,z) {
  if(plan.marche) return 0;
  if(plan.ponton) {
    if(z>33.75&&z<35.75&&Math.abs(x)<2.06) return -Infinity;
    return 0;
  }
  return sol(x,z);
}
