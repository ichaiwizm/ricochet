// Le ricochet du jour sur l'accueil : la date chez la personne, le tracé de sa descente et son temps s'il est déjà fait.
// Tout se calcule ici. La marque vient du jeu, sur le même site, et ne part nulle part.
import {aujourdhui,graine,decoder} from "./lanternes/jour.js";

const carte=document.querySelector("#jour"), SVG="http://www.w3.org/2000/svg";
const MARQUES="ricochet-lanternes-jour-1", DEPART=500, ARRIVEE=1092;

// Même tirage que jeux/lanternes/scene/piste.js : du-jour.test.mjs compare les deux.
export function trace(jour){
  let g=graine(jour);
  const r=()=>{g=g+0x6D2B79F5|0;let t=Math.imul(g^g>>>15,1|g);t=t+Math.imul(t^t>>>7,61|t)^t;return ((t^t>>>14)>>>0)/4294967296;};
  const sauts=r()<.45?[2+(r()*2|0),6+(r()*2|0)]:[1+(r()*2|0),4+(r()*2|0),7+(r()*2|0)], points=[[490,-16]], pas=570/11;
  let x=-16, sens=r()<.5?-1:1, reste=1+r()*2|0, dx=0;
  for(let i=0;i<10;i++){
    if(reste--<=0||Math.abs(x+sens*20)>46){sens=-sens;reste=1+r()*2.4|0;}
    const saut=sauts.includes(i), suite=sauts.includes(i-1);
    dx=.38*dx+sens*(saut||suite?7+8*r():12+16*r());x+=dx;
    points.push([490+pas*(i+1),x]);
    r();r();
  }
  points.push([1092,x]);
  return points;
}
export function centre(points,d){
  let i=1;
  while(i<points.length-1&&points[i][0]<d)i++;
  const [a,b]=[points[i-1],points[i]];
  return a[1]+(b[1]-a[1])*Math.min(1,Math.max(0,(d-a[0])/(b[0]-a[0])));
}
const veille=jour=>{const d=new Date(jour+"T12:00:00");d.setDate(d.getDate()-1);return aujourdhui(d);};
/// Le temps d'aujourd'hui, et le nombre de jours joués sans trou. Le jeu garde sept jours.
export function bilan(marques,jour){
  const temps=j=>{const points=trace(j);return decoder(marques?.[j],{centre:d=>centre(points,d),depart:DEPART,arrivee:ARRIVEE})?.temps??null;};
  let suite=0;
  for(let j=temps(jour)?jour:veille(jour);suite<7&&temps(j);j=veille(j))suite++;
  return {temps:temps(jour),suite};
}
// Une courbe douce qui passe par chaque virage, de gauche à droite.
function courbe(points){
  const xs=points.map(p=>p[1]), bas=Math.min(...xs), haut=Math.max(...xs), force=Math.min(1.2,42/(haut-bas||1));
  const lieux=points.map(([d,x])=>[(d-490)/602*440+10,32+(x-(bas+haut)/2)*force]), n=lieux.length;
  let t="M"+lieux[0].map(v=>v.toFixed(1));
  for(let i=1;i<n;i++){
    const [a,b,c,e]=[lieux[Math.max(0,i-2)],lieux[i-1],lieux[i],lieux[Math.min(n-1,i+1)]];
    t+="C"+[b[0]+(c[0]-a[0])/6,b[1]+(c[1]-a[1])/6,c[0]-(e[0]-b[0])/6,c[1]-(e[1]-b[1])/6,...c].map(v=>v.toFixed(1));
  }
  return {t,lieux};
}
function dessiner(){
  const jour=aujourdhui(), anglais=document.documentElement.lang==="en", date=new Date(jour+"T12:00:00"), langue=anglais?"en-US":"fr-FR";
  let marques=null;
  try{marques=JSON.parse(localStorage.getItem(MARQUES));}catch{/* Sans mémoire, la carte invite simplement à jouer. */}
  const {temps,suite}=bilan(marques,jour), points=trace(jour), {t,lieux}=courbe(points);
  const mots=date.toLocaleDateString(langue,{weekday:"long",day:"numeric",month:"long"});
  carte.querySelector(".feuille").replaceChildren(...[["small",date.toLocaleDateString(langue,{month:"short"}).replace(".","")],["strong",date.getDate()]].map(([b,v])=>{const e=document.createElement(b);e.textContent=v;return e;}));
  const chiffre=temps?.toLocaleString(langue,{minimumFractionDigits:2,maximumFractionDigits:2});
  carte.querySelector("p").textContent=temps
    ?(anglais?`Your time today: ${chiffre}\u00a0s. Beat it, or come back tomorrow for a new run.`:`Ton temps du jour : ${chiffre}\u00a0s. Bats-le, ou reviens demain pour une nouvelle piste.`)
    :(anglais?"A new ski run every day, the same for everyone.":"Une nouvelle descente à ski chaque jour, la même pour tout le monde.");
  const serie=carte.querySelector(".serie");
  serie.hidden=suite<2;
  serie.textContent=anglais?`${suite} days in a row`:`${suite} jours de suite`;
  carte.querySelector("b").textContent=temps?(anglais?"Play again →":"Rejouer →"):(anglais?"Hit the slope →":"Descendre →");
  carte.setAttribute("aria-label",(anglais?"Today’s Run, ":"Le ricochet du jour, ")+mots+". "+carte.querySelector("p").textContent);
  const svg=carte.querySelector("svg"), e=(nom,a)=>{const n=document.createElementNS(SVG,nom);for(const k in a)n.setAttribute(k,a[k]);return n;};
  svg.replaceChildren(e("path",{d:t,class:"neige"}),e("path",{d:t,class:"fil"}),
    ...lieux.slice(1,-1).map(([x,y])=>e("circle",{cx:x,cy:y,r:3,class:"lanterne"})),e("path",{d:t,class:"lueur",pathLength:100}));
}
if(carte){
  dessiner();
  // Changement de langue, retour de la partie, minuit passé pendant que la page était cachée.
  new MutationObserver(dessiner).observe(document.documentElement,{attributes:true,attributeFilter:["lang"]});
  addEventListener("pageshow",dessiner);
  document.addEventListener("visibilitychange",()=>{if(!document.hidden)dessiner();});
}
