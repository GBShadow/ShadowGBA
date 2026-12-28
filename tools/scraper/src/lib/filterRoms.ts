export type StatusFilter = 'all' | 'todo' | 'ok';

export interface FilterableRom {
  filename: string;
  basename: string;
  status: 'pending' | 'running' | 'downloaded' | 'skipped' | 'missing' | 'error';
  metadata?: {
    title?: string;
  };
}

export function filterRoms<T extends FilterableRom>(
  items: T[],
  query: string,
  statusFilter: StatusFilter
): T[] {
  const q = query.trim().toLowerCase();
  return items.filter((item) => {
    if (statusFilter === 'todo') {
      if (item.status !== 'pending' && item.status !== 'missing' && item.status !== 'error') {
        return false;
      }
    } else if (statusFilter === 'ok') {
      if (item.status !== 'downloaded' && item.status !== 'skipped') {
        return false;
      }
    }
    if (!q) return true;
    const fname = item.filename.toLowerCase();
    const title = (item.metadata?.title ?? '').toLowerCase();
    return fname.includes(q) || title.includes(q);
  });
}
