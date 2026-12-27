import fs from 'node:fs';
import path from 'node:path';
import { createRequire } from 'node:module';

const require = createRequire(import.meta.url);
const sharp = require('C:\\Users\\timao\\doop\\node_modules\\sharp');

const repoRoot = path.resolve(path.dirname(new URL(import.meta.url).pathname.replace(/^\/([A-Za-z]:)/, '$1')), '..');
const src = path.join(repoRoot, 'docs', 'assets', 'NO_COVER.PNG');
const dst = path.join(repoRoot, 'source', 'src', 'no_cover_art.h');

const { data, info } = await sharp(src)
  .resize(124, 84, { fit: 'cover', position: 'centre', kernel: 'lanczos3' })
  .removeAlpha()
  .raw()
  .toBuffer({ resolveWithObject: true });

const pixels = [];
for (let i = 0; i < data.length; i += 3) {
  const r = data[i] >> 3;
  const g = data[i + 1] >> 3;
  const b = data[i + 2] >> 3;
  const c15 = (b << 10) | (g << 5) | r;
  pixels.push(`0x${c15.toString(16).padStart(4, '0')}`);
}

const lines = [];
for (let i = 0; i < pixels.length; i += 12) {
  lines.push('  ' + pixels.slice(i, i + 12).join(', ') + (i + 12 < pixels.length ? ',' : ''));
}

const header = `/* Auto-generated from docs/assets/NO_COVER.PNG by scripts/gen-cover-header.mjs */
#ifndef NO_COVER_ART_H
#define NO_COVER_ART_H

#define NO_COVER_WIDTH  (${info.width})
#define NO_COVER_HEIGHT (${info.height})

static const u16 no_cover_pixels[NO_COVER_WIDTH * NO_COVER_HEIGHT] = {
${lines.join('\n')}
};

#endif /* NO_COVER_ART_H */
`;

fs.writeFileSync(dst, header, 'utf8');
console.log(`Generated ${dst}: ${info.width}x${info.height} (${pixels.length} pixels)`);
