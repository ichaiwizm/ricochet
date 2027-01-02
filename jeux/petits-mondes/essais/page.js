// Ce que les bancs posent dans la page : la main qui joue, à un pas de temps choisi.
// `ricochetPhoto(nom)` et `ricochetNote(ligne)` viennent du banc.
(()=>{
  const e=window.ricochetEssai, toile=document.getElementById("vue");
  e.figer(true);
  const geste=(type, x, y, appuye)=>toile.dispatchEvent(new PointerEvent(type, {bubbles:true, cancelable:true, pointerId:1, pointerType:"mouse", isPrimary:true, button:type==="pointermove" ? -1 : 0, buttons:appuye ? 1 : 0, clientX:x*innerWidth, clientY:y*innerHeight}));
  toile.setPointerCapture=()=>{};
  window.ricochetHote={
    allonge:()=>innerWidth/innerHeight, noter:l=>window.ricochetNote(l),
    pas:dt=>e.passer(dt),
    appui(x, y) { geste("pointermove", x, y, false); geste("pointerdown", x, y, true); },
    glisser:(x, y)=>geste("pointermove", x, y, true), lever:(x, y)=>geste("pointerup", x, y, false),
    clic(x, y) { this.appui(x, y); this.lever(x, y); },
    async photo(nom) { e.peindre(); e.textes(0); await new Promise(f=>requestAnimationFrame(()=>requestAnimationFrame(f))); await window.ricochetPhoto(nom); }
  };
})();
