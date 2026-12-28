import assert from 'node:assert/strict';
import test from 'node:test';
import { MAX_RECENT_DIRS, pushRecentDir } from '../src/lib/recentDirs.js';

test('pushRecentDir deduplicates, moves existing to front, ignores blanks, and caps at 8', () => {
  let dirs: string[] = [];
  for (let i = 1; i <= 10; i++) {
    dirs = pushRecentDir(dirs, `/roms/dir-${i}`);
  }
  assert.equal(dirs.length, MAX_RECENT_DIRS);
  assert.equal(dirs[0], '/roms/dir-10');
  assert.equal(dirs[7], '/roms/dir-3');

  dirs = pushRecentDir(dirs, '/roms/dir-5');
  assert.equal(dirs.length, MAX_RECENT_DIRS);
  assert.equal(dirs[0], '/roms/dir-5');
  assert.equal(dirs.filter((d) => d === '/roms/dir-5').length, 1);

  dirs = pushRecentDir(dirs, '   ');
  assert.equal(dirs.length, MAX_RECENT_DIRS);
  assert.equal(dirs[0], '/roms/dir-5');
});
