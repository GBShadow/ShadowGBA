import assert from 'node:assert/strict';
import test from 'node:test';
import { truncateLabel, wrapMetadataLines } from '../src/lib/metadataWrap.js';

test('truncateLabel truncates with ellipsis at exact column width', () => {
  assert.equal(truncateLabel('Pokemon Emerald', 20), 'Pokemon Emerald');
  assert.equal(truncateLabel('Pokemon - Emerald Version (USA, Europe)', 20), 'Pokemon - Emerald...');
});

test('wrapMetadataLines fits exact 38-char lines without ellipsis', () => {
  const line = 'a'.repeat(38);
  const res = wrapMetadataLines(`${line} ${line} ${line}`, 38, 3);
  assert.equal(res.length, 3);
  assert.equal(res[2], line);
  assert.ok(!res[2].endsWith('...'));
});

test('wrapMetadataLines truncates overflow on line 3 with ellipsis', () => {
  const longText = 'An epic adventure across the Hoenn region catching rare Pokemon, battling Gym Leaders, and stopping Team Aqua and Team Magma forever.';
  const res = wrapMetadataLines(longText, 38, 3);
  assert.equal(res.length, 3);
  assert.ok(res[0].length <= 38);
  assert.ok(res[1].length <= 38);
  assert.ok(res[2].length === 38);
  assert.ok(res[2].endsWith('...'));
});

test('wrapMetadataLines hard-breaks a single word longer than 38 characters', () => {
  const word = 'X'.repeat(50);
  const res = wrapMetadataLines(word, 38, 3);
  assert.equal(res.length, 2);
  assert.equal(res[0], 'X'.repeat(38));
  assert.equal(res[1], 'X'.repeat(12));
});
