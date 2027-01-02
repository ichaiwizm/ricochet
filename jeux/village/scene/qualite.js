// Garder l'image fluide : le dessin perd d'abord ce qui se voit le moins.
// densite : points calculés par point de la page. finesse : au-delà de 1, les formes lointaines s'allègent.
// toit : côté de la carte du dessus de ce qui bouge. mobiles : ombres de ce qui bouge.
export const NIVEAUX=[
  {densite:2,   finesse:1,    toit:2048, mobiles:true},
  {densite:1.5, finesse:1,    toit:2048, mobiles:true},
  {densite:1,   finesse:1,    toit:2048, mobiles:true},
  {densite:1,   finesse:1.2,  toit:1024, mobiles:true},
  {densite:.75, finesse:1.35, toit:512,  mobiles:true},
  {densite:.6,  finesse:1.5,  toit:0,    mobiles:true},
  {densite:.5,  finesse:1.5,  toit:0,    mobiles:false}
];
const LENTE=1/42, SOUPLE=1/55, POINTS=7.5e6;

export function qualite(gl, demande) {
  const fiche=gl.getExtension("WEBGL_debug_renderer_info"), puce=String(gl.getParameter(fiche ? fiche.UNMASKED_RENDERER_WEBGL : gl.RENDERER));
  const sansPuce=/swiftshader|llvmpipe|softpipe|basic render/i.test(puce);
  const fixe=Number.isInteger(demande) && demande>=0 && demande<NIVEAUX.length;
  let rang=fixe ? demande : sansPuce ? NIVEAUX.length-1 : 1, plafond=0;
  let durees=[], calme=0, essai=Infinity;
  return {
    get rang() { return rang; },
    /// Taille du calcul et réglages pour une page de l sur h.
    regler(l, h) {
      const n=NIVEAUX[rang], d=Math.min(n.densite, Math.sqrt(POINTS/(l*h)));
      return {l:Math.max(16, Math.round(l*d)), h:Math.max(16, Math.round(h*d)), densite:d, finesse:n.finesse, coteToit:n.toit, mobiles:n.mobiles};
    },
    /// `dt` : temps entre deux images affichées. Vrai si le niveau vient de changer.
    suivre(dt) {
      if(fixe || dt>.5) return false;
      durees.push(dt); essai+=dt;
      if(durees.length<40) return false;
      const milieu=durees.sort((a,b)=>a-b)[24];
      durees=[];
      if(milieu>LENTE && rang<NIVEAUX.length-1) {
        // Un niveau essayé qui ne tient pas ne se retente plus.
        if(essai<8) plafond=rang+1;
        rang=Math.min(NIVEAUX.length-1, rang+(milieu>2*LENTE ? 2 : 1)); calme=0;
        return true;
      }
      calme=milieu<SOUPLE ? calme+1 : 0;
      if(calme>=8 && rang>plafond) { rang--; calme=0; essai=0; return true; }
      return false;
    }
  };
}
