// La langue, la pause, les réglages et la liste des commandes.
(() => {
  "use strict";
  const choix = new URLSearchParams(location.search).get("lang"), anglais = choix === "en" || choix !== "fr" && !/^fr\b/i.test(navigator.language || "fr");
  document.documentElement.lang = anglais ? "en" : "fr"; document.title = anglais ? "Hush" : "Chut";
  const L = anglais ? {
    pause: "Paused", reprendre: "Resume", quitter: "Quit", liste: "Controls", suite: "More controls ↓", intensite: "Intensity", degres: ["Gentle", "Normal", "Terrible"], volume: "Volume", souris: "Mouse speed", tete: "Head movement",
    lignes: [["{m} or arrows", "Walk"], ["Mouse or trackpad", "Look"], ["Hold F or click", "Wind the lamp: it lights, and it can be heard"], ["E or Enter", "Open, take, read"], ["Hold Space", "Hold your breath"], ["C", "Crouch, or stand up"], ["Hold Shift", "Run"], ["H", "Where you are in the story"], ["Esc", "Resume"]],
  } : {
    pause: "En pause", reprendre: "Reprendre", quitter: "Quitter", liste: "Commandes", suite: "Plus de commandes ↓", intensite: "Intensité", degres: ["Douce", "Normale", "Terrible"], volume: "Volume", souris: "Vitesse de la souris", tete: "Mouvement de tête",
    lignes: [["{m} ou flèches", "Marcher"], ["Souris ou pavé tactile", "Regarder"], ["Maintenir F ou le clic", "Tourner la manivelle : elle éclaire, et elle s’entend"], ["E ou Entrée", "Ouvrir, prendre, lire"], ["Maintenir Espace", "Retenir ton souffle"], ["C", "T’accroupir ou te relever"], ["Maintenir Maj", "Courir"], ["H", "Où tu en es"], ["Échap", "Reprendre"]],
  };
  const CLE = "ricochet-chut-reglages", reglages = { intensite: 1, volume: .8, souris: 1, tete: true };
  try { const r = JSON.parse(localStorage.getItem(CLE)); if (r) for (const k in reglages) if (typeof r[k] === typeof reglages[k]) reglages[k] = r[k]; } catch {}
  let lettres = "WASD"; const lire = () => navigator.keyboard?.getLayoutMap?.().then(c => { const t = ["KeyW", "KeyA", "KeyS", "KeyD"].map(k => c.get(k)?.toUpperCase()).join(""); if (/^\S{4}$/.test(t)) lettres = t; }).catch(() => {}); if (!anglais) lettres = "ZQSD"; lire();
  let ouvert = false, dialogue, reprendre, quitter, fermeA = 0; const signaler = quoi => { if (quoi === "quitter") location.replace(location.pathname.startsWith("/ricochet/") ? "../" : "./sortie.html"); };
  const noter = () => { try { localStorage.setItem(CLE, JSON.stringify(reglages)); } catch {} dispatchEvent(new CustomEvent("chut-reglages")); };
  function installer() {
    const hote = document.createElement("div"), cadre = hote.attachShadow({ mode: "open" });
    cadre.innerHTML = `<style>
      dialog{color:#ece7d8;background:#0b0b0a;border:1px solid #ece7d8;box-sizing:border-box;width:min(620px,calc(100vw - 26px));max-height:calc(100vh - 26px);padding:26px 32px;font:400 16px/1.4 "Iowan Old Style","Palatino Linotype",Palatino,Georgia,serif}
      dialog[open]{display:flex;flex-direction:column}dialog::backdrop{background:#000a}h1{font-size:30px;font-weight:400;margin:0}header{display:flex;gap:14px;align-items:baseline;justify-content:space-between;margin:4px 0 0}.but{margin:0;color:#d9b52f;min-height:1.4em}#suite{color:#ece7d8;font-size:14px;white-space:nowrap}
      .defile{overflow:auto;overscroll-behavior:contain;margin:16px 0 18px;min-height:60px}label,.rang{display:flex;align-items:center;justify-content:space-between;gap:20px;padding:6px 0}input[type=range]{width:210px;accent-color:#d9b52f}input[type=checkbox]{width:20px;height:20px;accent-color:#d9b52f}
      .rang span{display:flex}.rang button{font:inherit;padding:4px 14px;color:#ece7d8;background:none;border:1px solid #ece7d866;margin-left:-1px;cursor:pointer}.rang button[aria-pressed=true]{color:#0b0b0a;background:#ece7d8}
      dl{margin:12px 0 0;border-top:1px solid #ece7d844;padding-top:8px}dl div{display:grid;grid-template-columns:40% 1fr;gap:14px;padding:4px 0}dt{color:#fff}dd{margin:0;color:#b9b4a6}
      footer{display:flex;gap:12px}footer button{flex:1;min-height:44px;border:1px solid #ece7d8;cursor:pointer;font:inherit;color:#ece7d8;background:none}footer button:first-child{color:#0b0b0a;background:#ece7d8}button:focus-visible,input:focus-visible{outline:2px solid #d9b52f;outline-offset:2px}
      @media(max-width:480px){.rang,label{flex-wrap:wrap;gap:4px 12px}}
      @media(max-height:520px){dialog{width:min(900px,calc(100vw - 20px));max-height:calc(100vh - 16px);padding:10px 18px;font-size:13.5px}h1{font-size:21px}.defile{margin:6px 0 8px}footer button{min-height:38px}}
      @media(max-height:520px) and (min-width:560px){.defile{display:grid;grid-template-columns:5fr 7fr;grid-template-rows:repeat(5,auto);align-content:start;column-gap:16px}.defile>*{grid-column:1}.defile>dl{grid-column:2;grid-row:1/7;margin:0;padding:0 0 0 14px;border-top:0;border-left:1px solid #ece7d844;font-size:12px;line-height:1.25;align-self:start}dl div{grid-template-columns:38% 1fr;gap:8px;padding:1px 0}label,.rang{flex-wrap:wrap;gap:2px 12px;padding:4px 0}input[type=range]{width:100%}.rang button{padding:3px 9px}}</style>
      <dialog aria-labelledby="t"><h1 id="t"></h1><header><p class="but"></p><span id="suite" hidden></span></header><div class="defile"><div class="rang"><b style="font-weight:400"></b><span></span></div><label><i style="font-style:normal"></i><input type="range" min="0" max="1" step=".05"></label><label><i style="font-style:normal"></i><input type="range" min=".3" max="2.5" step=".1"></label><label><i style="font-style:normal"></i><input type="checkbox"></label><dl></dl></div><footer><button></button><button></button></footer></dialog>`;
    dialogue = cadre.querySelector("dialog"); cadre.querySelector("h1").textContent = L.pause; cadre.querySelector(".rang b").textContent = L.intensite; cadre.querySelector("dl").ariaLabel = L.liste;
    const degres = L.degres.map((n, i) => { const b = document.createElement("button"); b.textContent = n; b.ariaPressed = reglages.intensite === i; b.onclick = () => { reglages.intensite = i; degres.forEach((x, j) => { x.ariaPressed = j === i; }); noter(); }; return b; }); cadre.querySelector(".rang span").append(...degres);
    const [v, s, t] = cadre.querySelectorAll("input"); [L.volume, L.souris, L.tete].forEach((n, i) => { cadre.querySelectorAll("label i")[i].textContent = n; });
    v.value = reglages.volume; s.value = reglages.souris; t.checked = reglages.tete; v.oninput = () => { reglages.volume = +v.value; noter(); }; s.oninput = () => { reglages.souris = +s.value; noter(); }; t.onchange = () => { reglages.tete = t.checked; noter(); };
    [reprendre, quitter] = cadre.querySelectorAll("footer button"); reprendre.textContent = L.reprendre; quitter.textContent = L.quitter; dialogue.querySelector("#suite").textContent = L.suite;
    { const l = dialogue.querySelector(".defile"); l.addEventListener("scroll", indiquerSuite, { passive: true }); if (typeof ResizeObserver === "function") new ResizeObserver(indiquerSuite).observe(l); }
    reprendre.onclick = () => menu(false);
    quitter.onclick = () => signaler('quitter');
    dialogue.addEventListener("cancel", e => { e.preventDefault(); menu(false); }); document.body.append(hote);
  }
  // La liste se parcourt aussi au clavier, et une mention signale ce qui reste dessous.
  function indiquerSuite() { const l = dialogue.querySelector(".defile"); dialogue.querySelector("#suite").hidden = !(l.scrollHeight > l.clientHeight + l.scrollTop + 1); }
  function parcourir(e) {
    const l = dialogue.querySelector(".defile"), pas = Math.max(40, l.clientHeight - 40), d = { ArrowDown: 40, ArrowUp: -40, PageDown: pas, PageUp: -pas, Home: -1e6, End: 1e6 }[e.key];
    if (d) { e.preventDefault(); l.scrollTop += d; indiquerSuite(); }
  }
  function menu(oui = !ouvert) {
    if (ouvert === oui) return; if (!dialogue) installer(); ouvert = oui;
    if (oui) {
      fermeA = performance.now(); const dl = dialogue.querySelector("dl"); dl.replaceChildren(...L.lignes.map(([g, a]) => { const l = document.createElement("div"), x = document.createElement("dt"), y = document.createElement("dd"); x.textContent = g.replace("{m}", [...lettres].join(" ")); y.textContent = a; l.append(x, y); return l; }));
      dialogue.querySelector(".but").textContent = window.ricochetEntrees.but?.() || ""; dialogue.showModal(); dialogue.querySelector(".defile").scrollTop = 0; indiquerSuite(); reprendre.focus();
    } else dialogue.close();
    dispatchEvent(new CustomEvent("ricochet-menu", { detail: oui }));
  }
  addEventListener("keydown", e => {
    // Échap libère aussi le pointeur : selon le navigateur, la même pression arrive une fois ou deux.
    if (e.key === "Escape") { e.preventDefault(); e.stopImmediatePropagation(); if (!e.repeat && !(ouvert && performance.now() - fermeA < 350)) menu(); }
    else if (ouvert) { e.stopImmediatePropagation(); const ici = dialogue.getRootNode().activeElement; if ((e.key === "ArrowLeft" || e.key === "ArrowRight") && (ici === reprendre || ici === quitter)) (ici === reprendre ? quitter : reprendre).focus(); else if (ici === reprendre || ici === quitter) parcourir(e); }
    else if (e.code === "KeyW" && /^[a-z]$/i.test(e.key)) lettres = e.key.toLowerCase() === "z" ? "ZQSD" : e.key.toLowerCase() === "w" ? "WASD" : lettres;
  }, true);
  for (const t of ["pointerdown", "pointermove", "wheel"]) addEventListener(t, e => { if (ouvert && !e.composedPath().includes(dialogue)) e.stopImmediatePropagation(); }, { capture: true, passive: true });
  window.ricochetEntrees = { menu, anglais, reglages, degres: L.degres, noter, get lettres() { return [...lettres].join(" "); }, get ouvert() { return ouvert; } };
})();
