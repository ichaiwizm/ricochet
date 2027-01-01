// Ce programme accompagne toutes les pages du paquet sur les deux systèmes.
// Les touches de déplacement gardent leur position, leurs légendes suivent la langue.
((p, signaler, musique) => {
  'use strict';
  if (top !== self || window.ricochetEntrees) return;
  const positions = ['KeyW', 'KeyA', 'KeyS', 'KeyD'];
  const clavier = new Map(), libelle = c => clavier.get(c) || c.slice(3);
  let numero = 0, ouvert = false, dialogue, liste, avant, reprendre, quitter;
  let source = '', precision = false, derniereRoue = -Infinity;
  function profil(lettres, pointage = '') {
    if (lettres && [...lettres].length === 4) {
      ++numero;
      const valeurs = [...lettres.toUpperCase()];
      if (positions.some((c, i) => libelle(c) !== valeurs[i])) {
        clavier.delete('Digit6');
        positions.forEach((c, i) => clavier.set(c, valeurs[i]));
        dispatchEvent(new Event('ricochet-clavier'));
      }
    }
    if (pointage) { source = pointage; precision = true; }
    actualiser();
  }
  async function lireClavier() {
    const n = ++numero;
    try {
      const disposition = await navigator.keyboard?.getLayoutMap?.();
      if (!disposition || numero !== n) return;
      const avant = lettres();
      for (const [k,v] of disposition) if (v && [...v].length === 1) clavier.set(k, v.toUpperCase());
      if (avant !== lettres()) dispatchEvent(new Event('ricochet-clavier'));
      actualiser();
    } catch { /* Les pages locales de certains systèmes n’ont que le clavier de l’hôte. */ }
  }
  function lettres() { return positions.map(libelle).join(''); }
  function touche(e) {
    if (!e.metaKey && !e.altKey && !e.ctrlKey && !e.isComposing && e.key.length === 1 &&
        (e.code.startsWith('Key') || (e.code === 'Digit6' && !e.shiftKey))) {
      const lettre = e.key.toUpperCase();
      if (clavier.get(e.code) !== lettre) {
        if (e.code === 'KeyW' && lettre === 'Z' || e.code === 'KeyA' && lettre === 'Q') profil('ZQSD');
        else if (e.code === 'KeyW' && lettre === 'W' || e.code === 'KeyA' && lettre === 'A') profil('WASD');
        clavier.set(e.code, lettre);
        actualiser();
      }
    }
    if (e.key === 'Escape' || e.code === 'Escape') {
      e.preventDefault(); e.stopImmediatePropagation();
      if (!e.repeat) menu();
    } else if (ouvert) {
      e.stopImmediatePropagation();
      if (e.key === 'Tab' || e.key === 'ArrowLeft' || e.key === 'ArrowRight') {
        e.preventDefault();
        (dialogue.getRootNode().activeElement === reprendre ? quitter : reprendre).focus();
      } else if (e.key === 'Enter' || e.key === ' ') {
        e.preventDefault();
        if (!e.repeat) (dialogue.getRootNode().activeElement === quitter ? quitter : reprendre).click();
      }
    }
  }
  function molette(e) {
    if (e.ctrlKey || e.deltaX && !e.deltaY) return false;
    if (precision) return source === 'souris';
    if (e.deltaMode) return true;
    const d = Math.abs(e.deltaY);
    // Garder le même geste pendant toute l’inertie, y compris si son amplitude varie.
    const suite = e.timeStamp - derniereRoue < 110;
    derniereRoue = e.timeStamp;
    if (e.deltaX || !Number.isInteger(d)) return false;
    return suite && source ? source === 'souris' : d >= 48 || d === 4 && e.wheelDeltaY % 120 === 0;
  }
  function pointeur(type) {
    if (source !== type) { source = type; actualiser(); }
  }
  function indications() {
    const souris = source === 'souris', pave = source === 'pave';
    const zoom = souris ? 'Molette' : pave ? 'Pincement' : 'Pincement ou molette';
    const tourner = souris ? 'Glisser au clic droit' : pave ? 'Deux doigts' : 'Deux doigts ou clic droit';
    const lignes = [], ajouter = (g, a) => lignes.push([g, a]);
    if (p.page === 'gestes-humains') {
      const creation = document.documentElement.dataset.activite === 'observation';
      const visite = creation || document.documentElement.dataset.reprise === 'true';
      if (visite) {
        ajouter(souris ? 'Glisser' : 'Deux doigts ou glisser', 'Tourner autour du geste');
        ajouter('−  /  +', 'Éloigner ou rapprocher la vue');
        ajouter('Clic ou Espace', 'Arrêter le geste ou le reprendre');
        if (!creation) ajouter(libelle('KeyV'), 'Revenir au relais');
      } else {
        ajouter(lettres().split('').join('  '), 'Marcher');
        ajouter('Maj', 'Courir');
        ajouter(tourner, 'Orienter la vue');
        ajouter('←  ↑  ↓  →', 'Regarder autour de soi');
        ajouter('Clic, ' + libelle('KeyE') + ' ou Espace', 'Passer l’étui ou arrêter le geste');
        ajouter(libelle('KeyV'), 'Revoir un geste ou revenir au relais');
      }
      ajouter('1  à  5', 'Revoir un passage');
      ajouter(libelle('KeyF'), 'Ralenti ou vitesse normale');
      ajouter(libelle('KeyC'), 'Recentrer la vue');
      ajouter(libelle('KeyR'), visite ? 'Reprendre le geste au début' : 'Recommencer le relais');
      ajouter(libelle('KeyM'), 'Couper ou rétablir les sons');
    } else if (p.page === 'carton') {
      ajouter(lettres().split('').join('  '), 'Se déplacer');
      ajouter('Maj', 'Accélérer le déplacement');
      ajouter(tourner, 'Orienter la vue');
      ajouter('←  ↑  ↓  →', 'Regarder autour de soi');
      ajouter(zoom + ' ou + et −', 'Rapprocher ou éloigner');
      ajouter(libelle('KeyT') + '  /  ' + libelle('KeyC'), 'Changer de hauteur / Recentrer');
      const touches = window.__jeu?.visee?.choix?.map(f => f.touche) ?? [];
      const plage = touches.every((t, i) => Number(t) === i + 1);
      const chiffres = plage && touches.length > 1 ? '1 à ' + touches.length : touches.join(' · ');
      const six = clavier.get('Digit6');
      const maj = touches.includes('6') && (six ? six === '-' || six === '−' : lettres() === 'ZQSD');
      ajouter((chiffres || 'Chiffres') + (maj ? ' (Maj + 6)' : ''), 'Choisir un fléau');
      ajouter('Clic ou appui long', 'Déclencher ou charger');
      ajouter(libelle('KeyR') + '  /  ' + libelle('KeyP'), 'Reconstruire / Réglages');
    } else if (p.page === 'descente') {
      const ski = location.pathname.endsWith('/ski.html') || new URLSearchParams(location.search).get('run') === 'ski';
      const selection = document.querySelector('#start:not([hidden]):not(.load)')?.offsetWidth && document.querySelector('#s_go:not([hidden])');
      if (location.pathname.endsWith('/atelier.html')) {
        ajouter('Clic', 'Choisir la route et la planche');
        ajouter('Tab / Maj + Tab', 'Parcourir les choix');
        ajouter('Entrée', 'Valider le choix actif');
        ajouter('Rouler', 'Prendre le départ');
      } else if (location.pathname.endsWith('/ski.html') || selection) {
        ajouter('Clic', 'Sélectionner un parcours');
        ajouter('←  ↑  ↓  →', 'Choisir un tracé');
        if (selection && !ski) ajouter(libelle('KeyL'), 'Changer l’heure du jour');
        ajouter('Entrée ou Espace', 'Prendre le départ');
      } else {
        ajouter(lettres().split('').join('  '), ski ? 'Skier' : 'Piloter la planche');
        ajouter('←  →', 'Tourner');
        ajouter('↑', 'Se baisser pour accélérer');
        ajouter('↓ ou Espace', 'Déraper et ralentir');
        if (new URLSearchParams(location.search).get('nitro') === '1') ajouter('Maj', 'Utiliser la nitro');
        ajouter(libelle('KeyR'), 'Recommencer');
        ajouter('M', 'Activer ou couper le son');
        if (navigator.getGamepads?.().some(pad => pad?.connected)) ajouter('Stick gauche', 'Tourner');
      }
    } else {
      if (p.neuf) {
        ajouter('Clic', 'Choisir un outil');
        ajouter('Glisser', 'Utiliser l’outil sur le visage');
        ajouter('Survoler le visage', 'Rapprocher la vue');
      } else {
        ajouter('Glisser', 'Faire tourner la scène');
        ajouter(zoom, 'Rapprocher ou éloigner');
      }
      ajouter('C', p.neuf ? 'Remettre à neuf' : 'Recentrer');
      if (p.nuit) ajouter('N', 'Passer du jour à la nuit');
      if (musique) ajouter('M', 'Activer ou couper la musique');
    }
    ajouter('Échap', 'Reprendre');
    return lignes;
  }
  function actualiser() {
    if (!ouvert || !liste) return;
    liste.replaceChildren();
    for (const [geste, action] of indications()) {
      const ligne = document.createElement('div'), g = document.createElement('dt'), a = document.createElement('dd');
      g.textContent = geste; a.textContent = action;
      ligne.append(g, a); liste.append(ligne);
    }
  }
  function installer() {
    const hote = document.createElement('div');
    hote.id = 'ricochet-pause';
    const cadre = hote.attachShadow({ mode:'open' });
    cadre.innerHTML = `
      <style>
        dialog { color-scheme:light; color:#192437; background:#fbfcff; border:1px solid #fff;
          box-sizing:border-box; width:min(514px,calc(100vw - 26px)); max-height:calc(100vh - 26px);
          padding:24px 26px; border-radius:20px; box-shadow:0 24px 80px #0713274d;
          font: 500 15px/1.35 -apple-system,"Segoe UI Variable","Segoe UI",system-ui,sans-serif;
          letter-spacing:normal; text-align:left; cursor:default; overscroll-behavior:contain; }
        dialog[open] { display:flex; flex-direction:column; }
        dialog::backdrop { background:#09132877; }
        h1 { font-size:23px; margin:0; font-weight:680; letter-spacing:-.4px; }
        small { font-size:13px; color:#526078; display:block; font-weight:550; margin-top:3px; }
        dl { margin:16px 0 20px; overflow:auto; min-height:40px; }
        dl div { display:grid; grid-template-columns:45% 1fr; gap:8px; align-items:center;
          padding:8px 0; border-top:1px solid #e3e7ed; }
        dt { font-weight:620; white-space:pre-wrap; }
        dd { margin:0; color:#46566d; }
        footer { display:flex; gap:12px; }
        button { flex:1; height:42px; border-radius:10px; cursor:pointer; font:inherit;
          font-weight:600; color:#25334a; background:#e9edf4; border:none; }
        button:first-child { color:#fff; background:#1767c9; }
        button:hover { filter:brightness(.94); }
        button:focus-visible { outline:2px solid #2260b9; outline-offset:3px; }
        @media(max-height:600px),(max-width:440px) {
          dialog { padding:18px; font-size:14px; } dl { margin:10px 0 14px; } dl div { padding:5px 0; } }
      </style>
      <dialog aria-labelledby="titre"><h1 id="titre">En pause</h1><small></small>
        <dl aria-label="Commandes"></dl>
        <footer><button>Reprendre</button><button>Quitter</button></footer>
      </dialog>`;
    dialogue = cadre.querySelector('dialog'); liste = cadre.querySelector('dl');
    cadre.querySelector('small').textContent = p.nom || document.title;
    [reprendre, quitter] = cadre.querySelectorAll('button');
    reprendre.onclick = () => menu(false);
    quitter.onclick = () => signaler('quitter');
    for (const nom of ['click', 'pointerdown', 'pointermove', 'pointerup', 'mousedown', 'mousemove', 'mouseup', 'touchstart', 'touchend'])
      dialogue.addEventListener(nom, e => e.stopPropagation());
    dialogue.addEventListener('cancel', e => { e.preventDefault(); menu(false); });
    document.body.append(hote);
  }
  function menu(oui = !ouvert) {
    if (ouvert === oui) return;
    if (!document.body) { addEventListener('DOMContentLoaded', () => menu(oui), { once:true }); return; }
    if (!dialogue) installer();
    ouvert = oui;
    if (oui) {
      avant = document.activeElement;
      document.documentElement.classList.remove('ricochet-clavier');
      document.exitPointerLock?.();
      actualiser(); lireClavier();
      dialogue.showModal(); reprendre.focus({preventScroll:true});
    } else {
      dialogue.close(); avant?.focus?.({preventScroll:true});
    }
    dispatchEvent(new CustomEvent('ricochet-menu', {detail:oui}));
    signaler(oui ? 'menu' : 'jouer');
  }
  addEventListener('keydown', touche, true);
  addEventListener('wheel', e => {
    pointeur(molette(e) ? 'souris' : 'pave');
    if (ouvert) e.stopImmediatePropagation();
  }, {capture:true, passive:true});
  addEventListener('pointerdown', e => {
    if (e.pointerType === 'touch') pointeur('pave');
    else if (e.button === 1 || e.button === 2 && !precision) pointeur('souris');
  }, true);
  for (const type of ['pointerdown','pointermove','pointerup','mousedown','mouseup','mousemove','touchstart','touchend','touchmove','click','gesturestart','gesturechange','gestureend']) {
    addEventListener(type, e => {
      if (type === 'gesturestart') pointeur('pave');
      if (ouvert && e.composedPath().includes(dialogue)) return;
      if (ouvert) { e.preventDefault(); e.stopImmediatePropagation(); }
    }, {capture:true, passive:false});
  }
  addEventListener('gamepadconnected', actualiser);
  addEventListener('gamepaddisconnected', actualiser);
  navigator.keyboard?.addEventListener?.('layoutchange', lireClavier);
  addEventListener('focus', lireClavier);
  window.ricochetEntrees = { profil, menu, lettres, libelle, molette, get souris() { return source === 'souris'; }, get ouvert() { return ouvert; } };
  profil(p.lettres); lireClavier();
})

({page:"gestes-humains",nom:"Le relais des toits"}, signal=>{
  if(signal==="quitter")location.replace("/sortie.html");
},false);
