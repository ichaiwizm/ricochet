// La langue, la pause, les réglages et la liste des commandes.
(() => {
  "use strict";
  const choix = new URLSearchParams(location.search).get("lang"), anglais = choix === "en" || choix !== "fr" && !/^fr\b/i.test(navigator.language || "fr");
  document.documentElement.lang = anglais ? "en" : "fr"; document.title = anglais ? "The Convoy" : "Le convoi";
  const L = anglais ? {
    pause: "Paused", reprendre: "Resume", quitter: "Quit", liste: "Controls", volume: "Volume", souris: "Mouse speed",
    lignes: [["{m}", "Move"], ["Mouse or trackpad", "Look"], ["Click or E", "Fire"], ["Right click, or V", "Aim; V keeps aiming until you press it again"], ["Wheel, + or −", "Zoom the scope"], ["Arrows", "In the scope: adjust for height and wind. Elsewhere: look"], ["B", "Binoculars"], ["Shift", "Run; in the scope, hold your breath"], ["Space", "Jump, climb"], ["C, X", "Crouch, lie down"], ["R, H", "Reload, heal"], ["1 to 5", "Choose a weapon"], ["Esc", "Resume"]],
  } : {
    pause: "En pause", reprendre: "Reprendre", quitter: "Quitter", liste: "Commandes", volume: "Volume", souris: "Vitesse de la souris",
    lignes: [["{m}", "Te déplacer"], ["Souris ou pavé tactile", "Regarder"], ["Clic ou E", "Tirer"], ["Clic droit, ou V", "Viser ; V garde la visée jusqu’au prochain appui"], ["Molette, + ou −", "Grossir dans la lunette"], ["Flèches", "Dans la lunette : corriger la hauteur et le vent. Ailleurs : regarder"], ["B", "Jumelles"], ["Maj", "Courir ; dans la lunette, retenir ton souffle"], ["Espace", "Sauter, grimper"], ["C, X", "T’accroupir, te coucher"], ["R, H", "Recharger, te soigner"], ["1 à 5", "Choisir une arme"], ["Échap", "Reprendre"]],
  };
  const CLE = "ricochet-convoi-reglages", reglages = { volume: .8, souris: 1 };
  try { const r = JSON.parse(localStorage.getItem(CLE)); if (r) for (const k in reglages) if (typeof r[k] === typeof reglages[k]) reglages[k] = r[k]; } catch {}
  let lettres = "WASD"; const lire = () => navigator.keyboard?.getLayoutMap?.().then(c => { const t = ["KeyW", "KeyA", "KeyS", "KeyD"].map(k => c.get(k)?.toUpperCase()).join(""); if (/^\S{4}$/.test(t)) lettres = t; }).catch(() => {}); if (!anglais) lettres = "ZQSD"; lire();
  let ouvert = false, dialogue, reprendre, quitter, fermeA = 0; const signaler = quoi => { if (quoi === "quitter") location.replace(location.pathname.startsWith("/ricochet/") ? "../" : "./sortie.html"); };
  const noter = () => { try { localStorage.setItem(CLE, JSON.stringify(reglages)); } catch {} dispatchEvent(new CustomEvent("convoi-reglages")); };
  function installer() {
    const hote = document.createElement("div"), cadre = hote.attachShadow({ mode: "open" });
    cadre.innerHTML = `<style>
      dialog{color:#fdf8ea;background:#1b2c3df2;border:0;border-radius:10px;box-sizing:border-box;width:min(640px,calc(100vw - 26px));max-height:calc(100vh - 26px);padding:26px 32px;font:500 16px/1.4 "Avenir Next","Segoe UI",Seravek,Ubuntu,Calibri,sans-serif}
      dialog[open]{display:flex;flex-direction:column}dialog::backdrop{background:#1b2c3d77}h1{font-size:30px;font-weight:600;margin:0}.but{margin:4px 0 0;color:#ffe9a8;min-height:1.4em}
      .defile{overflow:auto;margin:16px 0 18px;min-height:60px}label,.rang{display:flex;align-items:center;justify-content:space-between;gap:20px;padding:6px 0}input[type=range]{width:210px;accent-color:#ffe9a8}input[type=checkbox]{width:20px;height:20px;accent-color:#ffe9a8}
      
      dl{margin:12px 0 0;border-top:1px solid #fdf8ea44;padding-top:8px}dl div{display:grid;grid-template-columns:40% 1fr;gap:14px;padding:4px 0}dt{color:#fff}dd{margin:0;color:#fdf8eacc}
      footer{display:flex;gap:12px}footer button{flex:1;min-height:44px;border:1px solid #fdf8ea;cursor:pointer;font:inherit;color:#fdf8ea;background:none}footer button:first-child{color:#22303d;background:#fdf8ea}button:focus-visible,input:focus-visible{outline:2px solid #ffe9a8;outline-offset:2px}
      @media(max-height:520px){dialog{width:min(900px,calc(100vw - 20px));max-height:calc(100vh - 16px);padding:10px 18px;font-size:13.5px}h1{font-size:21px}.defile{margin:6px 0 8px}footer button{min-height:38px}}
      @media(max-height:520px) and (min-width:560px){.defile{display:grid;grid-template-columns:5fr 7fr;grid-template-rows:repeat(5,auto);align-content:start;column-gap:16px}.defile>*{grid-column:1}.defile>dl{grid-column:2;grid-row:1/7;margin:0;padding:0 0 0 14px;border-top:0;border-left:1px solid #fdf8ea44;font-size:12px;line-height:1.25;align-self:start}dl div{grid-template-columns:38% 1fr;gap:8px;padding:1px 0}label,.rang{flex-wrap:wrap;gap:2px 12px;padding:4px 0}input[type=range]{width:100%}.rang button{padding:3px 9px}}</style>
      <dialog aria-labelledby="t"><h1 id="t"></h1><p class="but"></p><div class="defile"><label><i style="font-style:normal"></i><input type="range" min="0" max="1" step=".05"></label><label><i style="font-style:normal"></i><input type="range" min=".3" max="2.5" step=".1"></label><dl></dl></div><footer><button></button><button></button></footer></dialog>`;
    dialogue = cadre.querySelector("dialog"); cadre.querySelector("h1").textContent = L.pause; cadre.querySelector("dl").ariaLabel = L.liste;
    const [v, s] = cadre.querySelectorAll("input"); [L.volume, L.souris].forEach((n, i) => { cadre.querySelectorAll("label i")[i].textContent = n; });
    v.value = reglages.volume; s.value = reglages.souris; v.oninput = () => { reglages.volume = +v.value; noter(); }; s.oninput = () => { reglages.souris = +s.value; noter(); };
    [reprendre, quitter] = cadre.querySelectorAll("footer button"); reprendre.textContent = L.reprendre; quitter.textContent = L.quitter;
    reprendre.onclick = () => menu(false);
    quitter.onclick = () => signaler('quitter');
    dialogue.addEventListener("cancel", e => { e.preventDefault(); menu(false); }); document.body.append(hote);
  }
  function menu(oui = !ouvert) {
    if (ouvert === oui) return; if (!dialogue) installer(); ouvert = oui;
    if (oui) {
      fermeA = performance.now(); const dl = dialogue.querySelector("dl"); dl.replaceChildren(...L.lignes.map(([g, a]) => { const l = document.createElement("div"), x = document.createElement("dt"), y = document.createElement("dd"); x.textContent = g.replace("{m}", [...lettres].join(" ")); y.textContent = a; l.append(x, y); return l; }));
      dialogue.querySelector(".but").textContent = window.ricochetEntrees.but?.() || ""; dialogue.showModal(); reprendre.focus();
    } else dialogue.close();
    dispatchEvent(new CustomEvent("ricochet-menu", { detail: oui }));
  }
  addEventListener("keydown", e => {
    // Échap libère aussi le pointeur : selon le navigateur, la même pression arrive une fois ou deux.
    if (e.key === "Escape") { e.preventDefault(); e.stopImmediatePropagation(); if (!e.repeat && !(ouvert && performance.now() - fermeA < 350)) menu(); }
    else if (ouvert) { e.stopImmediatePropagation(); const ici = dialogue.getRootNode().activeElement; if ((e.key === "ArrowLeft" || e.key === "ArrowRight") && (ici === reprendre || ici === quitter)) (ici === reprendre ? quitter : reprendre).focus(); }
    else if (e.code === "KeyW" && /^[a-z]$/i.test(e.key)) lettres = e.key.toLowerCase() === "z" ? "ZQSD" : e.key.toLowerCase() === "w" ? "WASD" : lettres;
  }, true);
  for (const t of ["pointerdown", "pointermove", "wheel"]) addEventListener(t, e => { if (ouvert && !e.composedPath().includes(dialogue)) e.stopImmediatePropagation(); }, { capture: true, passive: true });
  window.ricochetEntrees = { menu, anglais, reglages, noter, get lettres() { return [...lettres].join(" "); }, get ouvert() { return ouvert; } };
})();
