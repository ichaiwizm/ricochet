// Géométrie de contact des parcours d’Ajian Motion 6.5.0, en mètres.
// Même repère pour les pieds, la marche libre et l’auteur qui habille le lieu.
// Voir skills65/engine/deck13.py, treads13.py et vault12.py dans la distribution.
// Les appuis ne dépendent ni d’un matériau, ni de la caméra, ni de Three.js.

const proche = (a, b) => Math.abs(a - b) < 0.000002;
const triplet = v => Array.isArray(v) && v.length === 3 && v.every(Number.isFinite);
function exiger(ok, message) {
  if (!ok) throw new Error('Sol Ajian · ' + message);
}

function rectangle(x, y, z, largeur, profondeur, angle, genre, numero) {
  exiger([x, y, z, largeur, profondeur, angle].every(Number.isFinite)
    && largeur > 0 && profondeur > 0, 'Emprise invalide.');
  return Object.freeze({ x, y, z, largeur, profondeur, angle, genre, numero });
}

// Cap du segment en degrés, angle local des éléments en radians. Les points
// produits sont relatifs à la racine du personnage, comme les poses de la séquence.
export function extraireSol(prise, { origine = [0,0,0], cap = 0 } = {}) {
  const support = prise.accessoires?.environment;
  const defis = prise.settings?.parts;
  exiger(prise.controller === 'skills-6.5' && prise.preset?.startsWith('chain/')
    && Array.isArray(defis) && support?.shape === 'assembly' && Array.isArray(support.parts),
    'Parcours de la famille chain attendu.');
  exiger(triplet(origine) && Number.isFinite(cap), 'Placement de parcours invalide.');
  exiger(support.positions.every(v => proche(v, 0)) &&
    support.rotations.every((v, i) => i % 4 === 3 ? v !== 0 : v === 0),
    'La piste du terrain doit être immobile et sans rotation.');
  exiger(defis.every(d => ['Rail','Treads','Leap','StepOff'].includes(d.kind)),
    'Les échelles et les abris demandent des contacts supplémentaires.');
  const angle = cap * Math.PI / 180;
  const c = Math.cos(angle), s = Math.sin(angle);
  const sols = [], obstacles = [];
  let plateau = 0;
  for (const [numero, p] of support.parts.entries()) {
    exiger(triplet(p.c) && triplet(p.size) && Number.isFinite(p.turn ?? 0),
      'Élément du terrain illisible.');
    const [x,y,z] = p.c, [l,h,d] = p.size;
    function zone(genre, sommet) {
      return rectangle(origine[0] + x*c + z*s, origine[1] + sommet, origine[2] + z*c - x*s,
        l, d, angle + (p.turn ?? 0), genre, numero);
    }
    // Le générateur décale la dalle de finition de 0,276 mm par assise pour
    // le dessin. Retirer ce décalage sur le plan de marche, même en descente.
    if (l > 1.2 && proche(h, 0.086)) {
      sols.push(zone('palier', y + h/2 - (plateau++ % 6) * 0.000276));
    } else if (l > 1.2 && proche(h, 0.062) && d >= 0.285 && d <= 0.34) {
      sols.push(zone('marche', y + h/2));
    } else if (proche(l, 2) && proche(h, 0.022)) {
      obstacles.push(zone('appui', y + 0.009));
    } else if (proche(l, 2.49) && defis.some(a => a.kind === 'Leap'
        && a.surface === 'bar' && proche(h, a.high) && proche(d, a.width))) {
      obstacles.push(zone('haie', y + h/2));
    }
  }
  const marches = defis.reduce((n, d) => n + (d.kind === 'Treads' ? d.count - 1 : 0), 0);
  const murs = defis.filter(d => d.kind === 'Rail' || (d.kind === 'Leap' && d.surface === 'bar'));
  exiger(plateau > 0 && sols.length === plateau + marches && obstacles.length === murs.length,
    'Les appuis ne correspondent pas aux étapes du parcours.');
  return { sols:Object.freeze(sols), obstacles:Object.freeze(obstacles) };
}

function preparer(r) {
  const { x, y, z, largeur, profondeur, angle = 0, genre, numero } = r;
  const zone = rectangle(x, y, z, largeur, profondeur, angle, genre, numero);
  return { ...zone, a:largeur/2, b:profondeur/2, c:Math.cos(angle), s:Math.sin(angle) };
}

// Chaque lieu peut prolonger les paliers, poser des passages de côté ou des
// garde-corps. La largeur et la profondeur décrivent les dimensions totales.
// Il ne peut exister qu’un niveau praticable à une position horizontale donnée.
export function terrain({ sols, obstacles = [] }) {
  const dalles = sols.map(preparer), parois = obstacles.map(preparer);
  const bord = 0.0001; // Tolérance des angles et des centres arrondis dans la prise.
  function sol(x, z) {
    let y = -Infinity;
    for (const r of dalles) {
      const dx = x - r.x, dz = z - r.z;
      if (Math.abs(dx*r.c - dz*r.s) <= r.a + bord &&
          Math.abs(dx*r.s + dz*r.c) <= r.b + bord) y = Math.max(y, r.y);
    }
    return y;
  }
  const couronne = Array.from({length:12}, (_, i) =>
    [Math.cos(i * Math.PI/6), Math.sin(i * Math.PI/6)]);
  function bloque(x, z, rayon) {
    const y = sol(x, z);
    if (!Number.isFinite(y)) return true;
    for (const r of parois) {
      const dx = x - r.x, dz = z - r.z;
      const u = Math.max(0, Math.abs(dx*r.c - dz*r.s) - r.a);
      const v = Math.max(0, Math.abs(dx*r.s + dz*r.c) - r.b);
      if (u*u + v*v < rayon*rayon) return true;
    }
    // Les bords entre dalles jointives restent franchissables. Un vide ou
    // une marche trop haute pour le visiteur arrête aussi le bord de son corps.
    for (const [cx, cz] of couronne)
      if (Math.abs(sol(x + cx*rayon, z + cz*rayon) - y) > 0.36) return true;
    return false;
  }
  return { sol, bloque };
}
