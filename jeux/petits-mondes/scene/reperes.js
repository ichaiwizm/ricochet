// Les repères d'une règle, dessinés par-dessus l'image aux mêmes formes que dans l'application.
const [ETINCELLE, JUSTE, ERREUR, ARRIVEE, PISTE, SURVOL, TRAJET, VISEUR, CADRE, PHOTO, ETOILES]=[1,2,3,4,5,6,7,8,9,10,11];
const OMBRE="rgba(20,29,39,.675)", NACRE="rgb(255,255,238)", OR=[255,198,66], VERT=[86,236,206], ROUGE=[255,109,91];
const teinte=(c, a=1)=>`rgba(${c},${a})`;

/// `signes` : x, y, taille, aspect, relié, cinq nombres par repère, en parts de l'image.
export function reperes(g, signes, l, h) {
  let avant=null, carton=null;
  for(let i=0;i<signes.length;i+=5) {
    const x=signes[i]*l, y=signes[i+1]*h, taille=signes[i+2], aspect=signes[i+3];
    const c=aspect===ERREUR ? ROUGE : aspect===JUSTE ? VERT : OR;
    const tracer=(couleur, large, chemin)=>{ g.beginPath(); chemin(); g.strokeStyle=couleur; g.lineWidth=large; g.stroke(); };
    const ellipse=(a, b, couleur, large)=>a>0 && b>0 && tracer(couleur, large, ()=>g.ellipse(x, y, a, b, 0, 0, 7));
    const rond=(r, couleur)=>{ g.beginPath(); g.arc(x, y, r, 0, 7); g.fillStyle=couleur; g.fill(); };
    if(signes[i+4] && avant) {
      const ligne=()=>{ g.moveTo(...avant); g.lineTo(x, y); };
      tracer(OMBRE, 4, ligne); tracer(NACRE, 1.8, ligne);
    }
    avant=[x, y];
    let r=16*taille;
    if(aspect===PHOTO) {
      // La photo sur son carton : le reste de l'écran s'assombrit autour. Elle laisse sa place à la consigne sur un petit écran.
      r=Math.min(r, .27*h, .33*l);
      const p=[x-1.4*r, y-r, 2.8*r, 2*r], q=[p[0]-.075*r, p[1]-.075*r, p[2]+.15*r, p[3]+.27*r];
      g.beginPath(); g.rect(0, 0, l, h); g.rect(...q); g.fillStyle="rgba(13,18,33,.72)"; g.fill("evenodd");
      g.beginPath(); g.rect(...q); g.rect(...p); g.fillStyle="rgb(250,245,232)"; g.fill("evenodd");
      g.strokeStyle="rgba(20,28,38,.235)"; g.lineWidth=1; g.strokeRect(...p);
      carton=[x, y+1.098*r, .085*r];
      continue;
    }
    if(aspect===ETOILES) {
      // Trois étoiles dans la marge du carton : une place vide se voit, une étoile gagnée y tombe.
      if(carton) for(const k of [0, 1, 2]) {
        const [cx, cy, e]=carton, pris=Math.min(1, Math.max(0, taille-k));
        const branche=(t, couleur)=>{ g.beginPath(); for(let j=0;j<10;j++) { const a=Math.PI*(j/5-.5), b=t*(j%2 ? .45 : 1); g[j ? "lineTo" : "moveTo"](cx+(k-1)*2.9*e+b*Math.cos(a), cy+b*Math.sin(a)); } g.closePath(); g.lineJoin="round"; g.fillStyle=couleur; g.fill(); };
        branche(e, "rgba(96,84,70,.2)");
        if(pris) { branche(e*(2-pris), teinte([244,166,35], pris)); }
      }
      continue;
    }
    if((aspect===VISEUR || aspect===CADRE) && taille>3) {
      // Le cadre de l'appareil photo, aux proportions du tirage, avec son centre.
      r=Math.min(r, .125*h, .2*l);
      const ton=teinte(aspect===CADRE ? VERT : c), a=1.4*r, b=.3*r, m=.09*r;
      for(const [couleur, large] of [[OMBRE, 5.5], [ton, 3]]) {
        for(const u of [-1, 1]) for(const v of [-1, 1]) tracer(couleur, large, ()=>{ g.moveTo(x+u*(a-b), y+v*r); g.lineTo(x+u*a, y+v*r); g.lineTo(x+u*a, y+v*(r-b)); });
        tracer(couleur, large-1, ()=>{ for(const [u, v] of [[1,0],[-1,0],[0,1],[0,-1]]) { g.moveTo(x+u*m*2.6, y+v*m*2.6); g.lineTo(x+u*m*1.4, y+v*m*1.4); } });
      }
      continue;
    }
    if(aspect===VISEUR || aspect===CADRE) {
      for(const [couleur, large] of [[OMBRE, 5], [teinte(aspect===CADRE ? VERT : c), 2.7]])
        for(const a of [-r, r]) for(const b of [-r, r]) tracer(couleur, large, ()=>{ g.moveTo(x+.48*a, y+b); g.lineTo(x+a, y+b); g.lineTo(x+a, y+.48*b); });
      continue;
    }
    if(aspect===ARRIVEE || aspect===TRAJET || aspect===SURVOL) {
      r*=aspect===ARRIVEE ? 1.77 : 1.04;
      const b=r*(aspect===SURVOL ? 1 : .61);
      ellipse(r, b, OMBRE, 5); ellipse(r, b, NACRE, 2.4);
      if(aspect===ARRIVEE) { ellipse(r-4, b-4, teinte(c), 2.8); rond(4.5, OMBRE); rond(3, teinte(c)); }
      continue;
    }
    if(aspect===PISTE) { ellipse(r, r, OMBRE, 4.2); ellipse(r, r, NACRE, 2.2); r*=.58; }
    else {
      if(aspect===ETINCELLE && taille>1.2) { rond(1.41*r, "rgba(19,30,60,.557)"); ellipse(1.41*r, 1.41*r, teinte(c), 1.5); }
      for(const v of [1.86, 1.49, 1.16]) rond(v*r, teinte(c, .137));
    }
    const etoile=()=>{ [[0,-1],[.31,-.31],[1,0],[.31,.31],[0,1],[-.31,.31],[-1,0],[-.31,-.31]].forEach(([a, b], k)=>g[k ? "lineTo" : "moveTo"](x+a*r, y+b*r)); g.closePath(); };
    g.lineJoin="round";
    tracer(OMBRE, 5, etoile); g.beginPath(); etoile(); g.fillStyle=NACRE; g.fill(); tracer(teinte(c), 2.3, etoile);
  }
}
