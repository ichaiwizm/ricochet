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
  const termesJeu = {" ou clic":" or click"," ou flèches":" or arrows"," ou flèches    ·    Maj pour courir    ·    Tab pour libérer le pointeur":" or arrows to walk    ·    Shift to run    ·    Tab to release the pointer"," ou flèches pour marcher · ":" or arrows to walk · "," ou ⌫":" or ⌫"," pour regarder · Échap pour les commandes":" to look · Esc for controls"," pour zoomer    ·    Entrée pour descendre":" to zoom    ·    Enter to walk","+ et −":"+ and −","+ et − ou défilement":"+ and − or scroll","1 à 5 en haut du clavier":"1–5 on the number row","Accélérer le déplacement":"Move faster","Activer ou couper la musique":"Toggle music","Alt et glisser":"Alt and drag","Appui ou Remise":"Contact or Handover","Arrêter le geste ou le reprendre":"Pause or resume the action","Arrêter le geste à l’instant choisi":"Pause the action at that point","Arrêter ou relancer la course d’Alma":"Pause or resume Alma’s run","Basculer les sons et la musique":"Toggle sound and music","Bouger la souris":"Move the mouse","Bouton Musique":"Music button","Changer de hauteur / Recentrer":"Change height / Center the view","Chiffres":"Number keys","Choisir un fléau":"Choose a disaster","Clic":"Click","Clic droit et glisser":"Right-drag","Clic ou E":"Click or E","Clic ou appui long":"Click or hold","Clic sur l’eau ou le sable":"Click the water or sand","Clic sur un objet":"Click an object","Clic, E ou Entrée":"Click, E or Enter","Clic, E ou Entrée pour monter":"Click, E or Enter to get on","Clic, E, Entrée ou Retour arrière":"Click, E, Enter or Backspace","Cliquer et glisser":"Click and drag","Col de braise":"Ember Pass","Commandes":"Controls","Continuer la conversation":"Continue the conversation","Continuer ou saluer à la fin":"Continue, or say goodbye at the end","Couper la musique":"Mute music","Couper la musique  (M)":"Mute music  (M)","Couper ou rétablir les sons":"Mute or unmute","Courir":"Run","Descendre ici":"Walk here","Descendre à pied":"Walk around","Deux doigts":"Two fingers","Deux doigts ou + et −":"Two fingers or + and −","Deux doigts ou clic droit glissé":"Two fingers or right-drag","Deux doigts ou flèches":"Two fingers or arrows","Double clic":"Double-click","Double-clic":"Double-click","Déclencher ou charger":"Launch or charge","Déplacer la vue":"Pan the view","Déplacer le pointeur":"Move the pointer","En pause":"Paused","Entrée":"Enter","Entrée ou double clic":"Enter or double-click","Espace":"Space","Explorer à pied":"Walk around","F1 ou H":"F1 or H","Faire le geste proposé":"Perform the suggested action","Faire tourner le lieu":"Rotate the model","Fermer le livre":"Close the book","Feuilleter le livre":"Turn the page","Feuilleter ou fermer à la fin":"Turn the page or close at the end","Flèches":"Arrow keys","Flèches gauche et droite":"Left and right arrows","Flèches ou ":"Arrows or ","Freiner et descendre du vélo":"Brake and get off the bike","Glisse pour tourner    ·    ":"Drag to rotate    ·    ","Glisse pour tourner · Entrée pour reprendre la promenade · Échap pour les commandes":"Drag to rotate · Enter to resume the walk · Esc for controls","Glisser":"Drag","Glisser au clic droit":"Right-drag","Glisser hors du voilier":"Drag outside the boat","Glisser la souris":"Drag the mouse","Glisser la souris ou deux doigts":"Drag or use two fingers","Glisser le curseur":"Drag the slider","Glisser ou attraper":"Slide or catch","Glisser ou flèches":"Drag or use arrows","Glisser un doigt":"Slide one finger","Glisser, deux doigts ou flèches":"Drag, two fingers or arrows","Interagir":"Interact","Le faire réagir":"Make it react","Le marteau":"The Hammer","Le relais des toits":"The Rooftop Relay","Le salon de soin":"The Spa","Lever ou baisser le voilier tenu":"Raise or lower the boat","Libérer le pointeur":"Release the pointer","Lâcher le voilier":"Let go of the boat","L’averse des bains":"Downpour at the Baths","L’île-cube":"The Cube Island","M ou bouton Musique":"M or Music button","Maj":"Shift","Maj + 6":"Shift + 6","Maj maintenu":"Hold Shift","Marcher":"Walk","Marcher vite":"Walk faster","Molette":"Scroll wheel","Molette ou + et −":"Scroll or + and −","Monter près du vélo":"Get on when next to the bike","Musique":"Music","Musique activée":"Music on","Musique coupée":"Music off","Orienter la vue":"Rotate the view","Ouvrir ou fermer les réglages":"Open or close settings","Page précédente":"Previous page","Pavé tactile":"Trackpad","Perles jumelles":"Twin Pearls","Pincement":"Pinch","Pincement ou + et −":"Pinch or + and −","Pincement ou molette":"Pinch or scroll","Pincement, molette ou + et −":"Pinch, scroll or + and −","Pincer":"Pinch","Pincer ou + et −":"Pinch or + and −","Pincer ou molette":"Pinch or scroll","Pincer ou molette ou + et −":"Pinch, scroll or + and −","Prendre le bateau":"Grab the boat","Prendre ou rendre l’étui face à Alma":"Pick up or return the case facing Alma","Près du vélo":"Next to the bike","Pédaler, tourner et freiner":"Pedal, steer and brake","Quitter":"Quit","Ralenti ou vitesse normale":"Slow motion or normal speed","Rapprocher ou éloigner":"Zoom in or out","Recentrer la vue":"Center the view","Recommencer le relais":"Restart the relay","Reconstruire la ville":"Rebuild the city","Reculer après l’arrêt":"Back up once stopped","Regarder":"Look around","Regarder autour de soi":"Look around","Relire la phrase":"Previous line","Relire ou continuer":"Previous line or continue","Relâcher le clic ou ⌫":"Release or ⌫","Relâcher ou Retour arrière":"Release or Backspace","Reprendre":"Resume","Reprendre la promenade":"Resume walking","Reprendre le contrôle de la vue":"Resume looking around","Reprendre le geste au début":"Replay the action","Retour arrière":"Backspace","Retour arrière pour fermer":"Backspace to close","Retour à la galerie • Accueil avec ⌘1":"Back to the gallery • Home with ⌘1","Retourner à la galerie":"Back to gallery","Retrouver Alma":"Find Alma","Revenir au relais":"Back to the relay","Revoir le dernier geste":"Replay the last action","Revoir le saut":"Replay the jump","Revoir les conseils":"Show tips again","Revoir un passage":"Replay a section","Sauter ou franchir":"Jump or vault","Se déplacer":"Move","Se déplacer et courir automatiquement en avançant":"Move, run automatically when going forward","Se relever ou remonter si déjà debout":"Stand up, or go back up if standing","Soulever le bateau tenu":"Lift the boat","Souris":"Mouse","Souris ou pavé tactile":"Mouse or trackpad","Souris ou un doigt sur le pavé tactile":"Mouse or one finger on trackpad","Tab pour reprendre le contrôle de la vue":"Tab to control the view again","Terminer la conversation":"End the conversation","Tirer le voilier":"Pull the boat","Tirer le voilier en marchant":"Pull the boat as you walk","Toucher ce que tu vises":"Touch what you aim at","Tourner autour du geste":"Rotate around the action","Tourner la maquette":"Rotate the model","Tourner la vue":"Rotate the view","Tourner les pages":"Turn pages","Tourner sans cliquer":"Rotate without clicking","Virgule":"Comma","Viser au centre et garder le clic":"Aim at the center and hold","Viser et maintenir le clic":"Aim, click and hold","Voir l’instant du contact":"Show the point of contact","Y tirer le bateau":"Pull the boat there","ZQSD ou WASD":"WASD or ZQSD","Zoomer":"Zoom","clic":"click","pour continuer":"to continue","pour refermer":"to close","pour saluer":"to say goodbye","pour tourner la page":"to turn the page","Échap":"Esc","Écouter la musique":"Play music","Écouter la musique  (M)":"Play music  (M)","Éloigner ou rapprocher la vue":"Zoom out or in","↓ maintenue":"Hold ↓","⌥ et glisser":"⌥ and drag"};
// Ce complément partage le menu des deux lecteurs. Il ne fait aucune entrée-sortie.
// Le jeu annonce sa fin avant l'ouverture de la pause, qui garde les mêmes deux boutons.
function commandeAnglaise(geste) {
  // Les lettres viennent de la disposition physique. Seuls les mots qui les accompagnent changent.
  if (Object.hasOwn(termesJeu, geste)) return termesJeu[geste];
  if (geste.startsWith('Boutons − et +')) {
    return geste.replace('Boutons − et +', '− and + buttons')
      .replace(' ou Ctrl + molette', ' or Ctrl + scroll')
      .replace(' ou touches ', ' or keys ').replace(' et ', ' and ');
  }
  return geste.replace(/^1 à (\d+)/, '1–$1')
    .replace(' (Maj + 6 si la touche donne −)', ' (Shift + 6 if the key types −)')
    .replace(' (Maj + 6)', ' (Shift + 6)')
    .replace(/^Clic, /, 'Click, ').replace(' ou Espace hors bouton', ' or Space off buttons')
    .replace(/ ou Espace$/, ' or Space').replace(/ ou clic$/, ' or click');
}

// Le premier conseil et la pause reprennent le même périphérique, y compris
// si la souris vient d’être connectée. Un périphérique indéterminé garde les deux gestes.
function aideZoom() {
  const en = p.langue === 'en';
  if (source === 'souris') return en
    ? ['Scroll wheel', 'Drag to rotate the island. Scroll to zoom.']
    : ['Molette', 'Glisse pour tourner l’île. Zoome avec la molette.'];
  if (source === 'pave') return en
    ? ['Pinch', 'Drag to rotate the island. Pinch to zoom.']
    : ['Pincement', 'Glisse pour tourner l’île. Pince pour zoomer.'];
  return en
    ? ['Pinch or scroll', 'Drag to rotate the island. Pinch or scroll to zoom.']
    : ['Pincement ou molette', 'Glisse pour tourner l’île. Pince ou utilise la molette pour zoomer.'];
}

let consigneIle;
function guiderIle(element) {
  if (p.page !== 'cube') return;
  if (element) consigneIle = element;
  if (!consigneIle || consigneIle.style.opacity === '0') return;
  const conseil = aideZoom()[1];
  if (consigneIle.textContent !== conseil) consigneIle.textContent = conseil;
}

function indicationsPubliques(lignes) {
  const etat = document.documentElement.dataset;
  const anglais = p.langue === 'en';
  const texte = (fr, en) => anglais ? en : fr;
  const menu = dialogue.getRootNode();
  const fini = etat.finJeu === 'oui';
  menu.querySelector('#titre').textContent = etat.bilanJeu || texte('En pause', 'Paused');
  const titre = p.nom || document.title;
  menu.querySelector('small').textContent = anglais && Object.hasOwn(termesJeu, titre) ? termesJeu[titre] : titre;
  menu.querySelector('#suite').textContent = texte('Plus de commandes ↓', 'More controls ↓');
  liste.setAttribute('aria-label', texte('Commandes', 'Controls'));
  reprendre.textContent = fini ? texte('Rejouer', 'Play again') : texte('Reprendre', 'Resume');
  quitter.textContent = texte('Quitter', 'Quit');
  const aide = [];
  const ajouter = (geste, fr, en) => aide.push([geste, texte(fr, en)]);
  const clic = texte('Clic', 'Click');
  const derouler = () => ajouter(libelle('KeyR'), 'Recommencer', 'Restart');
  switch (p.page) {
    case 'marteau':
      // Cet établi lit la lettre produite, et non le code de la touche physique.
      ajouter(texte('Pointeur', 'Pointer'), 'Viser', 'Aim');
      ajouter(texte('Clic ou Entrée', 'Click or Enter'), 'Prendre l’objet visé', 'Pick up the object');
      ajouter(texte('Maintenir, puis relâcher', 'Hold, then release'), 'Lever l’outil et frapper', 'Raise the tool and strike');
      ajouter(texte('Retour arrière', 'Backspace'), 'Rabaisser sans frapper', 'Lower without striking');
      ajouter('F', 'Retourner le marteau', 'Flip the hammer');
      ajouter(texte('Espace', 'Space'), 'Lâcher', 'Let go');
      ajouter('Q', 'Ranger l’outil', 'Put the tool back');
      ajouter(texte('Glisser ou flèches', 'Drag or arrows'), 'Tourner autour de l’établi', 'Orbit the bench');
      ajouter(aideZoom()[0] + texte(' ou + et −', ' or + and −'), 'Rapprocher ou éloigner', 'Zoom in or out');
      ajouter(source === 'pave' ? texte('Flèches', 'Arrow keys')
        : texte('Flèches ou glisser au clic droit', 'Arrows or right-drag'),
        'Tourner l’objet en main', 'Rotate the held object');
      ajouter('C', 'Recentrer', 'Center the view');
      ajouter('R', 'Tout remettre en place', 'Reset the workbench');
      ajouter('M', 'Activer ou couper le son', 'Sound on or off');
      break;
    case 'soin':
      ajouter(clic, 'Prendre ou reposer un outil', 'Pick up or put down a tool');
      ajouter(texte('Glisser', 'Drag'), 'Utiliser l’outil sur le visage', 'Use the tool on the face');
      ajouter(texte('Survoler le visage', 'Hover over the face'), 'Rapprocher la vue', 'Zoom in');
      ajouter(libelle('KeyC'), 'Remettre à neuf', 'Start over');
      ajouter(libelle('KeyN'), 'Passer du jour à la nuit', 'Switch between day and night');
      break;
    case 'cube':
      ajouter(texte('Glisser', 'Drag'), 'Faire tourner la scène', 'Rotate the model');
      ajouter(aideZoom()[0], 'Rapprocher ou éloigner', 'Zoom in or out');
      ajouter(libelle('KeyC'), 'Recentrer', 'Center the view');
      ajouter(libelle('KeyR'), 'Revoir la construction', 'Replay construction');
      if (etat.rendu === 'trait') ajouter(libelle('KeyN'), 'Passer du jour à la nuit', 'Switch between day and night');
      break;
    case 'col-de-braise':
      ajouter(texte('Espace ou clic', 'Space or click'), 'Partir, puis déraper sur les bandes dorées', 'Start, then drift over the gold strips');
      derouler();
      break;
    case 'averse':
      ajouter(clic, 'Interroger un témoin ou choisir un parapluie', 'Question a witness or choose an umbrella');
      ajouter((lettres() || texte('ZQSD ou WASD', 'WASD or ZQSD')) + texte(' ou flèches', ' or arrows'),
        'Déplacer la sélection', 'Move the selection');
      ajouter(texte('Espace', 'Space'), 'Confirmer le choix', 'Confirm selection');
      derouler();
      break;
    case 'perles-jumelles':
      ajouter(texte('Espace ou clic à gauche', 'Space or click on the left'), 'Changer de ligne avec Corail', 'Switch lanes with Corail');
      ajouter(texte('Entrée ou clic à droite', 'Enter or click on the right'), 'Changer de ligne avec Menthe', 'Switch lanes with Menthe');
      derouler();
      break;
    default:
      return anglais ? lignes.map(([geste, action]) =>
        [commandeAnglaise(geste), Object.hasOwn(termesJeu, action) ? termesJeu[action] : action]) : lignes;
  }
  aide.push([texte('Échap', 'Esc'), reprendre.textContent]);
  return aide;
}

  function indications() {
    // Une page peut décrire elle-même ses gestes, dans sa langue et avec les lettres de ce clavier.
    if (typeof window.ricochetJeu?.commandes === 'function') return window.ricochetJeu.commandes({ libelle, source });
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
        ajouter(souris ? 'Glisser ou flèches' : pave ? 'Deux doigts ou flèches' : 'Glisser, deux doigts ou flèches', 'Regarder');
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
      if (p.nuit) ajouter('N', 'Passer du jour à la nuit');
      if (musique) ajouter('M', 'Activer ou couper la musique');
    }
    ajouter('Échap', 'Reprendre');
    return lignes;
  }
  function actualiser() { guiderIle();
    if (p.page === 'gestes-humains') {
      // La touche du son peut être apprise en marchant. « ricochet-clavier » relâcherait les appuis.
      const son = document.querySelector('#gestes .coin button:last-child kbd');
      if (son && son.textContent !== libelle('KeyM')) son.textContent = libelle('KeyM');
    }
    if (!ouvert || !liste) return;
    liste.replaceChildren();
    for (const [geste, action] of indicationsPubliques(indications())) {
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
      <dialog aria-labelledby="titre"><h1 id="titre">En pause</h1>
        <header><small></small><span id="suite" hidden>Plus de commandes ↓</span></header>
        <dl aria-label="Commandes"></dl>
        <footer><button>Reprendre</button><button>Quitter</button></footer>
      </dialog>`;
    dialogue = cadre.querySelector('dialog'); liste = cadre.querySelector('dl');
    cadre.querySelector('small').textContent = p.nom || document.title;
    liste.addEventListener('scroll', indiquerSuite, {passive:true});
    if (typeof ResizeObserver === 'function') new ResizeObserver(indiquerSuite).observe(liste);
    [reprendre, quitter] = cadre.querySelectorAll('button');
    reprendre.onclick = () => menu(false);
    quitter.onclick = () => signaler('quitter');
    for (const nom of ['click', 'pointerdown', 'pointermove', 'pointerup', 'mousedown', 'mousemove', 'mouseup', 'touchstart', 'touchend'])
      dialogue.addEventListener(nom, e => e.stopPropagation());
    dialogue.addEventListener('cancel', e => { e.preventDefault(); menu(false); });
    // Dans une grille, même fermé, le menu prendrait une ligne au jeu.
    hote.style.position = 'fixed';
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
  window.ricochetEntrees = { profil, menu, lettres, libelle, molette, guiderIle, anglais:p.langue==='en', signalerErreur:() => signaler('erreur'), lissageLeger: p.lissageLeger === true,
    get souris() { return source === 'souris'; }, get ouvert() { return ouvert; } };
  profil(p.lettres, p.pointage, p); lireClavier();
})
