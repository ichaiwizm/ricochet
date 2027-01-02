// La pause et la liste des commandes. Les touches de déplacement gardent leur position,
// leurs légendes suivent le clavier. Les mots viennent de langues/, un fichier par langue.
((p, signaler, musique) => {
  'use strict';
  if (top !== self || window.ricochetEntrees) return;
  const { t } = window.ricochetLangue;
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
    } else if (['ArrowDown', 'ArrowUp', 'PageDown', 'PageUp', 'Home', 'End'].includes(e.key)) {
      e.preventDefault();
      const pas = Math.max(40, liste.clientHeight - 40);
      if (e.key === 'Home') liste.scrollTop = 0;
      else if (e.key === 'End') liste.scrollTop = liste.scrollHeight;
      else liste.scrollTop += { ArrowDown:40, ArrowUp:-40, PageDown:pas, PageUp:-pas }[e.key];
      indiquerSuite();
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
    const souris = source === 'souris', pave = source === 'pave', selon = nom => t('pause.' + nom + (souris ? 'Souris' : pave ? 'Pave' : 'Inconnu'));
    const lignes = [], ajouter = (g, a) => lignes.push([g, a]);
    if (document.documentElement.dataset.activite !== 'observation' && document.documentElement.dataset.reprise !== 'true') {
      ajouter(lettres() ? positions.map(libelle).join('  ') : t('pause.marcheInconnue'), t('pause.courir'));
      ajouter(selon('regarder'), t('pause.regarder'));
      ajouter(t('pause.espace'), t('pause.sauter'));
      ajouter(t('pause.ouClic', { touche: libelle('KeyE') }), t('pause.attraper'));
      ajouter(t('pause.echap'), t('pause.reprendre'));
      return lignes;
    }
    ajouter(selon('tourner'), t('pause.tourner'));
    // Ici, la molette seule tourne la vue. Les boutons restent accessibles sur chaque clavier.
    ajouter(souris ? t('pause.boutonsZoomSouris') : clavier.has('Minus') && clavier.has('Equal')
      ? t('pause.boutonsZoomTouches', { moins: clavier.get('Minus'), plus: clavier.get('Equal') }) : t('pause.boutonsZoom'), t('pause.zoomer'));
    ajouter(t('pause.agir', { touche: libelle('KeyE') }), t('pause.arreter'));
    ajouter(t('pause.instant'), t('pause.contact'));
    ajouter(t('pause.curseur'), t('pause.choisir'));
    if (document.documentElement.dataset.activite !== 'observation') ajouter(libelle('KeyV'), t('pause.revenir'));
    ajouter(t('pause.passages'), t('pause.passage'));
    ajouter(libelle('KeyF'), t('pause.vitesse'));
    ajouter(libelle('KeyC'), t('pause.recentrer'));
    ajouter(libelle('KeyR'), t('pause.debut'));
    const son = libelle('KeyM');
    ajouter(son === ',' ? t('pause.virgule') : son, t('pause.son'));
    ajouter(t('pause.echap'), t('pause.reprendre'));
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
    if (dialogue.open) indiquerSuite();
  }
  function indiquerSuite() {
    const suite = dialogue.getRootNode().querySelector('#suite');
    suite.hidden = !(liste.scrollHeight > liste.clientHeight + liste.scrollTop + 1);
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
        header { display:flex; gap:8px; align-items:baseline; justify-content:space-between;
          font-size:13px; color:#526078; font-weight:550; margin-top:3px; }
        small { font-size:inherit; }
        #suite { color:#165da5; white-space:nowrap; }
        dl { margin:16px 0 20px; overflow:auto; min-height:40px; overscroll-behavior:contain; }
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
      <dialog aria-labelledby="titre"><h1 id="titre">${t('pause.titre')}</h1>
        <header><small></small><span id="suite" hidden>${t('pause.suite')}</span></header>
        <dl aria-label="${t('pause.commandes')}"></dl>
        <footer><button>${t('pause.reprendre')}</button><button>${t('pause.quitter')}</button></footer>
      </dialog>`;
    dialogue = cadre.querySelector('dialog'); liste = cadre.querySelector('dl');
    liste.addEventListener('scroll', indiquerSuite, {passive:true});
    if (typeof ResizeObserver === 'function') new ResizeObserver(indiquerSuite).observe(liste);
    cadre.querySelector('small').textContent = t('nom');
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
      dialogue.showModal(); liste.scrollTop = 0; indiquerSuite();
      reprendre.focus({preventScroll:true});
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

({page:"gestes-humains"}, signal=>{
  if(signal==="quitter")location.replace(location.pathname.startsWith("/ricochet/") ? "../" : "./sortie.html" + location.search);
},false);
