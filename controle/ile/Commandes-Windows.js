// Exécuté par WebView2 avant les programmes des seules pages du paquet.
((parametres, avecMusique, lecture, entrees) => {
  'use strict';
  const p = parametres;
  if (top !== self || location.origin + '/' !== p.origine) return;

  const informer = etat => chrome.webview.postMessage(etat);
  entrees(p, informer, avecMusique);
  const interfaceJeu = window.ricochetEntrees;
  let pret = false, nuit = false, auRepos = false, fenetreInactive = false;
  let aide, commandes, boutonNuit, boutonMusique, oubli, oubliAide;
  function montrer() {
    if (!commandes || interfaceJeu.ouvert) return;
    commandes.classList.remove('discret');
    clearTimeout(oubli);
    oubli = setTimeout(() => commandes.classList.add('discret'), 3000);
  }
  function retirerAide() {
    clearTimeout(oubliAide);
    aide?.classList.add('discret');
  }
  function suspendre() {
    // Rendre la page visible ne redonne pas forcément le premier plan à la fenêtre.
    const oui = fenetreInactive || document.hidden;
    if (auRepos === oui) return;
    auRepos = oui;
    if (p.jeu) {
      if (oui && !interfaceJeu.ouvert) dispatchEvent(new Event('ricochet-pause'));
    } else if (pret) {
      window.__scene.pause(oui || interfaceJeu.ouvert);
    }
    if (!oui) montrer();
  }
  function changerNuit() {
    if (!p.nuit || !pret) return;
    nuit = !nuit;
    window.__scene.nuit(nuit);
    boutonNuit.textContent = nuit ? 'Jour' : 'Nuit';
    boutonNuit.title = nuit ? 'Retour au jour (N)' : 'Passer à la nuit (N)';
    retirerAide();
    montrer();
  }
  function recentrer() {
    if (!pret) return;
    window.__scene.recentrer();
    retirerAide();
    montrer();
  }
  function etatScene({ etat }) {
    if (etat === 'geste') return retirerAide();
    if (etat !== 'pret') return informer('erreur');
    pret = true;
    if (auRepos || interfaceJeu.ouvert) window.__scene.pause(true);
    if (commandes) afficherActions();
    informer('pret');
  }
  function afficherActions() {
    commandes.querySelectorAll('button').forEach(b => { b.hidden = false; });
    aide.hidden = false;
    clearTimeout(oubliAide);
    oubliAide = setTimeout(retirerAide, 9000);
    montrer();
  }

  // Les scènes existantes parlent à cette même interface sur les deux appareils.
  if (!p.jeu) window.webkit = { messageHandlers: { ricochet: { postMessage: etatScene } } };
  const observer = new MutationObserver(() => {
    if (!document.documentElement) return;
    document.documentElement.classList.add('ricochet');
    observer.disconnect();
  });
  if (document.documentElement) document.documentElement.classList.add('ricochet');
  else observer.observe(document, { childList: true });

  addEventListener('error', e => {
    if (e.target?.tagName === 'SCRIPT' || (!p.jeu && !pret && e.error)) informer('erreur');
  }, true);
  addEventListener('webglcontextlost', () => informer('perte'), true);
  addEventListener('ricochet-menu', e => {
    if (!p.jeu && pret) window.__scene.pause(e.detail || auRepos);
    if (e.detail) { retirerAide(); commandes?.classList.add('discret'); }
    else montrer();
  });
  addEventListener('visibilitychange', suspendre);
  chrome.webview.addEventListener('message', e => {
    if (e.data === 'menu') interfaceJeu.menu();
    // WebView2 reçoit aussi des gestes directement, sans passer par la fenêtre parente.
    else if (e.data?.lettres || e.data?.pointage !== undefined)
      interfaceJeu.profil(e.data.lettres, e.data.pointage, {six:e.data.six, precis:false, clavierRetire:e.data.clavierRetire});
    else if (e.data === 'pause' || e.data === 'reprendre') {
      fenetreInactive = e.data === 'pause';
      suspendre();
    }
    if (boutonMusique && (e.data === 'joue' || e.data === 'muet')) {
      boutonMusique.setAttribute('aria-pressed', e.data === 'joue');
      montrer();
    }
  });
  const touchesDesBoutons = new Set();
  function surBouton(e) {
    if (e.key !== 'Enter' && e.key !== ' ') return false;
    const code = e.code || e.key;
    if (e.type === 'keyup') {
      if (!touchesDesBoutons.delete(code)) return false;
    } else {
      const surCommande = commandes && e.composedPath().includes(commandes);
      if (!e.repeat) {
        if (surCommande) touchesDesBoutons.add(code);
        else touchesDesBoutons.delete(code);
      }
      if (!surCommande && !touchesDesBoutons.has(code)) return false;
    }
    // Garder l’activation native du bouton sans transmettre la même touche à la scène.
    e.stopImmediatePropagation();
    if (e.ctrlKey || e.metaKey || e.altKey || e.repeat || e.isComposing) e.preventDefault();
    return true;
  }
  addEventListener('keyup', surBouton, true);
  addEventListener('keydown', e => {
    if (surBouton(e) || e.ctrlKey || e.metaKey || e.altKey || e.repeat || e.isComposing) return;
    if (p.jeu) {
      if (!commandes?.matches(':hover') && !['Tab', 'Shift'].includes(e.key)) {
        document.documentElement.classList.add('ricochet-clavier');
        commandes?.classList.add('discret');
      }
    } else if (e.key.toLowerCase() === 'c') {
      // L’observation reconnaît également la position physique du C.
      if (pret && p.page === 'gestes-humains' && e.code === 'KeyC') e.stopImmediatePropagation();
      recentrer();
    } else if (e.key.toLowerCase() === 'm' && avecMusique && pret) {
      informer('musique');
    } else if (e.key.toLowerCase() === 'n') {
      changerNuit();
    }
  }, true);
  addEventListener('pointermove', () => {
    document.documentElement.classList.remove('ricochet-clavier');
    montrer();
  }, { passive: true });

  function installer() {
    const racine = document.createElement('div');
    racine.id = 'ricochet-commandes';
    racine.style.cssText = 'position:fixed;inset:0;pointer-events:none;z-index:2147483647';
    const cadre = racine.attachShadow({ mode: 'open' });
    const css = document.createElement('style');
    css.textContent = `
      :host { font: 600 14px/1.35 "Segoe UI Variable", "Segoe UI", system-ui, sans-serif; color: #16212b; }
      nav { display:flex; gap:8px; position:absolute; top:16px; left:16px; right:16px; align-items:center; }
      button,p { display:flex; gap:7px; align-items:center; padding:0 15px; min-height:36px;
        border:1px solid #ffffffac; border-radius:20px; box-shadow:0 2px 8px #0e162626,0 1px 2px #0e16261a;
        color:inherit; font:inherit; background:#f6f7facf; backdrop-filter:blur(19px) saturate(1.25); }
      button[hidden],p[hidden] {display:none}
      button { cursor:pointer; pointer-events:auto; transition:background .16s,transform .15s; }
      button:first-child { margin-right:auto; padding-left:12px; }
      button:first-child::before { content:''; width:7px; height:7px; transform:rotate(45deg);
        border-bottom:1.75px solid currentColor; border-left:1.75px solid currentColor; }
      button:hover { background:#fff; }
      button[aria-pressed="true"] { background:#1568a5; color:white; }
      button:focus-visible { outline:3px solid #1770b0; outline-offset:3px; }
      button:active { transform:scale(.97); }
      p { position:absolute; bottom:22px; left:50%; translate:-50%; margin:0; text-align:center;
        font-weight:500; width:max-content; max-width:calc(100% - 70px); padding:7px 17px; box-sizing:border-box; }
      nav,p { transition:opacity .25s; }
      .discret:not(:hover):not(:focus-within) { opacity:0; }
      .discret:not(:hover):not(:focus-within) button { pointer-events:none; }
      @media (prefers-color-scheme:dark) {
        :host { color:#f8f9fe; }
        button,p { background:#1b222ad9; border-color:#ffffff30; }
        button:hover { background:#333b45; }
      }
      @media(prefers-reduced-motion:reduce) { button,nav,p { transition:none; } }
      @media(max-width:500px) { nav { gap:5px; inset:10px 10px auto; } button { padding:0 10px; font-size:12px; } }
    `;
    cadre.append(css);
    commandes = document.createElement('nav');
    const anglais = p.langue === 'en';
    commandes.setAttribute('aria-label', anglais ? 'Ricochet controls' : 'Commandes de Ricochet');
    cadre.append(commandes);
    function bouton(texte, titre, action, cache = false) {
      const b = document.createElement('button');
      b.type = 'button';
      b.textContent = texte; b.title = titre; b.hidden = cache;
      b.addEventListener('pointerdown', e => e.preventDefault());
      b.onclick = action;
      commandes.append(b);
      return b;
    }
    bouton(anglais ? 'Esc · Menu' : 'Échap · Menu',
      anglais ? 'Controls and return to the gallery' : 'Commandes et retour à la galerie',
      () => interfaceJeu.menu(true));
    if (!p.jeu) {
      bouton(p.neuf ? 'Remettre à neuf' : 'Recentrer', p.neuf ? 'Remettre à neuf (C)' : 'Recentrer (C)', recentrer, true);
      if (p.nuit) boutonNuit = bouton('Nuit', 'Passer à la nuit (N)', changerNuit, true);
      if (avecMusique) {
        boutonMusique = bouton('Musique', 'Activer ou couper la musique (M)', () => informer('musique'), true);
        boutonMusique.setAttribute('aria-pressed', lecture);
      }
      aide = document.createElement('p');
      aide.textContent = p.aide;
      aide.hidden = true;
      cadre.append(aide);
      if (pret) afficherActions();
    } else {
      const style = document.createElement('style');
      style.textContent = '.ricochet-clavier,.ricochet-clavier * { cursor:none!important }';
      document.head.append(style);
      // Seules les pages qui utilisent effectivement WebGPU peuvent en signaler l’absence.
      const erreur = document.getElementById('msg');
      if (erreur) {
        const verifier = () => {
          if (!window.GPUERR) return;
          informer(/WebGPU|graphics adapter/i.test(window.GPUERR) ? 'sans-gpu' : 'erreur');
        };
        new MutationObserver(verifier).observe(erreur, { childList:true, subtree:true, attributes:true });
        verifier();
      }
    }
    document.body.append(racine);
    montrer();
  }
  addEventListener('DOMContentLoaded', installer, { once: true });
})
