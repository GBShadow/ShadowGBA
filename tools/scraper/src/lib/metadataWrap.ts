export const META_WRAP_COLS = 38;
export const META_WRAP_MAX_LINES = 3;
export const PSP_TITLE_COLS = 34;

export function truncateLabel(src: string, maxChars: number): string {
  if (maxChars < 4) return '';
  if (src.length <= maxChars) return src;
  return src.slice(0, maxChars - 3) + '...';
}

/**
 * Mirrors source/src/metadata.c metadata_wrap_lines() exactly so the web
 * preview breaks and truncates descriptions identically to the PSP screen.
 */
export function wrapMetadataLines(
  text: string,
  maxCols = META_WRAP_COLS,
  maxLines = META_WRAP_MAX_LINES
): string[] {
  const out: string[] = [];
  if (!text || maxCols <= 0 || maxLines <= 0) return out;
  const cols = Math.min(maxCols, 42);
  let pos = 0;

  while (pos < text.length && out.length < maxLines) {
    while (pos < text.length && text[pos] === ' ') pos++;
    if (pos >= text.length) break;

    if (text.length - pos <= cols) {
      out.push(text.slice(pos));
      break;
    }

    if (out.length === maxLines - 1) {
      const keep = cols > 3 ? cols - 3 : cols;
      out.push(cols > 3 ? text.slice(pos, pos + keep) + '...' : text.slice(pos, pos + keep));
      break;
    }

    let split = pos + cols;
    while (split > pos && text[split] !== ' ') split--;
    if (split === pos) split = pos + cols;

    out.push(text.slice(pos, split));
    pos = split;
  }

  return out;
}
