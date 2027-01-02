// Garder l'image fluide : le dessin perd d'abord ce qui se voit le moins.
// densite : points calculés par point de la page. ombre : côté de la carte d'ombre autour de Sayo.
// simple : combien de fois plus près le décor prend ses versions simples.
export const NIVEAUX=[
  {densite:2,    ombre:4096, simple:1},
  {densite:1.5,  ombre:4096, simple:1},
  {densite:1.25, ombre:4096, simple:1},
  {densite:1,    ombre:4096, simple:1},
  {densite:.85,  ombre:2048, simple:1.3},
  {densite:.7,   ombre:2048, simple:1.7},
  {densite:.55,  ombre:2048, simple:2.3},
  {densite:.42,  ombre:2048, simple:3}
];
const LENTE=1/40, SOUPLE=1/55, POINTS=5.5e6;

export function qualite(gl, demande) {
  const fiche=gl.getExtension("WEBGL_debug_renderer_info"), puce=String(gl.getParameter(fiche ? fiche.UNMASKED_RENDERER_WEBGL : gl.RENDERER));
  const sansPuce=/swiftshader|llvmpipe|softpipe|basic render/i.test(puce);
  const fixe=Number.isInteger(demande) && demande>=0 && demande<NIVEAUX.length;
  let rang=fixe ? demande : sansPuce ? NIVEAUX.length-1 : 3, plafond=0;
  let durees=[], calme=0, essai=Infinity;
  return {
    puce, get rang() { return rang; },
    /// Taille du calcul pour une page de l sur h.
    regler(l, h) {
      const n=NIVEAUX[rang], d=Math.min(n.densite, Math.sqrt(POINTS/(l*h)));
      return {l:Math.max(16, Math.round(l*d)), h:Math.max(16, Math.round(h*d)), densite:d, ombre:n.ombre, simple:n.simple};
    },
    /// `dt` : temps entre deux images affichées. Vrai si le niveau vient de changer.
    suivre(dt) {
      if(fixe || dt>.5) return false;
      durees.push(dt); essai+=dt;
      if(durees.length<40) return false;
      const milieu=durees.sort((a,b)=>a-b)[24];
      durees=[];
      if(milieu>LENTE && rang<NIVEAUX.length-1) {
        if(essai<8) plafond=rang+1;                // un niveau essayé qui ne tient pas ne se retente plus
        rang=Math.min(NIVEAUX.length-1, rang+(milieu>2*LENTE ? 2 : 1)); calme=0;
        return true;
      }
      calme=milieu<SOUPLE ? calme+1 : 0;
      if(calme>=8 && rang>plafond) { rang--; calme=0; essai=0; return true; }
      return false;
    }
  };
}
