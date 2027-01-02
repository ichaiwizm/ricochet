/* Ce qui se lit et se choisit : vignettes des fléaux, force, score, défi en cours, départ, fin, pause. Rien en haut à gauche, c'est la place du retour.
   La ville reste jouable sous l'écran de départ : cliquer dessus commence. */
import { COULEURS as C, hasard } from '../socle/commun.js';
import { cranDeZoom } from './choix.js';
import { coupe, dechire, decoupe, etoile, feuille, largeur, lettres, ondule, vignette } from './papier.js';

const NOMS = { meteore: 'Météore', tornade: 'Tornade', seisme: 'Tremblement de terre', foudre: 'Foudre', vague: 'Vague' };
const FONDS = { meteore: C.ciel, averse: C.violet, tornade: C.vert, seisme: C.jaune, foudre: C.bleuFonce, vague: C.corail };
const MOTS = { tour: 'La tour', mairie: 'La mairie', ecole: 'L’école', gare: 'La gare', phare: 'Le phare', maison: 'Une maison', horloge: 'L’horloge', ronde: 'La tour ronde', 'chateau-eau': 'Le château d’eau' };
const GAI = [C.rouge, C.jaune, C.bleu, C.orange, C.vert, C.violet, C.corail, C.turquoise];
const nombre = n => n === 1 ? '1 coup' : `${n} coups`;
function voeu(f) {
  if (f.coups) return `En ${nombre(f.coups)}`; if (f.chaine) return `${f.chaine} d’affilée`; if (f.score) return `${f.score} points`; if (f.ruine) return `${Math.round(f.ruine * 100)} % de la ville`;
  if (f.debout) { const n = [f.debout.nom ?? f.debout.genre].flat(); return `${n.map((x, i) => { const m = f.debout.genre ? 'Les maisons' : MOTS[x] ?? x; return i ? m[0].toLowerCase() + m.slice(1) : m; }).join(' et ')} debout`; } return '';
}

/** Un but en cours, en chiffres. Le pourcentage s'arrondit vers le bas, pour ne jamais annoncer un but avant qu'il soit atteint. */
function etat(p) {
  const cent = x => Math.floor(x * 100 + 1e-6);
  if (p.genre === 'part') { const m = MOTS[p.nom] ?? 'L’immeuble'; return p.fini ? `${m} est à terre` : `${m} : ${cent(p.fait)} % à terre, il en faut ${Math.round(p.sur * 100)} %`; }
  if (p.genre === 'nombre') {
    const un = p.cible.genre === 'maison' ? 'maison' : 'immeuble';
    return `${p.fait} ${un}${p.fait > 1 ? 's' : ''} à terre sur ${p.sur}${p.cible.quartier === 'port' ? ' au port' : ''}`;
  }
  if (p.genre === 'chaine') return `Plus longue suite : ${p.fait} sur ${p.sur}`;
  if (p.genre === 'ruine') return `${cent(p.fait)} % de la ville à terre, il en faut ${Math.round(p.sur * 100)} %`;
  return `${p.fait} points sur ${p.sur}`;
}

export function affichage({ racine = document.body, bus, regles, visee, camera, son, surPause = () => {} }) {
  const fleaux = visee.choix;
  const J = document.createElement('div'); J.id = 'jeu'; racine.append(J);
  const sur = [], ecoute = (c, n, f) => { c.addEventListener(n, f); sur.push(() => c.removeEventListener(n, f)); };
  const mettre = (e, p = J) => { p.append(e); return e; }, cacher = (e, x) => { if (e.hidden !== x) e.hidden = x; };
  const presser = (b, f) => { b.type = 'button'; b.addEventListener('click', () => { b.blur(); f(); }); return b; };
  const papier = (balise, classe, couleur, graine, plus, attributs, ecart = 3) => decoupe(balise, classe, (c, l, h) => { const r = hasard(graine); feuille(c, coupe(0, 0, l, h, r, ecart), couleur, { epais: 3, ombre: 7 }); plus?.(c, l, h, r); }, attributs);
  const mot = (texte, couleur, f, h = 62, encre = [C.blanc]) => { const b = presser(papier('button', h > 56 ? 'mot' : 'gros', couleur, texte, (c, l, H) => lettres(c, texte, (l - largeur(texte, H * 0.44)) / 2, H * 0.28, H * 0.44, encre, { epais: 1, ombre: 2 }), { 'aria-label': texte }), f); b.style.width = `${Math.round(largeur(texte, h * 0.44) + h * 0.95)}px`; return b; };
  const outil = (dessin, dit, f, couleur) => presser(papier('button', 'outil', couleur, dit, (c, l, h) => vignette(c, typeof dessin === 'function' ? dessin() : dessin, l * 0.17, h * 0.17, l * 0.66), { 'aria-label': dit, title: dit }), f);

  // Départ : le titre en lettres découpées, et la ville derrière, déjà prête.
  const titre = mettre(decoupe('h1', 'titre', (c, l) => { const h = l / largeur('catastrophes', 14) * 14 * 0.985; lettres(c, 'catastrophes', 0, 8, h, [C.rouge, C.jaune, C.blanc, C.orange, C.turquoise, C.corail], { epais: Math.round(h / 20), ombre: h / 9, graine: 12, travers: 1.5 }); }, { 'aria-label': 'Catastrophes' }));
  titre.style.margin = '0'; const accueil = mettre(document.createElement('div')); accueil.className = 'accueil';
  accueil.append(mot('Libre', C.rouge, () => regles.libre()), mot('Défis', C.bleu, () => ouvrir('defis')));

  // Les fléaux : une vignette chacun.
  const rangee = mettre(document.createElement('div')); rangee.className = 'fleaux'; const cartes = new Map();
  fleaux.forEach((f, i) => { const nom = f.nom ?? NOMS[f.id] ?? f.id, b = presser(decoupe('button', 'fleau', (c, l, h) => { const r = hasard(40 + i); feuille(c, coupe(0, 0, l, h - 6, r, 2.5), cartes.get(f.id)?.classList.contains('choisi') ? C.blanc : C.creme, { epais: 4, ombre: 8 }); feuille(c, coupe(7, 7, l - 14, h - 21, r, 2), FONDS[f.id] ?? C.ciel, { epais: 0, ombre: 0 }); vignette(c, f.id, 12, 10, l - 24); ondule(c, 3, h - 6, l - 6, 7); lettres(c, f.touche, l - 15, h - 25, 13, [C.rouge], { epais: 1, ombre: 1.5 }); }, { 'aria-label': nom, title: nom }), () => choisir(f.id)); cartes.set(f.id, b); rangee.append(b); });
  function choisir(id) { const b = cartes.get(id); if (!b || b.classList.contains('hors')) return; visee.choisir(id); for (const [k, x] of cartes) { const c = k === id; if (c !== x.classList.contains('choisi')) { x.classList.toggle('choisi', c); x.setAttribute('aria-pressed', c); x.redessiner(); } } }

  // Force : une bande kraft que le rouge recouvre.
  const jauge = mettre(papier('div', 'jauge', C.kraft, 3, null, {}, 1.5)), plein = jauge.appendChild(document.createElement('i')); plein.append(papier('b', '', C.rouge, 9, (c, l, h) => { for (let x = 60; x < l; x += 58) { c.fillStyle = 'rgba(255,240,215,.35)'; c.fillRect(x, 1, 3, h - 2); } }, {}, 1)); jauge.hidden = true;

  const outils = mettre(document.createElement('div')); outils.className = 'outils';
  const vue = outil(() => camera?.surLeToit === false ? 'toit' : 'ciel', 'Monter ou revenir au toit (T)', () => camera?.changer(), C.turquoise), refaire = outil('refaire', 'Reconstruire la ville (R)', () => regles.recommencer(), C.creme), arret = outil('pause', 'Pause (P)', () => pause(true), C.corail);
  outils.append(refaire, vue, arret); const retour = mettre(mot('Défis', C.bleu, () => ouvrir('defis'), 50)); retour.classList.add('gauche');

  let vu = 0, cible = 0; const score = mettre(decoupe('div', 'score', (c, l, h) => { const t = String(vu), w = largeur(t, 28), r = hasard(61), L = Math.max(120, w + 46); feuille(c, coupe(l - L, 0, L, h, r, 3), C.blanc, { epais: 3, ombre: 7 }); lettres(c, t, l - L / 2 - w / 2, 13, 28, [C.rouge, C.bleu, C.orange, C.vertFonce], { epais: 1, ombre: 2.5, graine: 5 }); }, { role: 'status' })); score.style.width = '320px';
  let suite = 0, suiteReste = 0; const chaine = mettre(papier('div', 'chaine', C.jaune, 17, (c, l, h) => { const t = `×${suite}`, w = largeur(t, 30); lettres(c, t, (l - w) / 2, 14, 30, [C.rouge], { epais: 2, ombre: 3 }); })); chaine.hidden = true;

  const consigne = mettre(decoupe('div', 'consigne', (c, l, h) => dechire(c, 0, 0, l, h, C.creme, hasard(23)))), phrase = consigne.appendChild(document.createElement('span'));
  const coups = mettre(decoupe('div', 'coups', (c, l) => { const d = regles.enCours; if (!d) return; for (let i = 0; i < d.coups; i++) { const r = hasard(i + 3), x = i * 38 + 19, p = []; for (let n = 0; n < 9; n++) { const a = n / 9 * 6.283, q = 13 * r.entre(0.88, 1.1); p.push([x + Math.cos(a) * q, 20 + Math.sin(a) * q]); } const reste = i < regles.reste; feuille(c, p, reste ? C.orange : '#cdb799', reste ? { epais: 2, ombre: 4 } : { epais: 0, ombre: 0 }); if (reste) { feuille(c, [p[0], p[2], [x - 2, 22]], C.rouge, { epais: 0, ombre: 0 }); feuille(c, [p[4], p[6], [x + 1, 17]], C.jaune, { epais: 0, ombre: 0 }); } } }));
  // Où en est le but, sous les coups qui restent. Le papier se redécoupe seulement quand le texte change de longueur.
  const progres = mettre(decoupe('div', 'progres', (c, l, h) => dechire(c, 0, 0, l, h, C.blanc, hasard(47)))), progresTexte = progres.appendChild(document.createElement('span'));
  function suivre() {
    const t = regles.progres.map(etat).join('  ·  ');
    if (t !== progresTexte.textContent) progresTexte.textContent = t;
    cacher(progres, !t || !!ouverte);
  }
  coups.addEventListener('animationend', () => coups.classList.remove('non'));
  const aide = mettre(decoupe('div', 'aide', (c, l, h) => dechire(c, 0, 0, l, h, C.blanc, hasard(31)))), aideTexte = aide.appendChild(document.createElement('span')); aide.hidden = true;

  // Planches : défis, fin, pause. Une seule à la fois.
  aide.setAttribute('role', 'status');
  // Une petite étiquette en papier suit le toit à protéger sans prendre le clic.
  const gardes = [];
  function signalerProteges(batiments) {
    for (const g of gardes) { g.b = null; g.carte.hidden = true; }
    batiments.forEach((b, i) => {
      if (!gardes[i]) {
        const carte = mettre(papier('div', 'protege', C.creme, 37 + i));
        gardes.push({ carte, nom: carte.appendChild(document.createElement('span')) });
      }
      const g = gardes[i];
      g.b = b;
      g.nom.textContent = MOTS[b.nom] ? 'Garde ' + MOTS[b.nom].toLowerCase() : 'À protéger';
      g.carte.hidden = true;
    });
  }
  function situer() {
    for (const g of gardes) {
      const { b, carte } = g;
      if (!b) continue;
      const p = !regles.perdu && camera?.projeter?.(b.p[0], b.p[1] + b.hauteur, b.p[2]);
      cacher(carte, !p || p[0] < .08 || p[0] > .92 || p[1] < .12);
      if (carte.hidden) continue;
      const x = Math.round(p[0] * innerWidth), y = Math.round(p[1] * innerHeight);
      if (g.x === x && g.y === y) continue;
      g.x = x; g.y = y;
      carte.style.transform = 'translate3d(' + x + 'px,' + y + 'px,0) translate(-50%,-100%) translateY(-12px) rotate(-1deg)';
    }
  }

  const voile = mettre(document.createElement('div')); voile.className = 'voile'; voile.hidden = true; let planche = null;
  const neuve = (couleur, graine) => decoupe('section', 'planche', (c, l, h) => { feuille(c, coupe(0, 0, l, h - 8, hasard(graine), 5), couleur, { epais: 5, ombre: 14 }); ondule(c, 4, h - 8, l - 8, 9); });
  const ecrit = (texte, h, couleurs) => { const e = decoupe('div', '', c => lettres(c, texte, 0, 0, h, couleurs, { epais: 2, ombre: 3.5 }), { role: 'heading', 'aria-label': texte }); e.style.cssText = `width:${Math.ceil(largeur(texte, h))}px;height:${h}px`; return e; };
  const rang = (...l) => { const e = document.createElement('div'); e.className = 'rang'; e.append(...l); return e; }, texte = (t, k = 'phrase') => { const e = document.createElement('div'); e.className = k; e.textContent = t; return e; };
  const PLANCHES = {
    defis() {
      const s = neuve(C.creme, 71), g = document.createElement('div'); g.className = 'cartes';
      regles.defis.forEach((d, i) => { const n = regles.notes(d.id).etoiles, coul = GAI[i % GAI.length];
        const b = presser(papier('button', 'carte', C.blanc, 90 + i, (c, l, h, r) => { feuille(c, coupe(9, 9, l - 18, 92, r, 2), coul, { epais: 0, ombre: 0 }); vignette(c, d.fleaux[0], 16, 17, 76); lettres(c, String(i + 1), l - 24 - largeur(String(i + 1), 30), 22, 30, [C.blanc], { epais: 2, ombre: 3 }); for (let k = 0; k < 3; k++) etoile(c, 110 + k * 24, 82, 11, k < n, k + 2); const h1 = Math.min(13, 13 * (l - 24) / largeur(d.nom, 13)); lettres(c, d.nom, (l - largeur(d.nom, h1)) / 2, 111, h1, [C.bleuFonce], { epais: 0, ombre: 0, travers: 0.6 }); }, { 'aria-label': `${d.nom}. ${d.dit} ${n} étoiles sur 3` }), () => { fermer(); regles.defi(d.id); });
        b.append(texte(d.dit, '')); b.style.paddingTop = '134px'; g.append(b); });
      s.append(ecrit('Défis', 40, GAI), g, rang(mot('Libre', C.rouge, () => { fermer(); regles.libre(); }, 50))); return s;
    },
    fin() {
      const f = regles.fin, d = regles.enCours, s = neuve(f.gagne ? C.ciel : C.creme, 73); s.append(ecrit(f.gagne ? 'Réussi !' : 'Raté', 46, f.gagne ? GAI : [C.rouge]));
      if (f.gagne) {
        s.append(decoupe('div', 'etoiles', c => { for (let k = 0; k < 3; k++) etoile(c, 55 + k * 110, k === 1 ? 52 : 64, 50, k < f.etoiles, k + 6); }, { 'aria-label': `${f.etoiles} étoiles sur 3` }), ecrit(String(f.score), 30, [C.rouge, C.bleu, C.orange]));
        const v = document.createElement('div'); v.className = 'voeux'; d.etoiles.forEach((e, i) => v.append(texte(`${f.tenues[i] ? '★' : '☆'}  ${voeu(e)}`, f.tenues[i] ? '' : 'non'))); s.append(v);
      } else s.append(texte(f.raison.touche ? `${MOTS[f.raison.touche] ?? 'Un immeuble à garder'} n’a pas tenu.` : 'Plus de coups.'), ...regles.progres.map(p => texte(etat(p), p.fini ? 'bilan fini' : 'bilan')));
      const encore = mot('Encore', f.gagne ? C.orange : C.rouge, () => { fermer(); regles.recommencer(); }, 54); s.append(rang(mot('Défis', C.bleu, () => ouvrir('defis'), 54), encore, ...(f.gagne ? [mot('Suivant', C.rouge, () => { fermer(); regles.suivant(); }, 54)] : []))); return s;
    },
    pause() {
      const s = neuve(C.creme, 79), regle = (nom, v, f) => { const l = document.createElement('label'), i = document.createElement('input'); l.className = 'reglage'; Object.assign(i, { type: 'range', min: 0, max: 1, step: 0.05, value: v }); i.addEventListener('input', () => f(+i.value)); l.append(nom, i); return l; };
      s.append(ecrit('Pause', 46, [C.rouge, C.orange, C.bleu]), regle('Son', volume, x => { volume = x; son?.volume?.(x); garder(); }), regle('Secousses', camera?.recul() ?? 0.6, x => { camera?.recul(x); garder(); }), rang(mot('Défis', C.bleu, () => ouvrir('defis'), 54), mot('Reprendre', C.rouge, () => pause(false), 54))); return s;
    },
  };
  let ouverte = null, arrete = false, volume = 0.8;
  try { const r = JSON.parse(localStorage.getItem('catastrophes-reglages')); if (r) { volume = r.volume ?? volume; if (r.recul !== undefined) camera?.recul(r.recul); } } catch { /* réglages de départ */ } son?.volume?.(volume);
  const garder = () => { try { localStorage.setItem('catastrophes-reglages', JSON.stringify({ volume, recul: camera?.recul() })); } catch { /* rien à garder */ } };
  function suspendre(x) { if (x === arrete) return; arrete = x; son?.pause?.(x); surPause(x); }
  function ouvrir(nom) {
    planche?.remove(); ouverte = nom; planche = PLANCHES[nom]();
    if (nom === 'fin') {
      // Un geste de tir commencé avant ou pendant l’apparition du résultat
      // ne choisit pas le bouton qui vient de se glisser sous le pointeur.
      const pret = performance.now() + 500;
      let intention = false;
      planche.addEventListener('pointerdown', () => { intention = performance.now() >= pret; }, true);
      planche.addEventListener('click', e => {
        if (e.detail && !intention) { e.preventDefault(); e.stopImmediatePropagation(); }
        intention = false;
      }, true);
    }
    voile.append(planche); voile.hidden = false; visee.actif(false); camera?.actif(false);
    if (nom !== 'fin') suspendre(true);
    placer();
  }
  function fermer() { planche?.remove(); planche = ouverte = null; voile.hidden = true; visee.actif(true); camera?.actif(true); suspendre(false); placer(); }
  function pause(x) { if (x) { if (!ouverte) ouvrir('pause'); } else if (ouverte === 'pause' || (ouverte === 'defis' && !regles.fin)) fermer(); }
  voile.addEventListener('click', e => { if (e.target === voile) pause(false); });

  function placer() {
    signalerProteges(ouverte ? [] : regles.proteges);
    const m = regles.mode, d = regles.enCours, a = m === 'accueil'; cacher(titre, !a || !!ouverte); cacher(accueil, !a || !!ouverte); cacher(score, a); cacher(retour, a); cacher(refaire, a); cacher(rangee, !!ouverte); cacher(outils, !!ouverte); cacher(consigne, !d || !!ouverte); cacher(coups, !d || !!ouverte); suivre(); if (ouverte) cacher(aide, true);
    for (const [id, b] of cartes) b.classList.toggle('hors', !!d && !d.fleaux.includes(id)); if (d) { phrase.textContent = d.dit; coups.style.width = `${d.coups * 38}px`; coups.redessiner(); }
  }
  sur.push(regles.ecouter((quoi, x) => {
    if (quoi === 'mode') { cible = vu = 0; score.redessiner(); suite = suiteReste = 0; chaine.hidden = aide.hidden = true; if (camera?.partir?.(x.defi?.oeil, regles.regard) && !x.defi) camera.revenir(); if (x.defi) { camera?.revenir(); if (regles.regard) camera?.regarder(regles.regard); choisir(x.defi.fleaux.includes(visee.choisi) ? visee.choisi : x.defi.fleaux[0]); placer(); choisir(visee.choisi); } placer(); }
    else if (quoi === 'score') cible = regles.score; else if (quoi === 'chaine') { suite = x.chaine; suiteReste = 2.4; chaine.hidden = true; chaine.redessiner(); requestAnimationFrame(() => { if (suiteReste > 0) chaine.hidden = false; }); }
    else if (quoi === 'coup') { coups.redessiner(); lances++; } else if (quoi === 'fin') ouvrir('fin');
  }), bus.sur('refus', () => { coups.classList.remove('non'); void coups.offsetWidth; coups.classList.add('non'); }), bus.sur('camera', () => vue.redessiner()));

  // Une aide ne vient que si le geste n'a pas été trouvé tout seul, et une seule fois.
  let lances = 0, temps = 0, montree = null, resteAide = 0, tic = 0;
  function premierGeste() {
    const geste = fleaux.find(f => f.id === visee.choisi)?.geste;
    if (geste === 'guide') return 'Garde le clic et guide la tornade';
    if (geste === 'trace') return 'Glisse sur la ville pour tracer la faille';
    return 'Vise la ville, maintiens le clic puis relâche';
  }
  const AIDES = [
    { get dit() { return premierGeste(); }, quand: () => !lances && temps > .6, fait: () => lances || visee.tient },
    { get dit() { return (window.ricochetEntrees?.lettres() || 'ZQSD / WASD') + ' pour te déplacer · Échap pour les commandes'; },
      quand: () => temps > 2.5, fait: () => !!camera?.gestes },
    { dit: 'Maintiens le clic pour remplir la jauge de force', quand: () => lances >= 3 && !visee.tient && visee.choisi !== 'tornade', fait: () => visee.retenus },
    { get dit() { return window.ricochetEntrees?.souris ? 'Glisse au clic droit pour tourner' : 'Deux doigts ou les flèches pour tourner'; },
      quand: () => lances >= 2 && temps > 14, fait: () => camera?.gestes },
    { get dit() { return window.ricochetEntrees?.souris ? 'Tourne la molette pour approcher et monter' : 'Écarte ou pince pour approcher et monter'; },
      quand: () => lances >= 5 && temps > 35, fait: () => camera?.surLeToit === false }
  ];
  function annoncer(message) {
    if (message && aideTexte.textContent !== message) aideTexte.textContent = message;
    cacher(aide, !message);
  }
  function aider(dt) {
    temps += dt;
    if (regles.enCours) {
      // La chute continue après le dernier lancer. Ne pas annoncer la victoire avant la simulation.
      if (regles.perdu) return annoncer((MOTS[regles.perdu] ?? 'Le bâtiment') + ' n’a pas tenu');
      if (!regles.reste) return annoncer('Dernier coup · La ville se stabilise…');
      // Tous les buts sont là : dire qu'on attend la fin des chutes, pour ne pas relancer et perdre une étoile.
      if (regles.progres.every(p => p.fini)) return annoncer('La ville se stabilise…');
      const nom = regles.entame;
      if (nom && !visee.tient) return annoncer((MOTS[nom] ?? 'Le bâtiment') + ' tient encore. Vise la base.');
    }
    if (montree && ((resteAide -= dt) <= 0 || montree.fait())) montree = null;
    if (!montree) {
      for (const a of AIDES) {
        if (a.vue) continue;
        if (a.fait()) a.vue = true;
        else if (a.quand()) { a.vue = true; montree = a; resteAide = 7; break; }
      }
    }
    annoncer(montree?.dit);
  }
  ecoute(window, 'keydown', e => {
    if (e.metaKey || e.ctrlKey || e.altKey || e.repeat || e.isComposing || cranDeZoom(e)) return;
    if (e.code === 'KeyP' || (e.code === 'Space' && e.target?.tagName !== 'BUTTON')) { e.preventDefault(); pause(!ouverte); } else if (ouverte) return;
    const touche = !e.code || e.code === 'Unidentified' ? e.key :
      /^(Digit|Numpad)[1-9]$/.test(e.code) ? e.code.at(-1) : '';
    if (/^[1-9]$/.test(touche)) {
      const f = fleaux.find(f => f.touche === touche);
      if (f) choisir(f.id);
    } else if (e.code === 'KeyR' && regles.mode !== 'accueil') regles.recommencer();
  });
  // Préserver le défi, la planche ou les réglages qui étaient ouverts sous le menu de l’application.
  let dansMenu = false, etaitArrete = false;
  function menu(oui) {
    if (dansMenu === oui) return;
    dansMenu = oui;
    if (oui) {
      etaitArrete = arrete;
      visee.actif(false); camera?.actif(false); suspendre(true);
    } else {
      suspendre(etaitArrete); camera?.actif(!ouverte); visee.actif(!ouverte);
    }
  }
  ecoute(window, 'ricochet-menu', e => menu(e.detail));
  if (window.ricochetEntrees?.ouvert) menu(true);
  ecoute(window, 'ricochet-pause', () => {
    if (window.ricochetEntrees) window.ricochetEntrees.menu(true);
    else if (regles.mode !== 'accueil') pause(true);
    else visee.annuler();
  });
  choisir(fleaux[0]?.id); placer();
  return {
    pause, ouvrir, choisir, get enPause() { return arrete; },
    avancer(dt) {
      if (arrete) return; const f = visee.force; cacher(jauge, f <= 0.3); if (f > 0.3) plein.style.width = `${Math.round((f - 0.3) / 0.7 * 292)}px`;
      if (suiteReste > 0 && (suiteReste -= dt) <= 0) chaine.hidden = true;
      if ((tic += dt) > 0.07 && vu !== cible) { tic = 0; const e = cible - vu; vu += Math.abs(e) <= 5 ? e : Math.round(e * 0.35 / 5) * 5 || Math.sign(e) * 5; score.redessiner(); }
      if (!ouverte) { situer(); suivre(); aider(dt); }
    },
    fermer() { for (const f of sur) f(); J.remove(); },
  };
}
