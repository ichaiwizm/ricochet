// La piste : un relief calculé, le même pour la glisse, l'image et les essais. Mètres, y vers le haut, la descente va vers -z.
import {JOUR, graine} from "./jour.js";
const melange=(a, b, t)=>a+(b-a)*t, borne=(x, a, b)=>Math.max(a, Math.min(b, x));
export const doux=(a, b, x)=>{ const t=borne((x-a)/(b-a), 0, 1); return t*t*(3-2*t); };

const ALEA=new Float32Array(65536);
{ let g=20270102; for(let i=0;i<65536;i++) { g=Math.imul(g^g>>>15, g|1); g^=g+Math.imul(g^g>>>7, g|61); ALEA[i]=((g^g>>>14)>>>0)/2147483648-1; } }
export function bruit(x, y) {
  const i=Math.floor(x), j=Math.floor(y), a=x-i, b=y-j, u=a*a*(3-2*a), v=b*b*(3-2*b), p=(k, l)=>ALEA[(k&255)|(l&255)<<8];
  return melange(melange(p(i, j), p(i+1, j), u), melange(p(i, j+1), p(i+1, j+1), u), v);
}
export function hasard(graine) { let g=graine; return ()=>{ g=g+0x6D2B79F5|0; let t=Math.imul(g^g>>>15, 1|g); t=t+Math.imul(t^t>>>7, 61|t)^t; return ((t^t>>>14)>>>0)/4294967296; }; }

// Le tracé : distance, écart sur le côté, demi-largeur, pente en degrés.
const GRAND=[
  [-60,0,13,4],[0,0,10,5],[30,0,10,15],[75,4,12,20],[125,20,13,21],[180,-10,13,19],[235,-26,13,13],[280,-8,12,18],
  [330,22,12,24],[385,38,12,23],[440,14,13,15],[490,-16,13,12],[540,-38,12,21],[600,-22,11,25],[650,12,11,22],[700,26,13,13],
  [750,10,13,18],[805,-22,12,26],[860,-34,12,24],[915,-8,13,17],[965,18,13,20],[1015,10,14,16],[1060,0,15,10],[1110,0,17,3],[1160,0,20,-4],[1260,0,22,-6]
];
const TREMPLINS_GRAND=[[226,2.3,15,6,0],[452,2.8,17,6.5,0],[706,3.4,18,7,0],[905,2.7,16,6,0]];
const PORTES_GRAND=[[62,1,8],[108,5,8],[152,0,7.5],[198,-4,7.5],[268,-2,8],[304,2,7.5],[352,4,7.5],[402,2,7.5],[436,-1,8],[500,-4,7.5],[546,-3,7],[592,2,7],[636,4,7],[688,1,8],[758,-1,8],[796,-4,7],[842,-3,7],[888,2,7.5],[946,3,7.5],[992,1,7.5],[1036,-2,8]];
/// Le parcours du jour : la même montagne, mais tout ce qui descend du replat jusqu'au chalet se tire de la date.
const REPLAT=500;
function dessiner(r) {
  const haut=GRAND.filter(l=>l[0]<=490), bas=GRAND.filter(l=>l[0]>=1060), L=[], S=[], n=10, pas=(1060-490)/(n+1), sauts=r()<.45 ? [2+(r()*2|0), 6+(r()*2|0)] : [1+(r()*2|0), 4+(r()*2|0), 7+(r()*2|0)];
  let x=haut.at(-1)[1], sens=r()<.5 ? -1 : 1, reste=1+r()*2|0, dx=0;
  for(let i=0;i<n;i++) {
    if(reste--<=0 || Math.abs(x+sens*20)>46) { sens=-sens; reste=1+r()*2.4|0; }
    const saut=sauts.includes(i), suite=sauts.includes(i-1);
    dx=.38*dx+sens*(saut || suite ? 7+8*r() : 12+16*r()); x+=dx;
    L.push([490+pas*(i+1), x, 11.6+1.6*r(), saut ? 13+2*r() : suite || sauts.includes(i-2) ? 21+4*r() : 15+9*r()]);
  }
  // Même dénivelé que le grand parcours : la vallée et le chalet restent à leur place.
  const juste=17.9-L.reduce((a, l)=>a+l[3], 0)/n; for(const l of L) l[3]+=juste;
  for(const i of sauts) S.push([Math.round(L[i][0]+4), 2.2+1.0*r(), 15+3*r(), 6+r(), 0]);
  const P=[[REPLAT+56, r()*4-2, 8]]; for(const [d] of S) { if(d-17-P.at(-1)[0]>28) P.push([d-17, r()*2-1, 8]); P.push([d+48, r()*3-1.5, 8]); } P.push([1036, r()*3-1.5, 8]);
  const portes=[]; P.forEach((p, k)=>{ portes.push(p); const q=P[k+1]; if(!q || S.some(([d])=>d>p[0] && d<q[0])) return; const m=Math.round((q[0]-p[0])/48)-1; let c=r()<.5 ? -1 : 1; for(let i=1;i<=m;i++, c=-c) portes.push([p[0]+(q[0]-p[0])*i/(m+1)+r()*6-3, c*(1+2.6*r()), 7.2+.6*r()]); });
  return {trace:[...haut, ...L, ...bas.map(l=>[l[0], x+l[1], l[2], l[3]])], tremplins:[...TREMPLINS_GRAND.filter(t=>t[0]<REPLAT-20), ...S], portes, sapins:r()*1e6|0};
}
const DESSIN=JOUR ? dessiner(hasard(graine(JOUR))) : {trace:GRAND, tremplins:TREMPLINS_GRAND, portes:PORTES_GRAND, sapins:41}, TRACE=DESSIN.trace;
function courbe(k, d) {
  let i=1; while(i<TRACE.length-2 && TRACE[i+1][0]<=d) i++;
  const [a, b, c, e]=[TRACE[i-1], TRACE[i], TRACE[i+1], TRACE[Math.min(i+2, TRACE.length-1)]], l=c[0]-b[0], t=borne((d-b[0])/l, 0, 1);
  const m=(c[k]-a[k])/(c[0]-a[0])*l, n=(e[k]-b[k])/((e[0]-b[0])||1)*l, t2=t*t, t3=t2*t;
  return (2*t3-3*t2+1)*b[k]+(t3-2*t2+t)*m+(3*t2-2*t3)*c[k]+(t3-t2)*n;
}
export const DEPART=JOUR ? REPLAT : 6, ARRIVEE=1092, FIN=1240, DEBUT=-60;
const PAS=.5, N=(FIN-DEBUT)/PAS+3, CENTRE=new Float32Array(N), LARGE=new Float32Array(N), NIVEAU=new Float32Array(N), DEVERS=new Float32Array(N);
// Les tremplins : où, hauteur, longueur de l'élan, demi-largeur, décalage.
export const TREMPLINS=DESSIN.tremplins;
{
  let y=0;
  for(let i=0;i<N;i++) {
    const d=DEBUT+i*PAS; CENTRE[i]=courbe(1, d); LARGE[i]=courbe(2, d);
    y-=Math.tan(courbe(3, d)*Math.PI/180)*PAS; NIVEAU[i]=y;
  }
  const zero=NIVEAU[-DEBUT/PAS]; for(let i=0;i<N;i++) NIVEAU[i]-=zero;
  for(let i=0;i<N;i++) { const k=12, a=CENTRE[Math.max(0, i-k)], b=CENTRE[i], c=CENTRE[Math.min(N-1, i+k)]; DEVERS[i]=borne((a-2*b+c)/(k*PAS)**2*7, -.17, .17); }
}
const dans=(t, d)=>{ const x=borne((d-DEBUT)/PAS, 0, N-1.001), i=x|0; return melange(t[i], t[i+1], x-i); };
export const centre=d=>dans(CENTRE, d), demiLargeur=d=>dans(LARGE, d), niveau=d=>dans(NIVEAU, d);

export function hauteur(x, z) {
  const d=-z, u=x-centre(d), w=demiLargeur(d), bord=Math.abs(u)-w, s=Math.max(0, bord);
  let h=niveau(d)+dans(DEVERS, d)*borne(u, -w-3, w+3);
  for(const [ou, haut, long, large, ecart] of TREMPLINS) {
    const t=d-ou; if(t<-long || t>1.6) continue;
    const e=Math.abs(u-ecart); if(e>large+2.5) continue;
    h+=haut*(t<0 ? ((t+long)/long)**2*(1.0) : 1-doux(0, 1.6, t))*(1-doux(large, large+2.5, e));
  }
  // Hors piste : un bourrelet damé, puis la poudreuse en coussins. À droite la pente monte, à gauche elle s'ouvre sur la vallée.
  const o=doux(0, 7, s);
  h+=.28*doux(-1.2, 1, bord)+o*(1.15*bruit(x*.085+7, d*.07)+.5*bruit(x*.21, d*.19+31));
  h+=.05*bruit(x*.35, d*.22)*(1-o)+.16*bruit(x*.06+3, d*.085)*(1-o);
  if(u>0) h+=.16*s+.0042*s*s; else { const ouvert=doux(0, 120, d)*(1-doux(980, 1080, d)); h+=melange(d>600 ? .05*Math.min(s, 20)-.0016*Math.max(0, s-20)**2 : .14*s+.003*s*s, .05*Math.min(s, 14)-.0052*Math.max(0, s-14)**2, ouvert); }
  return h;
}
export function normale(x, z, e=.35, r=[0,1,0]) {
  const a=hauteur(x-e, z)-hauteur(x+e, z), b=hauteur(x, z-e)-hauteur(x, z+e), l=1/Math.hypot(a, 2*e, b);
  r[0]=a*l; r[1]=2*e*l; r[2]=b*l; return r;
}
/// Combien la neige est profonde : 0 sur la piste damée, 1 en pleine poudreuse.
export const poudre=(x, z)=>doux(-.3, 3.5, Math.abs(x-centre(-z))-demiLargeur(-z));

// Les portes : deux lanternes, et l'écart entre elles. Le côté suit les virages, à l'intérieur de la trajectoire.
export const portes=DESSIN.portes.map(([d, ecart, large])=>{
  const x=centre(d)+ecart, t=(centre(d+4)-centre(d-4))/8;
  return {d, x, large, cap:Math.atan(t*.55), y:hauteur(x, -d)};
});

// Les sapins : serrés loin de la piste, absents des trajectoires et de l'ouverture sur la vallée.
export const sapins=(()=>{
  const r=hasard(DESSIN.sapins), l=[];
  for(let d=-50;d<1215;d+=3.1) for(const cote of [-1, 1]) for(let k=0;k<3;k++) {
    const s=3.5+r()**1.5*70, dd=d+r()*3.1, x=centre(dd)+cote*(demiLargeur(dd)+s), b=bruit(x*.03+50, dd*.025);
    if(r()>.12+.55*doux(-.25, .5, b)*(cote<0 ? .8 : 1)) continue;
    if(cote<0 && s>40) continue;
    if(dd>ARRIVEE-25 && s<14) continue;
    const taille=5+7.5*r()**1.4*(s<8 ? .6 : 1);
    if(l.some(a=>Math.abs(a.d-dd)<5 && Math.hypot(a.x-x, a.d-dd)<(a.taille+taille)*.17)) continue;
    l.push({x, d:dd, z:-dd, y:hauteur(x, -dd)-.15, taille, tour:r()*6.28, genre:r()*3|0, penche:(r()-.5)*.08});
  }
  return l;
})();
