export const MAX_RECENT_DIRS = 8;

export function pushRecentDir(current: string[], dir: string, maxItems = MAX_RECENT_DIRS): string[] {
  const clean = dir.trim();
  if (!clean) return current.slice(0, maxItems);
  return [clean, ...current.filter((d) => d !== clean)].slice(0, maxItems);
}
