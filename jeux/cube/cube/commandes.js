// Ce programme accompagne toutes les pages du paquet sur les deux systèmes.
// Les touches de déplacement gardent leur position, leurs légendes suivent la langue.
((p, signaler, musique) => {
  'use strict';
  if (top !== self || window.ricochetEntrees) return;
  const positions = ['KeyW', 'KeyA', 'KeyS', 'KeyD'];
  const clavier = new Map();
  const touchesDuMenu = new Set();
  // WebKit ne donne parfois que les quatre positions de marche. La touche reçue prime toujours.
  const libelle = c => clavier.get(c) || (c === 'KeyM' && lettres() === 'ZQSD' ? ',' : c.slice(3));
  let numero = 0, ouvert = false, dialogue, liste, avant, reprendre, quitter;
  let source = '', precision = false, derniereRoue = -Infinity;
  function profil(lettres, pointage, {six, precis = true, clavierRetire = false} = {}) {
    let relacher = clavierRetire;
    if (lettres && [...lettres].length === 4 && !lettres.includes('?')) {
      ++numero;
      const valeurs = [...lettres.toUpperCase()];
      if (positions.some((c, i) => clavier.get(c) !== valeurs[i])) {
        if (positions.some((c, i) => clavier.has(c) && clavier.get(c) !== valeurs[i])) clavier.clear();
        positions.forEach((c, i) => clavier.set(c, valeurs[i]));
        relacher = true;
      }
      if (six) clavier.set('Digit6', six);
    }
    // Un message de clavier seul conserve le dernier geste. Un profil vide le réinitialise.
    if (pointage !== undefined) {
      source = pointage === 'souris' || pointage === 'pave' ? pointage : '';
      precision = precis && !!source;
      if (!source) derniereRoue = -Infinity;
    }
    if (relacher) dispatchEvent(new Event('ricochet-clavier'));
    actualiser();
  }
  async function lireClavier(e) {
    const n = ++numero;
    try {
      const disposition = await navigator.keyboard?.getLayoutMap?.();
      if (!disposition || numero !== n) return;
      const avant = lettres();
      const touches = new Map();
      for (const [k,v] of disposition) if (v && [...v].length === 1) touches.set(k, v.toUpperCase());
      const changement = positions.some(c => touches.has(c) && clavier.has(c) && touches.get(c) !== clavier.get(c));
      // À l’ouverture du menu, la carte du navigateur peut encore décrire l’ancien clavier.
      if (!e && changement) return;
      if (changement || e?.type === 'layoutchange') clavier.clear();
      for (const [k,v] of touches) if (e || !clavier.has(k)) clavier.set(k, v);
      if (avant !== lettres()) dispatchEvent(new Event('ricochet-clavier'));
      actualiser();
    } catch { /* Les pages locales de certains systèmes n’ont que le clavier de l’hôte. */ }
  }
  function lettres() { return positions.every(c => clavier.has(c)) ? positions.map(c => clavier.get(c)).join('') : ''; }
  function touche(e) {
    const code = e.code || e.key;
    // Un nouvel appui est valable même si le relâchement précédent a eu lieu dans une autre fenêtre.
    if (!e.repeat) touchesDuMenu.delete(code);
    else if (!ouvert && touchesDuMenu.has(code)) {
      e.preventDefault(); e.stopImmediatePropagation(); return;
    }
    const combinaison = e.metaKey || e.altKey || e.ctrlKey || e.isComposing;
    if (!e.repeat && !combinaison && e.key.length === 1 &&
        (e.code.startsWith('Key') || e.code === 'Digit6') &&
        (!e.shiftKey || e.key.toLowerCase() !== e.key.toUpperCase())) {
      const lettre = e.key.toUpperCase();
      const nouveau = clavier.get(e.code) !== lettre;
      // Même une lettre déjà connue prime sur une lecture lancée avant cet appui.
      if (nouveau || e.code === 'Digit6' || e.code === 'KeyW' || e.code === 'KeyA') ++numero;
      if (nouveau) {
        if (e.code === 'KeyW' && lettre === 'Z' || e.code === 'KeyA' && lettre === 'Q') profil('ZQSD');
        else if (e.code === 'KeyW' && lettre === 'W' || e.code === 'KeyA' && lettre === 'A') profil('WASD');
        clavier.set(e.code, lettre);
        actualiser();
      }
    }
    const echap = e.key === 'Escape' || e.code === 'Escape';
    if (!ouvert && !echap) return;
    e.stopImmediatePropagation();
    if (!e.repeat) touchesDuMenu.add(code);
    const valider = e.key === 'Enter' || e.key === ' ';
    if (echap || valider) e.preventDefault();
    if (combinaison) return;
    if (echap) {
      if (!e.repeat) menu();
    } else if (e.key === 'Tab' || e.key === 'ArrowLeft' || e.key === 'ArrowRight') {
      e.preventDefault();
      if (touchesDuMenu.has(code)) (dialogue.getRootNode().activeElement === reprendre ? quitter : reprendre).focus();
    } else if (valider && !e.repeat) {
      (dialogue.getRootNode().activeElement === quitter ? quitter : reprendre).click();
    }
  }
  function molette(e) {
    const suite = e.timeStamp - derniereRoue < 110;
    derniereRoue = e.timeStamp;
    if (e.ctrlKey || e.deltaX && !e.deltaY) return false;
    if (precision) return source === 'souris';
    if (e.deltaMode) return true;
    const d = Math.abs(e.deltaY);
    // Garder le même geste pendant toute l’inertie, y compris si son amplitude varie.
    if (e.deltaX || !Number.isInteger(d)) return false;
    // Un cran explicite interrompt la série du pavé. Les pixels ambigus suivent son inertie.
    if ((d === 4 || d >= 48) && e.wheelDeltaY && e.wheelDeltaY % 120 === 0) return true;
    return suite && source ? source === 'souris' : d >= 48;
  }
  function pointeur(type) {
    // Un nouveau périphérique déduit du document ne porte pas la certitude du profil précédent.
    if (source !== type) { source = type; precision = false; actualiser(); }
  }
  function indications() {
    const souris = source === 'souris', pave = source === 'pave';
    const zoom = souris ? 'Molette' : pave ? 'Pincement' : 'Pincement ou molette';
    const tourner = souris ? 'Glisser au clic droit' : pave ? 'Deux doigts' : 'Deux doigts ou clic droit glissé';
    const disposition = lettres();
    const marche = disposition ? positions.map(libelle).join('  ') : 'ZQSD ou WASD';
    const lignes = [], ajouter = (g, a) => lignes.push([g, a]);
    if (p.page === 'gestes-humains') {
      const creation = document.documentElement.dataset.activite === 'observation';
      const visite = creation || document.documentElement.dataset.reprise === 'true';
      // Le jeu annonce la course qu’il connaît. Une galerie mise à jour peut
      // encore héberger une partie plus ancienne jusqu’au retour du joueur.
      if (!visite && document.documentElement.dataset.course === 'relais') {
        ajouter(marche, 'Se déplacer et courir automatiquement en avançant');
        ajouter(souris ? 'Glisser la souris' : pave ? 'Deux doigts' : 'Glisser la souris ou deux doigts', 'Regarder');
        ajouter('Espace', 'Sauter ou franchir');
        ajouter(libelle('KeyE') + ' ou clic', 'Glisser ou attraper');
        ajouter('Échap', 'Reprendre');
        return lignes;
      }
      const agir = 'Clic, ' + libelle('KeyE') + ' ou Espace';
      const regarder = souris ? 'Glisser ou flèches' : pave ? 'Deux doigts ou flèches' : 'Glisser, deux doigts ou flèches';
      if (visite) {
        ajouter(regarder, 'Tourner autour du geste');
        // Ici, la molette seule tourne la vue. Les boutons restent accessibles sur chaque clavier.
        const distance = clavier.has('Minus') && clavier.has('Equal')
          ? ' ou touches ' + clavier.get('Minus') + ' et ' + clavier.get('Equal') : '';
        ajouter('Boutons − et +' + (souris ? ' ou Ctrl + molette' : distance), 'Éloigner ou rapprocher la vue');
        ajouter(agir, 'Arrêter le geste ou le reprendre');
        ajouter('Appui ou Remise', 'Voir l’instant du contact');
        ajouter('Glisser le curseur', 'Arrêter le geste à l’instant choisi');
        if (!creation) ajouter(libelle('KeyV'), 'Revenir au relais');
      } else {
        ajouter(marche, 'Marcher');
        ajouter('Maj', 'Courir');
        ajouter(regarder, 'Orienter la vue');
        if (document.querySelector('#gestes .suite:not([hidden])')) ajouter(agir, 'Revoir le saut');
        else if (document.querySelector('#gestes .transport:not([hidden])')) ajouter(agir, 'Arrêter ou relancer la course d’Alma');
        else if (document.querySelector('#gestes .invitation:not([hidden])')) ajouter(agir, 'Prendre ou rendre l’étui face à Alma');
        ajouter(libelle('KeyV'), 'Revoir le dernier geste');
      }
      ajouter('1 à 5 en haut du clavier', 'Revoir un passage');
      ajouter(libelle('KeyF'), 'Ralenti ou vitesse normale');
      ajouter(libelle('KeyC'), visite ? 'Recentrer la vue' : 'Retrouver Alma');
      ajouter(libelle('KeyR'), visite ? 'Reprendre le geste au début' : 'Recommencer le relais');
      const son = libelle('KeyM');
      const musiqueDuLieu = creation && musique;
      ajouter(son === ',' ? 'Virgule' : son, musiqueDuLieu && son === 'M' ? 'Basculer les sons et la musique' : 'Couper ou rétablir les sons');
      if (musiqueDuLieu) ajouter(son === 'M' ? 'Bouton Musique' : 'M ou bouton Musique', 'Activer ou couper la musique');
    } else if (p.page === 'carton') {
      ajouter(marche, 'Se déplacer');
      ajouter('Maj', 'Accélérer le déplacement');
      ajouter(tourner, 'Orienter la vue');
      ajouter('←  ↑  ↓  →', 'Regarder autour de soi');
      ajouter(souris || pave ? zoom + ' ou + et −' : 'Pincement, molette ou + et −', 'Rapprocher ou éloigner');
      ajouter(libelle('KeyT') + '  /  ' + libelle('KeyC'), 'Changer de hauteur / Recentrer');
      const touches = window.__jeu?.visee?.choix?.map(f => f.touche) ?? [];
      const plage = touches.every((t, i) => Number(t) === i + 1);
      const chiffres = plage && touches.length > 1 ? '1 à ' + touches.length : touches.join(' · ');
      const six = clavier.get('Digit6');
      const maj = six ? six === '-' || six === '−' : disposition === 'ZQSD';
      const variante = maj ? ' (Maj + 6)' : !six && !disposition ? ' (Maj + 6 si la touche donne −)' : '';
      ajouter((chiffres || 'Chiffres') + (touches.includes('6') ? variante : ''), 'Choisir un fléau');
      ajouter('Clic ou appui long', 'Déclencher ou charger');
      if (window.__jeu?.regles?.mode !== 'accueil') ajouter(libelle('KeyR'), 'Reconstruire la ville');
      ajouter(libelle('KeyP') + ' ou Espace hors bouton', 'Ouvrir ou fermer les réglages');
    } else if (p.page === 'descente') {
      const options = new URLSearchParams(location.search + '&' + (location.hash || '').slice(1));
      const ski = location.pathname.endsWith('/ski.html') || options.get('run') === 'ski';
      const libre = options.get('run') === 'libre';
      const depart = document.querySelector('#start:not([hidden]):not(.gone)');
      const selection = depart && !depart.classList.contains('load') && document.querySelector('#s_go:not([hidden])');
      if (location.pathname.endsWith('/atelier.html')) {
        ajouter('Clic', 'Choisir la route et la planche');
        ajouter('Glisser sur la planche', 'Faire tourner la planche');
        ajouter('Tab / Maj + Tab', 'Parcourir les choix');
        ajouter('Entrée', 'Valider le choix actif');
        ajouter('Rouler', 'Prendre le départ');
      } else if (location.pathname.endsWith('/ski.html') || selection) {
        ajouter('Clic', 'Sélectionner un parcours');
        ajouter('←  ↑  ↓  →', 'Choisir un tracé');
        if (selection && !ski) ajouter(libelle('KeyL'), 'Changer l’heure du jour');
        ajouter('Entrée ou Espace', 'Prendre le départ');
      } else if (depart) {
        if (depart.classList.contains('libre')) ajouter('Coucher, Crépuscule ou Nuit', 'Choisir la lumière');
      } else {
        const pause = document.querySelector('#hold:not([hidden])');
        const arrivee = document.querySelector('#end:not(.off)');
        const demo = document.querySelector('#tip:not(.off)');
        const retour = ski ? 'Choisir une autre piste' : libre ? 'Revenir à l’atelier' : 'Choisir une autre route';
        const suspendre = libelle('KeyP'), quitterCourse = libelle('KeyN');
        if (pause) ajouter(suspendre + ' ou Espace', 'Reprendre la descente');
        else if (arrivee) ajouter('Entrée ou Espace', 'Repartir');
        else {
          ajouter(marche, ski ? 'Skier' : 'Piloter la planche');
          ajouter('←  →', 'Tourner');
          ajouter('↑', 'Se baisser pour accélérer');
          ajouter('↓ ou Espace', 'Déraper et ralentir');
          if (libre && (options.get('nitro') === '1' || options.get('genre') === 'fusee')) ajouter('Maj', 'Utiliser la nitro');
          if (navigator.getGamepads?.().some(pad => pad?.connected)) ajouter('Stick gauche', 'Tourner');
        }
        if (!pause) ajouter(suspendre, 'Mettre la descente en pause');
        ajouter(pause || arrivee || demo ? quitterCourse : suspendre + ' puis ' + quitterCourse, retour);
        ajouter('+ et −', 'Éclaircir ou assombrir');
        ajouter(libelle('KeyR'), 'Recommencer');
        if (!pause) ajouter('M', 'Activer ou couper le son');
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
      if (p.page === 'cube') ajouter('R', 'Revoir la construction');
      if (p.nuit) ajouter('N', 'Passer du jour à la nuit');
      if (musique) ajouter('M', 'Activer ou couper la musique');
    }
    ajouter('Échap', 'Reprendre');
    return lignes;
  }
  function actualiser() {
    if (p.page === 'gestes-humains') {
      // La touche du son peut être apprise en marchant. « ricochet-clavier » relâcherait les appuis.
      const son = document.querySelector('#gestes .coin button:last-child kbd');
      if (son && son.textContent !== libelle('KeyM')) son.textContent = libelle('KeyM');
    }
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
  addEventListener('keyup', e => {
    // Les appuis commencés en jeu gardent leur relâchement, même si le menu vient de s’ouvrir.
    if (touchesDuMenu.delete(e.code || e.key)) { e.preventDefault(); e.stopImmediatePropagation(); }
  }, true);
  addEventListener('wheel', e => {
    if (e.deltaX || e.deltaY) pointeur(molette(e) ? 'souris' : 'pave');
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
  addEventListener('blur', () => { derniereRoue = -Infinity; });
  addEventListener('focus', lireClavier);
  window.ricochetEntrees = { profil, menu, lettres, libelle, molette, lissageLeger: p.lissageLeger === true,
    get souris() { return source === 'souris'; }, get ouvert() { return ouvert; } };
  profil(p.lettres, p.pointage, p); lireClavier();
})

({page:"cube",nom:document.title,nuit:new URLSearchParams(location.search).get("rendu")==="trait"},signal=>{
  if(signal==="quitter")location.replace(location.pathname.startsWith("/ricochet/") ? "../" : "./sortie.html");
},false);
let nuit=false;
addEventListener("ricochet-menu",e=>window.__scene?.pause(e.detail));
addEventListener("keydown",e=>{
  if(e.repeat || e.altKey || e.ctrlKey || e.metaKey || window.ricochetEntrees.ouvert || !window.__scene)return;
  if(e.code==="KeyC")window.__scene.recentrer();
  if(e.code==="KeyN" && document.documentElement.dataset.rendu==="trait")window.__scene.nuit(nuit=!nuit);
  if(e.code==="KeyR")window.__scene.construire();
});
