import { test } from 'node:test';
import assert from 'node:assert/strict';
import { ADRESSE, SCORE_MAX, ecrire, lire, page } from './defi-partage.js';
import DEFIS from './defis.js';
const IDS = DEFIS.map(d => d.id), de = u => lire(new URL(u).search, IDS);
test('Chaque défi fait l’aller-retour dans son lien', () => {
  for (const id of IDS) for (const langue of ['fr', 'en']) assert.deepEqual(de(ecrire({ id, ville: 1, score: 1250 }, langue)), { id, ville: 1, score: 1250 });
  assert.equal(de(ecrire({ id: IDS[0], score: 1e7 }, 'fr')).score, SCORE_MAX);
});
test('Une page ordinaire n’est pas un défi', () => { for (const q of ['', '?lang=fr', '?graine=3', '?jouer=dominos']) assert.equal(lire(q, IDS), null); });
test('Un lien trafiqué est refusé en entier', () => {
  const bon = { defi: 'dominos', ville: '1', score: '500' }, q = x => '?' + new URLSearchParams({ ...bon, ...x });
  assert.equal(lire(q({}), IDS).score, 500);
  for (const x of [{ defi: '' }, { defi: '__proto__' }, { defi: 'constructor' }, { defi: '<img src=x onerror=alert(1)>' }, { defi: '../../x' }, { ville: '0' }, { ville: '-1' }, { ville: '1e3' }, { ville: '10000' }, { ville: '1.5' }, { ville: 'NaN' }, { score: '0' }, { score: '7' }, { score: '0500' }, { score: '99999999999999999999' }, { score: 'Infinity' }, { score: '５００' }, { score: '500 ' }, { score: '<b>5</b>' }]) assert.deepEqual(lire(q(x), IDS), { refus: true }, JSON.stringify(x));
  assert.deepEqual(lire('?defi=dominos', IDS), { refus: true }); assert.deepEqual(lire(q({}) + '&score=900', IDS), { refus: true }); assert.deepEqual(lire(q({}) + '&x=' + 'a'.repeat(9e4), IDS), { refus: true });
});
test('Le lien envoyé mène toujours à une page publique', () => {
  const l = u => page(new URL(u));
  assert.equal(l('https://ichaiwizm.github.io/ricochet/catastrophes/catastrophes.html?graine=1#a'), ADRESSE);
  for (const u of ['http://127.0.0.1:4173/', 'ricochet://jeux/catastrophes.html', 'file:///C:/jeux/catastrophes.html', 'http://localhost/catastrophes.html']) assert.equal(l(u), ADRESSE);
  assert.ok(!ecrire({ id: 'dominos', score: 5 }, 'fr', ADRESSE).includes('graine'));
});
