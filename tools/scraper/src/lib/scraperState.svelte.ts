export interface ProviderConfig {
  id: 'screenscraper' | 'thegamesdb' | 'libretro';
  label: string;
  configured: boolean;
  hasAccount?: boolean;
  username?: string;
  hint: string;
}

export interface RomItem {
  filename: string;
  basename: string;
  crc32: string;
  status: 'pending' | 'running' | 'downloaded' | 'skipped' | 'missing' | 'error';
  provider?: string;
  reason?: string;
  hasCover: boolean;
  hasMetadata: boolean;
  metadata?: {
    title: string;
    year: string;
    developer: string;
    genre: string;
    players: string;
    rating: string;
    description: string;
  };
}

import { MAX_RECENT_DIRS, pushRecentDir } from './recentDirs';
import { filterRoms, type StatusFilter } from './filterRoms';

const RECENT_DIRS_KEY = 'shadowgba.recentDirs';

function loadRecentDirs(): string[] {
  try {
    if (typeof localStorage === 'undefined') return [];
    const raw = localStorage.getItem(RECENT_DIRS_KEY);
    if (!raw) return [];
    const parsed = JSON.parse(raw);
    if (!Array.isArray(parsed)) return [];
    return parsed.filter((v): v is string => typeof v === 'string' && v.trim().length > 0).slice(0, MAX_RECENT_DIRS);
  } catch {
    return [];
  }
}

function saveRecentDirs(dirs: string[]): void {
  try {
    if (typeof localStorage === 'undefined') return;
    localStorage.setItem(RECENT_DIRS_KEY, JSON.stringify(dirs));
  } catch {
    // Ignore storage quota / privacy mode errors.
  }
}

export class ScraperStore {
  romDir = $state('');
  filterQuery = $state('');
  statusFilter = $state<StatusFilter>('all');
  recentDirs = $state<string[]>(loadRecentDirs());
  itemBusy = $state(false);
  itemMsg = $state('');
  region = $state<'us' | 'eu' | 'jp' | 'br'>('us');
  overwrite = $state(false);
  exportXml = $state(true);
  selectedSources = $state<Record<'screenscraper' | 'thegamesdb' | 'libretro', boolean>>({
    screenscraper: true,
    thegamesdb: true,
    libretro: true
  });
  providers = $state<ProviderConfig[]>([]);
  items = $state<RomItem[]>([]);
  selectedBasename = $state('');
  running = $state(false);
  scanned = $state(false);
  errorMsg = $state('');
  done = $state(0);
  total = $state(0);
  downloaded = $state(0);
  skipped = $state(0);
  missing = $state(0);
  failed = $state(0);
  xmlExported = $state(false);
  coverBust = $state(0);
  authOpen = $state(false);
  authBusy = $state(false);
  authMessage = $state('');
  authError = $state('');

  filteredItems = $derived(filterRoms(this.items, this.filterQuery, this.statusFilter));

  selectedItem = $derived(
    this.items.find((i) => i.basename === this.selectedBasename) ??
      this.filteredItems[0] ??
      this.items[0] ??
      null
  );

  activeSources = $derived(
    (Object.keys(this.selectedSources) as Array<'screenscraper' | 'thegamesdb' | 'libretro'>).filter(
      (k) => this.selectedSources[k]
    )
  );

  async loadConfig(): Promise<void> {
    const res = await fetch('/api/config');
    if (!res.ok) return;
    const data = (await res.json()) as { providers: ProviderConfig[] };
    this.providers = data.providers;
  }

  async scan(): Promise<void> {
    this.errorMsg = '';
    if (!this.romDir.trim()) {
      this.errorMsg = 'Informe o caminho da pasta de ROMs GBA.';
      return;
    }
    const res = await fetch('/api/scan', {
      method: 'POST',
      headers: { 'Content-Type': 'application/json' },
      body: JSON.stringify({ romDir: this.romDir.trim() })
    });
    const data = (await res.json()) as {
      error?: string;
      romDir?: string;
      roms?: Array<{
        filename: string;
        basename: string;
        crc32: string;
        hasCover: boolean;
        hasMetadata: boolean;
      }>;
    };
    if (!res.ok) {
      this.errorMsg = data.error ?? 'Falha ao escanear pasta.';
      return;
    }
    if (data.romDir) {
      this.romDir = data.romDir;
      this.rememberDir(data.romDir);
    }
    const roms = data.roms ?? [];
    this.items = roms.map((r) => ({
      ...r,
      status: r.hasCover && r.hasMetadata ? 'skipped' : 'pending'
    }));
    this.total = this.items.length;
    this.done = 0;
    this.downloaded = 0;
    this.skipped = 0;
    this.missing = 0;
    this.failed = 0;
    this.xmlExported = false;
    this.scanned = true;
    this.selectedBasename = this.items[0]?.basename ?? '';
    await this.loadMetadataForSelected();
  }

  rememberDir(dir: string): void {
    const next = pushRecentDir(this.recentDirs, dir, MAX_RECENT_DIRS);
    this.recentDirs = next;
    saveRecentDirs(next);
  }

  async selectItem(basename: string): Promise<void> {
    this.selectedBasename = basename;
    this.itemMsg = '';
    await this.loadMetadataForSelected();
  }

  async loadMetadataForSelected(): Promise<void> {
    const item = this.selectedItem;
    if (!item || !this.romDir.trim() || !item.hasMetadata) return;
    try {
      const res = await fetch(
        `/api/metadata?romDir=${encodeURIComponent(this.romDir.trim())}&basename=${encodeURIComponent(item.basename)}`
      );
      if (!res.ok) return;
      const data = (await res.json()) as { metadata?: RomItem['metadata'] };
      if (data.metadata) {
        this.items = this.items.map((it) =>
          it.basename === item.basename ? { ...it, metadata: data.metadata } : it
        );
      }
    } catch {
      // Non-fatal preview enrichment.
    }
  }

  async rescrapeSelected(): Promise<void> {
    const item = this.selectedItem;
    if (!item || !this.romDir.trim()) return;
    if (this.activeSources.length === 0) {
      this.errorMsg = 'Selecione pelo menos uma fonte.';
      return;
    }
    this.errorMsg = '';
    this.itemMsg = '';
    this.itemBusy = true;
    try {
      const res = await fetch('/api/scrape-one', {
        method: 'POST',
        headers: { 'Content-Type': 'application/json' },
        body: JSON.stringify({
          romDir: this.romDir.trim(),
          basename: item.basename,
          sources: this.activeSources,
          region: this.region
        })
      });
      const data = (await res.json()) as { error?: string; item?: RomItem };
      if (!res.ok || !data.item) {
        this.errorMsg = data.error ?? 'Falha ao refazer scrape deste jogo.';
        return;
      }
      const updated = data.item;
      this.items = this.items.map((it) => (it.basename === updated.basename ? updated : it));
      this.coverBust = Date.now();
      this.itemMsg =
        updated.status === 'downloaded'
          ? `Atualizado via ${updated.provider ?? 'fonte'}.`
          : (updated.reason ?? 'Nao encontrado nas fontes.');
    } finally {
      this.itemBusy = false;
    }
  }

  async openCoversFolder(): Promise<void> {
    this.errorMsg = '';
    this.itemMsg = '';
    if (!this.romDir.trim()) {
      this.errorMsg = 'Informe o caminho da pasta de ROMs GBA.';
      return;
    }
    const res = await fetch('/api/open-covers', {
      method: 'POST',
      headers: { 'Content-Type': 'application/json' },
      body: JSON.stringify({ romDir: this.romDir.trim() })
    });
    const data = (await res.json()) as { error?: string; ok?: boolean };
    if (!res.ok || !data.ok) {
      this.errorMsg = data.error ?? 'Nao foi possivel abrir a pasta covers/.';
      return;
    }
    this.itemMsg = 'Pasta covers/ aberta.';
  }

  async uploadCoverForSelected(file: File): Promise<void> {
    const item = this.selectedItem;
    if (!item || !this.romDir.trim()) return;
    this.errorMsg = '';
    this.itemMsg = '';
    if (file.size > 4 * 1024 * 1024) {
      this.errorMsg = 'A imagem deve ter no maximo 4 MB.';
      return;
    }
    this.itemBusy = true;
    try {
      const buf = new Uint8Array(await file.arrayBuffer());
      let bin = '';
      for (let i = 0; i < buf.length; i++) bin += String.fromCharCode(buf[i]);
      const dataBase64 = btoa(bin);
      const res = await fetch('/api/cover/upload', {
        method: 'POST',
        headers: { 'Content-Type': 'application/json' },
        body: JSON.stringify({
          romDir: this.romDir.trim(),
          basename: item.basename,
          dataBase64
        })
      });
      const data = (await res.json()) as { error?: string; ok?: boolean };
      if (!res.ok || !data.ok) {
        this.errorMsg = data.error ?? 'Falha ao enviar capa.';
        return;
      }
      this.items = this.items.map((it) =>
        it.basename === item.basename ? { ...it, hasCover: true } : it
      );
      this.coverBust = Date.now();
      this.itemMsg = 'Capa manual salva em 124×84 PNG.';
    } finally {
      this.itemBusy = false;
    }
  }

  async startScrape(): Promise<void> {
    this.errorMsg = '';
    if (!this.romDir.trim()) {
      this.errorMsg = 'Informe o caminho da pasta de ROMs GBA.';
      return;
    }
    if (this.activeSources.length === 0) {
      this.errorMsg = 'Selecione pelo menos uma fonte.';
      return;
    }
    const res = await fetch('/api/scrape', {
      method: 'POST',
      headers: { 'Content-Type': 'application/json' },
      body: JSON.stringify({
        romDir: this.romDir.trim(),
        sources: this.activeSources,
        region: this.region,
        overwrite: this.overwrite,
        exportXml: this.exportXml
      })
    });
    const data = (await res.json()) as { error?: string };
    if (!res.ok) {
      this.errorMsg = data.error ?? 'Nao foi possivel iniciar a busca.';
      return;
    }
    this.running = true;
    this.scanned = true;
  }

  async pollStatus(): Promise<void> {
    const res = await fetch('/api/status');
    if (!res.ok) return;
    const s = (await res.json()) as {
      running: boolean;
      total: number;
      done: number;
      downloaded: number;
      skipped: number;
      missing: number;
      failed: number;
      xmlExported: boolean;
      items: RomItem[];
    };
    const prevRunning = this.running;
    this.running = s.running;
    this.total = s.total;
    this.done = s.done;
    this.downloaded = s.downloaded;
    this.skipped = s.skipped;
    this.missing = s.missing;
    this.failed = s.failed;
    this.xmlExported = s.xmlExported;
    if (s.items.length > 0) {
      this.items = s.items;
      if (!this.selectedBasename && s.items[0]) {
        this.selectedBasename = s.items[0].basename;
      }
    }
    if (prevRunning || s.running) {
      this.coverBust = Date.now();
    }
  }

  async loginScreenScraper(payload: {
    user: string;
    pass: string;
    devId: string;
    devPass: string;
  }): Promise<boolean> {
    this.authBusy = true;
    this.authMessage = '';
    this.authError = '';
    try {
      const res = await fetch('/api/auth/login', {
        method: 'POST',
        headers: { 'Content-Type': 'application/json' },
        body: JSON.stringify({ provider: 'screenscraper', ...payload })
      });
      const data = (await res.json()) as {
        ok?: boolean;
        error?: string;
        message?: string;
        providers?: ProviderConfig[];
      };
      if (!res.ok) {
        this.authError = data.error ?? 'Falha ao entrar no ScreenScraper.';
        return false;
      }
      if (data.providers) this.providers = data.providers;
      this.authMessage = data.message ?? 'ScreenScraper salvo.';
      return true;
    } finally {
      this.authBusy = false;
    }
  }

  async loginTheGamesDb(apiKey: string): Promise<boolean> {
    this.authBusy = true;
    this.authMessage = '';
    this.authError = '';
    try {
      const res = await fetch('/api/auth/login', {
        method: 'POST',
        headers: { 'Content-Type': 'application/json' },
        body: JSON.stringify({ provider: 'thegamesdb', apiKey })
      });
      const data = (await res.json()) as {
        ok?: boolean;
        error?: string;
        message?: string;
        providers?: ProviderConfig[];
      };
      if (!res.ok) {
        this.authError = data.error ?? 'Falha ao validar API Key do TheGamesDB.';
        return false;
      }
      if (data.providers) this.providers = data.providers;
      this.authMessage = data.message ?? 'TheGamesDB conectado.';
      return true;
    } finally {
      this.authBusy = false;
    }
  }

  async logoutProvider(provider: 'screenscraper' | 'thegamesdb'): Promise<void> {
    this.authBusy = true;
    this.authMessage = '';
    this.authError = '';
    try {
      const res = await fetch('/api/auth/logout', {
        method: 'POST',
        headers: { 'Content-Type': 'application/json' },
        body: JSON.stringify({ provider })
      });
      const data = (await res.json()) as { providers?: ProviderConfig[]; error?: string };
      if (!res.ok) {
        this.authError = data.error ?? 'Falha ao desconectar.';
        return;
      }
      if (data.providers) this.providers = data.providers;
      this.authMessage = `Credenciais de ${provider} removidas.`;
    } finally {
      this.authBusy = false;
    }
  }
}
