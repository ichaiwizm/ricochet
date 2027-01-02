// Les constantes que les nuanceurs reçoivent à la compilation : l'ambiance, le style et les effets demandés par le lieu.
const hexa=c=>[0,2,4].map(i=>parseInt(c.slice(i,i+2),16)/255);
const AMBIANCES=[
  {soleil:[-.52,-.65], encre:[.2,.13725,.22745], ombre:[.60392,.52549,.72157], papier:[.9647,.9333,.8863]},
  {soleil:[-1.34,-.88], encre:hexa("2E2A44"), ombre:hexa("8C8BC0"), papier:hexa("F8EFE5")},
  {soleil:[-1.68,.78], encre:hexa("2C2746"), ombre:hexa("7F82BE"), papier:hexa("E3E0EE")},
  {soleil:[-2.8,-.8], encre:hexa("3A3566"), ombre:hexa("7C7FC9"), papier:hexa("FCE9DA")}
];
const COULEURS=["encre","papier","ombre","lumiere","horizon","zenith"];
const REGLAGES=["dessin","matiere","air","bassin","lointain"];
const EFFETS=["pieds","fenetres","eau","ecume","reflet","trait","tons"];

export function constantes(fiche, style, suite) {
  const nombre=x=>Number.isInteger(x) ? x+"." : String(x);
  const vec=v=>"vec3("+v.map(nombre).join(",")+")";
  const nom=n=>n[0].toUpperCase()+n.slice(1);
  const a=AMBIANCES[suite.ambiance], p=style.palette;
  if(!a) throw Error("Cette ambiance n’est pas encore dessinée dans le navigateur.");
  const lignes=[
    `#define CIEL ${suite.ambiance===3 ? 1 : 0}`,
    ...COULEURS.map(n=>`const vec3 JP${nom(n)}=${vec(p ? hexa(p[n]) : [0,0,0])};`),
    ...REGLAGES.map(n=>`const vec3 JP${nom(n)}=${vec(p?.[n]??[0,0,0])};`),
    `const bool JPStyle=${!!p};`,
    ...EFFETS.map(n=>`const vec3 JPEffet${nom(n)}=${vec(fiche.effets?.[n]??[0,0,0])};`),
    `const float JPNiveau=${nombre(fiche.effets ? suite.eau : 0)};`,
    `const int JPClimat=${suite.ambiance};`,
    `const vec3 JSoleil=${vec([...suite.soleil,1])};`,
    `const vec3 JEncre=${vec(a.encre)};`, `const vec3 JLilas=${vec(a.ombre)};`, `const vec3 JPapier=${vec(a.papier)};`
  ];
  return lignes.join("\n")+"\n";
}
