/* Deux façons de jouer, sans rien dessiner : « libre » et « défi ». Les défis sont des données, ce fichier ne connaît que des faits de la ville.
   Un fait : { tombe: cible, combien? } · { debout: cible } · { score: n } · { chaine: n } · { coups: n au plus } · { ruine: part de la ville, 0 à 1 }
   Une cible : { nom?, genre?, quartier? }, comparés aux immeubles du plan. */
export const TOMBE = 0.6, DEBOUT = 0.8;                               // part encore tenue d'un immeuble
const MULTIPLE = 3;   // la suite se compte sans limite, les points s'arrêtent à trois fois leur valeur
const CHAINE = 4, CALME = 1.4, PATIENCE = 16, CHUTE = 4, VERDICT = 7.5, FAITS = ['tombe', 'debout', 'score', 'chaine', 'coups', 'ruine'];
const liste = x => x === undefined ? [] : Array.isArray(x) ? x : [x];
export const vise = (b, c) => ['nom', 'genre', 'quartier'].every(k => c[k] === undefined || liste(c[k]).includes(b[k]));

/** Dit ce qui cloche dans un défi, pour les immeubles donnés. Liste vide : il se joue. */
export function verifier(defi, immeubles, fleaux) {
  const e = [], dire = x => e.push(`${defi.id ?? '?'} : ${x}`), choisis = c => immeubles.filter(b => vise(b, c)).length;
  for (const k of ['id', 'nom', 'dit']) if (typeof defi[k] !== 'string' || !defi[k]) dire(`« ${k} » manque`);
  if (!Number.isInteger(defi.coups) || defi.coups < 1 || defi.coups > 12) dire('nombre de coups');
  if (!liste(defi.fleaux).length || defi.fleaux.some(f => !fleaux.includes(f))) dire('fléau inconnu');
  if (!liste(defi.but).length) dire('aucun but'); if (liste(defi.etoiles).length !== 2) dire('il faut deux étoiles en plus de la réussite');
  for (const f of [...liste(defi.but), ...liste(defi.garde), ...liste(defi.etoiles)]) {
    const k = FAITS.filter(k => k in f); if (k.length !== 1) { dire(`fait illisible ${JSON.stringify(f)}`); continue; }
    const c = f.tombe ?? f.debout; if (c) { const n = choisis(c); if (!n) dire(`aucun immeuble pour ${JSON.stringify(c)}`); else if ((f.combien ?? 1) > n) dire(`${f.combien} demandés, ${n} dans la ville`); }
    if (k[0] === 'coups' && f.coups >= defi.coups) dire('étoile de coups donnée d’avance');
  }
  if (liste(defi.garde).some(g => !g.debout)) dire('on ne garde que du « debout »');
  for (const g of liste(defi.garde)) for (const b of liste(defi.but)) if (g.debout && b.tombe && immeubles.filter(x => vise(x, b.tombe) && !vise(x, g.debout)).length < (b.combien ?? 1)) dire('le but et la garde se contredisent');
  if (defi.regard && !choisis(defi.regard)) dire('regard sans immeuble');
  return e;
}

/** batiments : [{ nom?, genre, quartier?, p, hauteur, immeuble, tenu: () => 0..1 }] · reconstruire() rebâtit la ville · actifs() dit si un fléau court encore. */
export function regles({ bus, defis = [], batiments = [], actifs = () => false, reconstruire = () => bus.dire('remise'), memoire = coffre('catastrophes') }) {
  let choc = 0, villes = batiments, vu = 0, mode = 'accueil', defi = null, score = 0, coups = 0, chaine = 0, meilleure = 0, depuis = 0, calme = 0, attente = 0, perdu = null, sonde = 0, aire = 0, fin = null, dernier = null;
  const notes = memoire.lire(), ecoute = new Set(), dire = (quoi, d = {}) => { for (const f of ecoute) f(quoi, d); };
  notes.defis ??= {}; notes.libre ??= 0;
  const remettre = () => { for (const b of villes) { b.reste = 1; b.a_terre = false; } score = coups = vu = chaine = meilleure = depuis = aire = attente = 0; calme = CALME; perdu = fin = null; };
  const choisis = c => villes.filter(b => vise(b, c)), aTerre = b => b.tenu ? b.reste <= TOMBE : b.a_terre;
  const intact = b => b.tenu ? b.reste >= DEBOUT : !b.a_terre;   // un immeuble qui perd un balcon tient encore
  const gagner = (n, p, raison) => { const points = Math.round(n * Math.min(MULTIPLE, Math.max(1, chaine)) / 5) * 5; if (!points || fin) return; score += points; bus.dire('score', { points, p, raison }); dire('score', { points, p, raison }); };
  remettre();

  function part() { let a = 0, b = 0; for (const x of villes) { const h = x.hauteur ?? 6; a += h * (x.tenu ? 1 - x.reste : x.a_terre ? 1 : 0); b += h; } return b ? a / b : 0; }
  /** Avancement d'un fait, de 0 à 1 ; à 1 il est tenu. */
  function avance(f) {
    if (f.tombe) return Math.min(1, choisis(f.tombe).filter(aTerre).length / (f.combien ?? 1));
    if (f.debout) return choisis(f.debout).every(intact) ? 1 : 0;
    if (f.score !== undefined) return Math.min(1, score / f.score);
    if (f.chaine !== undefined) return Math.min(1, meilleure / f.chaine);
    if (f.coups !== undefined) return coups <= f.coups ? 1 : 0;
    if (f.ruine !== undefined) return Math.min(1, part() / f.ruine);
    return 0;
  }
  /** Le même avancement en quantités lisibles : ce qui est fait, et ce que le but demande. */
  function progres(f) {
    const fini = avance(f) >= 1;
    if (f.tombe?.nom && (f.combien ?? 1) === 1) {
      const b = choisis(f.tombe)[0];
      return { genre: 'part', nom: b?.nom, fait: fini ? 1 : b?.tenu ? 1 - b.reste : 0, sur: 1 - TOMBE, fini };
    }
    if (f.tombe) return { genre: 'nombre', cible: f.tombe, fait: choisis(f.tombe).filter(aTerre).length, sur: f.combien ?? 1, fini };
    if (f.chaine !== undefined) return { genre: 'chaine', fait: meilleure, sur: f.chaine, fini };
    if (f.ruine !== undefined) return { genre: 'ruine', fait: part(), sur: f.ruine, fini };
    if (f.score !== undefined) return { genre: 'score', fait: score, sur: f.score, fini };
    return null;
  }
  const proteges = () => (defi?.garde ?? []).flatMap(g => choisis(g.debout));
  // Une façade ou un toit détaché ne suffisent pas à abattre tout l’édifice.
  // Le conseil n’apparaît que si la structure a effectivement perdu de la matière.
  function entame() {
    if (!defi || !coups || fin || perdu || choc < 1.2 || choc > 5.2) return null;
    for (const fait of defi.but) {
      if (!fait.tombe?.nom) continue;
      const b = choisis(fait.tombe).find(x => x.reste < 1 && !aTerre(x));
      if (b) return b.nom;
    }
    return null;
  }
  const atteint = () => defi.but.every(f => avance(f) >= 1);
  function finir(gagne) {
    const tenues = gagne ? defi.etoiles.map(f => avance(f) >= 1) : [false, false], etoiles = gagne ? 1 + tenues.filter(Boolean).length : 0, avant = notes.defis[defi.id] ?? { etoiles: 0, score: 0 };
    fin = { gagne, etoiles, tenues, score, coups, chaine: meilleure, record: gagne && score > avant.score, raison: gagne ? null : perdu ? { touche: perdu.nom ?? perdu.genre } : { coups: true } };
    if (gagne) { notes.defis[defi.id] = { etoiles: Math.max(etoiles, avant.etoiles), score: Math.max(score, avant.score) }; memoire.ecrire(notes); }
    dire('fin', fin);
  }
  const libere = [
    bus.sur('rupture', ({ p, aire: a = 0 }) => { calme = 0; aire += Math.min(a, 12); dernier = p ?? dernier; }),
    bus.sur('effondrement', ({ immeuble, p, hauteur = 6 }) => {
      calme = 0; const b = villes.find(x => x.immeuble === immeuble || (x.id !== undefined && x.id === immeuble)); if (b?.a_terre) return; if (b) b.a_terre = true;
      if (mode === 'accueil') return;
      chaine = depuis < CHAINE ? chaine + 1 : 1; depuis = 0; meilleure = Math.max(meilleure, chaine);
      gagner(hauteur * 20, p, 'effondrement'); if (chaine > 1) dire('chaine', { chaine, p });
    }),
    bus.sur('chute', ({ masse = 0, vitesse = 0 }) => { if (masse > 60 && vitesse > 3) calme = 0; }), bus.sur('impact', () => { calme = choc = 0; }), bus.sur('fleau', ({ phase }) => { if (phase === 'fin') choc = 0; }),
  ];


  function avancer(dt) {
    if (mode === 'accueil' || fin) return;
    calme += dt; depuis += dt; attente += dt; choc += dt; if (depuis > CHAINE) chaine = 0;
    if ((sonde += dt) < 0.2) return; sonde = 0;
    for (const b of villes) b.reste = b.tenu ? b.tenu() : b.reste;
    if (aire > 0.4) { gagner(aire * 8, dernier, 'casse'); aire = 0; }
    if (mode !== 'defi') return;
    perdu ??= proteges().find(b => !intact(b)) ?? null;
    if (perdu) { if ((vu += 0.2) > 1.6) finir(false); return; }   // le temps de voir pourquoi
    const pose = calme > CALME && !actifs() && attente > 1.2, las = attente > PATIENCE && !actifs();
    if (!coups || !(pose || las) || choc < CHUTE) return;   // une tour met de 4 à 7 s à tomber, et peut toucher ce qu'on garde
    if (atteint()) finir(true); else if (coups >= defi.coups && choc > VERDICT) finir(false);
  }
  return {
    avancer, avance, batiments(l) { villes = l; remettre(); }, ecouter(f) { ecoute.add(f); return () => ecoute.delete(f); },
    libre() { const neuf = mode !== 'accueil'; mode = 'libre'; defi = null; remettre(); dire('mode', { mode }); if (neuf) reconstruire(); },
    defi(id) { const x = defis.find(d => d.id === id); if (!x) return; mode = 'defi'; defi = x; remettre(); dire('mode', { mode, defi }); reconstruire(); },
    accueil() { const neuf = mode !== 'accueil'; mode = 'accueil'; defi = null; remettre(); dire('mode', { mode }); if (neuf) reconstruire(); },
    /** Rebâtit : en libre on continue, en défi on recommence. */
    recommencer() { if (mode === 'libre') garderLibre(); if (mode === 'defi') this.defi(defi.id); else { remettre(); dire('mode', { mode }); reconstruire(); } },
    suivant() { const i = defis.indexOf(defi); this.defi(defis[(i + 1) % defis.length].id); },
    peutLancer(id) { if (fin || perdu) return false; return mode !== 'defi' || (defi.fleaux.includes(id) && coups < defi.coups); },
    lance(id) { if (mode === 'accueil') { mode = 'libre'; dire('mode', { mode }); } coups++; attente = calme = choc = 0; dire('coup', { id, coups, reste: defi ? defi.coups - coups : Infinity }); },
    /** Où regarder au début d'un défi. */
    get regard() { const b = defi?.regard && choisis(defi.regard)[0]; return b ? [b.p[0], 13 + Math.min(0, (b.hauteur ?? 6) / 2 - 6), b.p[2]] : null; },
    notes: id => notes.defis[id] ?? { etoiles: 0, score: 0 }, defis,
    /** Où en est chaque but du défi en cours. */
    get progres() { return defi ? defi.but.map(progres).filter(Boolean) : []; },
    get proteges() { return proteges(); },
    get perdu() { return perdu?.nom; },
    get entame() { return entame(); },
    get mode() { return mode; }, get enCours() { return defi; }, get score() { return score; }, get coups() { return coups; }, get reste() { return defi ? defi.coups - coups : Infinity; }, get fin() { return fin; }, get record() { return notes.libre; }, get ruine() { return part(); },
    fermer() { garderLibre(); for (const f of libere) f(); },
  };
  function garderLibre() { if (score > notes.libre) { notes.libre = score; memoire.ecrire(notes); } }
}

/** Ce qui reste d'une partie à l'autre. Un stockage refusé ne gêne pas le jeu. */
export function coffre(cle) {
  return { lire() { try { return JSON.parse(localStorage.getItem(cle)) ?? {}; } catch { return {}; } }, ecrire(x) { try { localStorage.setItem(cle, JSON.stringify(x)); } catch { /* partie sans mémoire */ } } };
}
