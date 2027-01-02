// La langue, la pause et la liste des commandes.
(() => {
  "use strict";
  const choix = new URLSearchParams(location.search).get("lang"), anglais = choix === "en" || choix !== "fr" && !/^fr\b/i.test(navigator.language || "fr");
  document.documentElement.lang = anglais ? "en" : "fr"; document.title = anglais ? "The Hammer" : "Le marteau";
  const L = anglais ? {
    pause: "Paused", nom: "The Hammer", reprendre: "Resume", quitter: "Quit", liste: "Controls", suite: "More controls ↓",
    lignes: [["Move the pointer", "Aim"], ["Click or Enter", "Pick up what you aim at"], ["Hold, then release", "Raise the tool, then strike"], ["Backspace", "Lower it without striking"], ["F", "Turn the hammer: face or claw"], ["Space", "Let go"], ["Q", "Put the tool back"], ["Drag on empty space, or arrow keys", "Turn around the bench"], ["Wheel, pinch, + and −", "Move closer or further"], ["Right-drag", "Rotate what you hold"], ["C", "Centre the view"], ["R", "Put everything back"], ["M", "Sound on or off"], ["Esc", "Resume"]],
  } : {
    pause: "En pause", nom: "Le marteau", reprendre: "Reprendre", quitter: "Quitter", liste: "Commandes", suite: "Plus de commandes ↓",
    lignes: [["Déplacer le pointeur", "Viser"], ["Clic ou Entrée", "Prendre ce que tu vises"], ["Maintenir, puis relâcher", "Lever l’outil, puis frapper"], ["Retour arrière", "Rabaisser sans frapper"], ["F", "Retourner le marteau, face ou griffe"], ["Espace", "Lâcher"], ["Q", "Reposer l’outil à sa place"], ["Glisser dans le vide, ou flèches", "Tourner autour de l’établi"], ["Molette, pincement, + et −", "Rapprocher ou éloigner"], ["Clic droit glissé", "Tourner ce que tu tiens"], ["C", "Recentrer la vue"], ["R", "Tout remettre en place"], ["M", "Activer ou couper le son"], ["Échap", "Reprendre"]],
  };
  let ouvert = false, dialogue, reprendre, quitter, avant;
  const signaler = quoi => { if (quoi === "quitter") location.replace(location.pathname.startsWith("/ricochet/") ? "../" : "./sortie.html"); };
  function installer() {
    const hote = document.createElement("div"), cadre = hote.attachShadow({ mode: "open" });
    cadre.innerHTML = `<style>
      dialog{color:#33291f;background:#fbf7ef;border:0;border-left:6px solid #b4472e;box-sizing:border-box;width:min(540px,calc(100vw - 26px));max-height:calc(100vh - 26px);padding:22px 26px;border-radius:4px 16px 16px 4px;box-shadow:0 24px 80px #1d140a66;font:500 15px/1.35 "Avenir Next","Segoe UI Variable","Segoe UI",system-ui,sans-serif}
      dialog[open]{display:flex;flex-direction:column}dialog::backdrop{background:#2a1f1466}h1{font-size:24px;margin:0;letter-spacing:-.4px}header{display:flex;gap:10px;align-items:baseline;justify-content:space-between;font-size:13px;color:#6a5a48}small{font-size:inherit}#suite{color:#a03c26;font-weight:650;white-space:nowrap}
      dl{margin:14px 0 18px;overflow:auto;min-height:40px;overscroll-behavior:contain}dl div{display:grid;grid-template-columns:48% 1fr;gap:10px;padding:6px 0;border-top:1px solid #e4d9c6}dt{font-weight:650}dd{margin:0;color:#6a5a48}
      footer{display:flex;gap:12px}button{flex:1;min-height:42px;border:0;border-radius:9px;cursor:pointer;font:inherit;font-weight:650;color:#33291f;background:#e6dac6}button:first-child{color:#fff;background:#b4472e}button:focus-visible{outline:3px solid #2260b9;outline-offset:2px}</style>
      <dialog aria-labelledby="t"><h1 id="t"></h1><header><small></small><span id="suite" hidden></span></header><dl></dl><footer><button></button><button></button></footer></dialog>`;
    dialogue = cadre.querySelector("dialog"); cadre.querySelector("h1").textContent = L.pause; cadre.querySelector("small").textContent = L.nom; const dl = cadre.querySelector("dl"); dl.ariaLabel = L.liste;
    for (const [g, a] of L.lignes) { const d = document.createElement("div"), x = document.createElement("dt"), y = document.createElement("dd"); x.textContent = g; y.textContent = a; d.append(x, y); dl.append(d); }
    [reprendre, quitter] = cadre.querySelectorAll("button"); reprendre.textContent = L.reprendre; quitter.textContent = L.quitter; dialogue.querySelector("#suite").textContent = L.suite;
    { const l = dialogue.querySelector("dl"); l.addEventListener("scroll", indiquerSuite, { passive: true }); if (typeof ResizeObserver === "function") new ResizeObserver(indiquerSuite).observe(l); }
    reprendre.onclick = () => menu(false);
    quitter.onclick = () => signaler('quitter');
    dialogue.addEventListener("cancel", e => { e.preventDefault(); menu(false); }); document.body.append(hote);
  }
  // La liste se parcourt aussi au clavier, et une mention signale ce qui reste dessous.
  function indiquerSuite() { const l = dialogue.querySelector("dl"); dialogue.querySelector("#suite").hidden = !(l.scrollHeight > l.clientHeight + l.scrollTop + 1); }
  function parcourir(e) {
    const l = dialogue.querySelector("dl"), pas = Math.max(40, l.clientHeight - 40), d = { ArrowDown: 40, ArrowUp: -40, PageDown: pas, PageUp: -pas, Home: -1e6, End: 1e6 }[e.key];
    if (d) { e.preventDefault(); l.scrollTop += d; indiquerSuite(); }
  }
  function menu(oui = !ouvert) {
    if (ouvert === oui) return; if (!dialogue) installer(); ouvert = oui;
    if (oui) { avant = document.activeElement; dialogue.showModal(); dialogue.querySelector("dl").scrollTop = 0; indiquerSuite(); reprendre.focus(); } else { dialogue.close(); avant?.focus?.(); }
    dispatchEvent(new CustomEvent("ricochet-menu", { detail: oui }));
  }
  addEventListener("keydown", e => {
    if (e.key === "Escape") { e.preventDefault(); e.stopImmediatePropagation(); if (!e.repeat) menu(); }
    else if (ouvert) { e.stopImmediatePropagation(); if (e.key === "ArrowLeft" || e.key === "ArrowRight") (dialogue.getRootNode().activeElement === reprendre ? quitter : reprendre).focus(); else parcourir(e); }
  }, true);
  for (const t of ["pointerdown", "pointermove", "wheel"]) addEventListener(t, e => { if (ouvert && !e.composedPath().includes(dialogue)) e.stopImmediatePropagation(); }, { capture: true, passive: true });
  window.ricochetEntrees = { menu, anglais, get ouvert() { return ouvert; } };
})();
