import assert from 'node:assert/strict';
import test from 'node:test';
import { filterRoms, type FilterableRom } from '../src/lib/filterRoms.js';

const sample: FilterableRom[] = [
  { filename: 'Pokemon Emerald.gba', basename: 'Pokemon Emerald', status: 'downloaded', metadata: { title: 'Pocket Monsters' } },
  { filename: 'Metroid Fusion.gba', basename: 'Metroid Fusion', status: 'pending' },
  { filename: 'Zelda Minish.gba', basename: 'Zelda Minish', status: 'missing' },
  { filename: 'Broken Hack.gba', basename: 'Broken Hack', status: 'error' },
  { filename: 'Advance Wars.gba', basename: 'Advance Wars', status: 'skipped' }
];

test('filterRoms filters by status bucket and case-insensitive filename/title', () => {
  assert.equal(filterRoms(sample, '', 'all').length, 5);
  assert.deepEqual(filterRoms(sample, '', 'todo').map((i) => i.basename), ['Metroid Fusion', 'Zelda Minish', 'Broken Hack']);
  assert.deepEqual(filterRoms(sample, '', 'ok').map((i) => i.basename), ['Pokemon Emerald', 'Advance Wars']);
  assert.deepEqual(filterRoms(sample, 'POCKET', 'all').map((i) => i.basename), ['Pokemon Emerald']);
  assert.deepEqual(filterRoms(sample, 'zelda', 'todo').map((i) => i.basename), ['Zelda Minish']);
  assert.deepEqual(filterRoms(sample, 'nope', 'all'), []);
});
