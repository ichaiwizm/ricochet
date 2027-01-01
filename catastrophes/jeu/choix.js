/* Ce que propose la barre : un choix par fléau, plus l'averse de météores, rangée en dernier, à sa touche.
   L'averse n'est pas un fléau de plus : elle appelle `pluie` du météore, qui reste seul à avancer. */
export const AVERSE = 'averse';

// Sur un clavier français, Digit6 peut produire le signe moins ou le chiffre 6.
// La vue et la barre des fléaux doivent donner la même priorité au signe saisi.
export function cranDeZoom({ key, code }) {
  if (key === '-' || key === '−' || code === 'NumpadSubtract') return -1;
  if (key === '+' || key === '=' || code === 'NumpadAdd') return 1;
  if (!key || key === 'Unidentified') return code === 'Minus' ? -1 : code === 'Equal' ? 1 : 0;
  return 0;
}

export function choix(fleaux) {
  const l = [...fleaux]; l.forEach((f, i) => { f.touche ??= String(i + 1); });
  const m = l.find(f => f.id === 'meteore');
  if (m?.pluie) l.push({ id: AVERSE, nom: 'Pluie de météores', touche: '6', large: true, portee: f => 12 + 10 * f, lancer: x => m.pluie(x), get actif() { return m.actif; } });
  return l;
}
