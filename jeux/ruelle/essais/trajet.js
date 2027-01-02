// Rejouer une promenade écrite avec les seules commandes du jeu. Aucun déplacement direct de Sayo.
//   aller x y    marcher jusqu'à ce point, en tournant la vue vers lui
//   presser x y  pareil, le pas pressé
//   tenir a c s  garder la marche (a) et le côté (c) pendant s secondes
//   regarder h v tourner la vue, en parts de la hauteur de l'écran
//   pause s      laisser vivre la ruelle
//   photo nom    prendre une image, si l'on sait en prendre
const TOUR=2*Math.PI, reste=a=>a-TOUR*Math.round(a/TOUR), entre=(a,b,x)=>Math.max(a,Math.min(b,x));

/// `m` est le moteur, ou l'essai de la page qui le porte.
export async function trajet(m, texte, {photo=()=>{}, noter=()=>{}}={}) {
  m=m.m ?? m;
  let numero=0, ligne="", heure=0;
  const refuser=quoi=>{ throw Error(`ligne ${numero} (« ${ligne} ») ${quoi}`); };
  const vue=()=>{ const o=m._etat()/4, [x,y,z,cap]=m.HEAPF32.subarray(o, o+4); return {x,y,z,cap}; };
  const pas=(avant=0, cote=0, court=false)=>{ m._avancer(1/60, avant, cote, court); heure+=1/60; };
  const attendre=(s, ...c)=>{ if(!(s>=0 && s<=600)) refuser("durée illisible"); for(let i=0;i<Math.round(s*60);i++) pas(...c); };
  function aller(x, y, presse) {
    let v=vue(); const loin=()=>Math.hypot(x-v.x, y-v.y), limite=15+loin()/.6;
    for(let t=0;loin()>.25;t+=1/60) {
      if(t>limite) refuser(`arrêt à ${loin().toFixed(2)} m du repère`);
      m._regarder(entre(-.05, .05, reste(v.cap-Math.atan2(y-v.y, x-v.x)))/2.4, 0);
      pas(1, 0, presse); v=vue();
    }
    attendre(.4);
  }
  for(ligne of texte.split(/\r?\n/)) {
    numero++;
    const [op, ...suite]=ligne.trim().split(/\s+/), n=suite.map(Number);
    if(!op || op[0]==="#") continue;
    switch(op) {
      case "aller": aller(n[0], n[1], false); break;
      case "presser": aller(n[0], n[1], true); break;
      case "tenir": attendre(n[2], n[0], n[1]); break;
      case "regarder": for(let i=0;i<20;i++) { m._regarder(n[0]/20, n[1]/20); pas(); } attendre(.5); break;
      case "pause": attendre(n[0]); break;
      case "photo": await photo(suite[0]); break;
      default: refuser("commande inconnue");
    }
    const v=vue(); noter([heure.toFixed(2), v.x.toFixed(2), v.y.toFixed(2), v.z.toFixed(2), (v.cap*360/TOUR).toFixed(0), ligne].join("  "));
  }
}
