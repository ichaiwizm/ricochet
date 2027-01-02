// Les quartiers partagent les appuis de la coursière, jamais la règle de livraison.
// Les noms et les consignes sont dans langues/, un fichier par langue.
const {t}=window.ricochetLangue;
const etape=cle=>({nom:t(`etapes.${cle}.nom`),colis:t(`etapes.${cle}.colis`),but:t(`etapes.${cle}.but`)});
export const tournee = [
  {
    ...etape('terrasses'),
    stores:[{z:16.5,x:1.1,demi:3.05},{z:41.5,x:-1.1,demi:3.05}],
    timbres:[{x:0,z:-6.1},{x:-2.75,z:14.5},{x:-.65,z:34.74,vol:true}],
  },
  {
    marche:true, ...etape('marche'),
    postes:[{x:-2.18,z:-3.35,nom:t('postes.oranges')},
            {x:2.18,z:18.8,nom:t('postes.citrons')}],
    stores:[{z:24.6,x:.9,demi:3.14}],
    timbres:[{x:-2.4,z:1.4},{x:2.35,z:11.2},{x:2.6,z:34.7}],
  },
  {
    ponton:true, ...etape('voileries'),
    vent:[{de:5,a:16,force:2.7},{de:20,a:30,force:-3.2}],
    stores:[{z:-5.5,x:1.1,demi:3.05},{z:13.9,x:-1.1,demi:3.05},{z:24.7,x:1.1,demi:3.05}],
    timbres:[{x:1.7,z:9},{x:-2.52,z:26.8},{x:-.34,z:34.74,vol:true}],
  },
  {
    fete:true, ...etape('phare'),
    postes:[{x:1.96,z:-4,nom:t('postes.lanterne1')},
            {x:-2.32,z:13.3,nom:t('postes.lanterne2')},
            {x:2.37,z:37.8,nom:t('postes.lanterne3')}],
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
