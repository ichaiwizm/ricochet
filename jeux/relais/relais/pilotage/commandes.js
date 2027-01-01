// Ce qui continue tant que le doigt appuie, puis ce qui ne part qu'une fois.
const MARCHE = ['KeyW', 'KeyA', 'KeyS', 'KeyD'];
const CONTINUES = new Set([...MARCHE, 'ShiftLeft', 'ShiftRight',
  'ArrowLeft', 'ArrowRight', 'ArrowUp', 'ArrowDown']);
const ACTIONS = new Map([
  ['KeyE', 'agir'], ['Space', 'agir'], ['KeyR', 'rejouer'],
  ['KeyF', 'ralentir'], ['KeyC', 'recentrer'], ['KeyV', 'revoir'], ['KeyM', 'son'],
  ...Array.from({ length:5 }, (_, i) => ['Digit' + (i+1), 'instant-' + i]),
]);

function position(e) {
  if (e.code && e.code !== 'Unidentified') return e.code;
  // Secours pour une vue qui ne fournit que la lettre et le profil de Ricochet.
  if (e.key === ' ') return 'Space';
  if (e.key === 'Shift') return e.location === 2 ? 'ShiftRight' : 'ShiftLeft';
  if (e.key?.length !== 1) return e.key;
  const lettre = e.key.toUpperCase();
  const i = [...(window.ricochetEntrees?.lettres() || 'WASD')].indexOf(lettre);
  return MARCHE[i] || 'Key' + lettre;
}

export function commandes({ toile, action, tourner, arreter, course = false }) {
  const retirer = [], touches = new Set(), tactile = toile.style.touchAction;
  toile.style.touchAction = 'none';
  function sur(cible, nom, f, options) {
    cible.addEventListener(nom, f, options);
    retirer.push(() => cible.removeEventListener(nom, f, options));
  }
  let geste = null, suspendu = false;
  let menu = Boolean(window.ricochetEntrees?.ouvert);
  const actif = () => !suspendu && !menu && !document.hidden;
  function annulerGeste() {
    const id = geste?.id;
    geste = null;
    if (id !== undefined && toile.hasPointerCapture?.(id)) toile.releasePointerCapture(id);
  }
  function relacher() {
    touches.clear();
    arreter();
    annulerGeste();
  }
  function suspendre(oui) {
    suspendu = oui;
    if (oui) relacher();
  }

  sur(window, 'keydown', e => {
    if (!actif() || e.metaKey || e.ctrlKey || e.altKey || e.isComposing || e.defaultPrevented ||
        e.target?.closest?.('input,textarea,select,button,[contenteditable]')) return;
    const touche = position(e);
    if (!CONTINUES.has(touche) && !ACTIONS.has(touche)) return;
    if (!touche.startsWith('Shift')) e.preventDefault();
    if (e.repeat || touches.has(touche)) return;
    touches.add(touche);
    if (course && touche === "Space") action("sauter");
    else if (ACTIONS.has(touche) && (!course || touche === "KeyE")) action(ACTIONS.get(touche));
  });
  sur(window, 'keyup', e => touches.delete(position(e)));

  // Les deux doigts suffisent, y compris dans WebKit sans capture relative de souris.
  // Aucun lissage du regard ni inertie ajoutée après le dernier événement.
  sur(toile, 'wheel', e => {
    if (!actif()) return;
    e.preventDefault();
    if (e.ctrlKey || e.metaKey || e.webkitMomentumPhase > 0) return;
    const unite = e.deltaMode === 1 ? 16 : e.deltaMode === 2 ? 120 : 1;
    const angle = x => Math.max(-160, Math.min(160, x * unite)) * 0.003;
    tourner(angle(e.deltaX), -angle(e.deltaY));
  }, { passive: false });
  for (const nom of ['gesturestart', 'gesturechange', 'gestureend'])
    sur(toile, nom, e => e.preventDefault(), { passive: false });
  sur(toile, 'contextmenu', e => e.preventDefault());
  sur(toile, 'pointerdown', e => {
    if (!actif() || geste || e.isPrimary === false || (e.button !== 0 && e.button !== 2)) return;
    e.preventDefault();
    geste = { id: e.pointerId, clic: e.button === 0, debut: e.timeStamp,
      x: e.clientX, y: e.clientY };
    toile.setPointerCapture?.(e.pointerId);
  });
  function glisser(e) {
    if (geste?.id !== e.pointerId || !actif()) return;
    const dx = e.clientX - geste.x, dy = e.clientY - geste.y;
    // Un clic qui tremble un peu n'oriente pas la vue et un glissement ne déclenche rien.
    if (geste.clic && Math.hypot(dx, dy) < 5) return;
    geste.clic = false;
    geste.x = e.clientX;
    geste.y = e.clientY;
    tourner(dx * 0.003, -dy * 0.003);
  }
  sur(toile, 'pointermove', glisser);
  sur(toile, 'pointerup', e => {
    if (geste?.id !== e.pointerId) return;
    glisser(e);
    const agir = actif() && geste.clic && e.button === 0 && e.timeStamp - geste.debut <= 500;
    annulerGeste();
    if (agir) action('agir');
  });
  for (const nom of ['pointercancel', 'lostpointercapture'])
    sur(toile, nom, e => { if (geste?.id === e.pointerId) annulerGeste(); });

  sur(window, 'blur', relacher);
  sur(window, 'pagehide', relacher);
  sur(window, 'ricochet-clavier', relacher);
  sur(document, 'visibilitychange', () => { if (document.hidden) relacher(); });
  sur(window, 'ricochet-pause', () => {
    relacher();
    window.ricochetEntrees?.menu(true);
  });
  sur(window, 'ricochet-menu', e => {
    menu = Boolean(e.detail);
    if (menu) relacher();
  });
  function detruire() {
    suspendre(true);
    for (const enlever of retirer.splice(0)) enlever();
    toile.style.touchAction = tactile;
  }
  return { appui: c => Number(touches.has(c)), get actif() { return actif(); },
    suspendre, relacher, detruire };
}
