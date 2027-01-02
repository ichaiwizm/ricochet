// La glisse : deux carres, une pente, et la neige qui retient. Aucune image ici, tout se rejoue pas à pas.
import {hauteur, normale, poudre, centre, demiLargeur, sapins, portes, DEPART, ARRIVEE} from "./piste.js";
const G=9.81, borne=(x, a, b)=>Math.max(a, Math.min(b, x));
export const PAS=1/120;
const TRONC=new Map(); for(const a of sapins) { const c=a.d/8|0; (TRONC.get(c) ?? TRONC.set(c, []).get(c)).push(a); }

export function skieur() {
  const s={
    x:centre(DEPART), y:0, z:-DEPART, v:[0,0,0], cap:0, carre:0, sol:true, air:0, charge:0, tasse:0,
    vitesse:0, derape:0, effort:0, poudre:0, choc:0, chute:0, recherche:0, temps:0, parti:false, fini:false,
    porte:0, ratees:0, passees:0, saut:0, vrille:0, n:[0,1,0], avant:[0,0,-1], evenements:[]
  };
  s.y=hauteur(s.x, s.z); normale(s.x, s.z, .35, s.n); return s;
}
const dit=(s, quoi, x)=>s.evenements.push([quoi, x]);

/// Un pas. `c` : tourner (-1 à 1), elan (Z), frein (S), saut (Espace tenu).
export function avancer(s, c, dt=PAS) {
  if(!s.parti) { normale(s.x, s.z, .35, s.n); return; }
  if(!s.fini) s.temps+=dt;
  if(s.chute>0) { tomber(s, dt); return; }
  const v=s.v, n=s.n, allure=Math.hypot(...v), fin=s.fini;
  const tourner=fin ? .9*Math.sign(s.carre||1) : borne(c.tourner||0, -1, 1), frein=fin ? 1 : c.frein ? 1 : 0, elan=!frein && c.elan ? 1 : 0;
  // La carre se prend en un quart de seconde et se relâche plus vite : on sent le poids passer d'un pied à l'autre.
  const but=tourner*(elan ? .8 : 1), vite=Math.sign(but)!==Math.sign(s.carre) || Math.abs(but)<Math.abs(s.carre) ? 8.5 : 5.2;
  s.carre+=(but-s.carre)*(1-Math.exp(-dt*vite));
  s.recherche+=(elan-s.recherche)*(1-Math.exp(-dt*6));
  v[1]-=G*dt;
  if(s.sol) {
    const fx=Math.sin(s.cap), fz=-Math.cos(s.cap), k=fx*n[0]+fz*n[2];
    let a=[fx-n[0]*k, -n[1]*k, fz-n[2]*k]; const l=1/Math.hypot(...a); a=a.map(q=>q*l);
    const b=[a[1]*n[2]-a[2]*n[1], a[2]*n[0]-a[0]*n[2], a[0]*n[1]-a[1]*n[0]];       // vers la droite du skieur
    let lv=v[0]*b[0]+v[1]*b[1]+v[2]*b[2], av=v[0]*a[0]+v[1]*a[1]+v[2]*a[2];
    const p=s.poudre=poudre(s.x, s.z), e=Math.abs(s.carre);
    // Le ski tourne sur son arc, tant que la neige tient. Lent, il pivote ; freiné, il part en travers.
    const tenue=(frein ? 8.5 : 12.5+6.5*e)*(1-.35*p), arc=Math.max(Math.abs(av), 3)/12.5, limite=(frein ? 24 : 15.5)*(1-.25*p)/Math.max(allure, 5);
    s.cap+=s.carre*Math.min(arc+(frein ? 1.5 : .25), limite+(frein ? .9 : .12))*dt*(1-.18*s.recherche);
    if(frein && !tourner && !fin) s.cap+=Math.sin(s.cap>0 ? 1.15-s.cap : -1.15-s.cap)*2.2*dt;
    // Mains relâchées, le ski retrouve doucement le fil de la piste.
    if(!tourner && !frein && !fin) { const d=-s.z, fil=Math.atan((centre(d+14)-centre(d))/14); s.cap+=borne(fil-s.cap, -.5, .5)*(1-Math.exp(-dt*1.5))*(1-Math.min(1, e*2)); }
    const retenu=borne(lv, -tenue*dt, tenue*dt), reste=lv-retenu;
    s.derape+=(Math.abs(reste)+Math.abs(lv)*.35-s.derape)*(1-Math.exp(-dt*14));
    s.effort+=(Math.abs(retenu)/dt-s.effort)*(1-Math.exp(-dt*10));
    // Ce qui freine : la neige qui glisse, la carre qui mord, l'air, la poudreuse qu'on pousse.
    const air=(.0074-.0031*s.recherche)*allure*allure, neige=.32+.55*e*e*(frein ? 2 : 1)+frein*(2.2+.9*Math.min(Math.abs(lv), 6))+p*(.55+.085*allure);
    const perte=(air+neige)*dt;
    av-=Math.sign(av)*Math.min(Math.abs(av), perte);
    if(!fin && !frein && av<5) av+=(elan ? 3.4 : 1.6)*dt;                           // les pas de patineur du départ
    lv=reste;
    const w=v[0]*n[0]+v[1]*n[1]+v[2]*n[2];
    for(let i=0;i<3;i++) v[i]=a[i]*av+b[i]*lv+n[i]*w;
    s.avant=a;
    if(c.saut && !fin) s.charge=Math.min(1, s.charge+dt*2.4);
    else if(s.charge>0) { const f=2+2.6*s.charge; for(let i=0;i<3;i++) v[i]+=n[i]*f; s.charge=0; s.sol=false; s.air=0; s.saut=s.y; dit(s, "saute"); }
  } else {
    s.charge=0; s.air+=dt;
    s.cap+=s.carre*1.5*dt; v[0]+=Math.cos(s.cap)*s.carre*2.6*dt; v[2]+=Math.sin(s.cap)*s.carre*2.6*dt; s.derape*=Math.exp(-dt*6); s.effort*=Math.exp(-dt*6);
    const q=Math.exp(-(.0042-.0017*s.recherche)*allure*dt); v[0]*=q; v[2]*=q;
  }
  s.x+=v[0]*dt; s.y+=v[1]*dt; s.z+=v[2]*dt;
  const h=hauteur(s.x, s.z); normale(s.x, s.z, .35, n);
  const w=v[0]*n[0]+v[1]*n[1]+v[2]*n[2];
  // La neige ne rattrape le ski que sur un souffle : au bord d’un tremplin, il s’envole.
  if(s.y<=h || s.sol && s.y<h+.03) {
    if(!s.sol && s.air>.07) { s.choc=Math.max(s.choc, -w); dit(s, "touche", {force:-w, air:s.air}); if(-w>13) { chuter(s); } }
    s.y=h; const colle=w<0 ? w : Math.min(w, 9*dt); for(let i=0;i<3;i++) v[i]-=n[i]*colle;
    s.sol=true; s.air=0;
  } else if(s.sol) { s.sol=false; s.air=0; s.saut=s.y; }
  if(!s.sol && s.air>.07 && s.air-dt<=.07) dit(s, "decolle");
  s.choc*=Math.exp(-dt*5); s.vitesse=Math.hypot(...v);
  const ecart=Math.abs(s.x-centre(-s.z))-demiLargeur(-s.z);
  if(s.y<h+2.5) for(let k=-1;k<2;k++) for(const t of TRONC.get((-s.z/8|0)+k) ?? []) if(Math.hypot(t.x-s.x, t.z-s.z)<.28+.022*t.taille) { if(s.vitesse>4) chuter(s); break; }
  if(ecart>30 && !fin) { dit(s, "dehors"); chuter(s); }
  while(s.porte<portes.length && -s.z>=portes[s.porte].d) {
    const p=portes[s.porte], bon=Math.abs(s.x-p.x)<p.large/2+.15;
    if(bon) s.passees++; else { s.ratees++; s.temps+=2; }
    dit(s, bon ? "porte" : "ratee", s.porte); s.porte++;
  }
  if(!fin && -s.z>=ARRIVEE) { s.fini=true; dit(s, "arrive", s.temps); }
}
export function chuter(s) { if(s.chute>0) return; s.chute=1.35; s.sol=false; dit(s, "chute"); }
function tomber(s, dt) {
  const v=s.v; s.chute-=dt; v[1]-=G*dt;
  s.x+=v[0]*dt; s.y+=v[1]*dt; s.z+=v[2]*dt;
  const h=hauteur(s.x, s.z); if(s.y<h) { s.y=h; normale(s.x, s.z, .35, s.n); const w=v[0]*s.n[0]+v[1]*s.n[1]+v[2]*s.n[2]; for(let i=0;i<3;i++) v[i]=(v[i]-s.n[i]*w)*Math.exp(-dt*3.2); }
  s.vitesse=Math.hypot(...v); s.derape=s.vitesse; 
  if(s.chute>0) return;
  // On se relève sur la piste, face à la pente, avec un peu d'élan.
  const d=-s.z; s.chute=0; s.x=centre(d)+borne(s.x-centre(d), -demiLargeur(d)+3, demiLargeur(d)-3); s.y=hauteur(s.x, s.z);
  s.cap=Math.atan((centre(d+8)-centre(d))/8); s.carre=0; s.sol=true; s.derape=0; s.choc=0; normale(s.x, s.z, .35, s.n);
  v[0]=Math.sin(s.cap)*6; v[2]=-Math.cos(s.cap)*6; v[1]=0; dit(s, "debout");
}

/// Une touche n’a que deux états : l’appui bref tourne un peu, l’appui tenu prend toute la carre.
export function doigt() { let sens=0, tenu=0; return (x, dt)=>{ if(x!==sens) { sens=x; tenu=0; } tenu+=dt; return x*(.42+.58*Math.min(1, tenu/.55)); }; }

/// Un skieur qui connaît la piste : pour les essais et pour le fantôme du premier passage.
export function pilote(s, soin=1) {
  const d=-s.z, loin=5+s.vitesse*.62, p=portes[s.porte], q=portes[s.porte+1];
  let x, dd;
  if(!p) { dd=d+loin; x=centre(dd); }
  else if(p.d-d>loin && s.porte>0) { const a=portes[s.porte-1], t=borne((d+loin-a.d)/(p.d-a.d), 0, 1), u=t*t*(3-2*t); dd=d+loin; x=a.x+(p.x-a.x)*u; }
  else { const t=q ? borne((d+loin-p.d)/(q.d-p.d), 0, 1) : 0, u=t*t*(3-2*t); dd=Math.max(d+loin, p.d); x=p.x+((q?.x ?? centre(dd))-p.x)*u; if(p.d-d<loin*.6) { x=p.x+(x-p.x)*.35; dd=Math.max(p.d, d+loin*.6); } }
  const vise=Math.atan2(x-s.x, dd-d), route=Math.atan2(s.v[0], -s.v[2]), e=vise-(s.vitesse>4 ? .5*route+.5*s.cap : s.cap);
  return {tourner:borne(e*4.2, -1, 1), elan:Math.abs(e)<.16*soin, frein:Math.abs(e)>.62 && s.vitesse>15, saut:false};
}
