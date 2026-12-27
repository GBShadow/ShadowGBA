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

export class ScraperStore {
  romDir = $state('');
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

  selectedItem = $derived(
    this.items.find((i) => i.basename === this.selectedBasename) ?? this.items[0] ?? null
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
    if (data.romDir) this.romDir = data.romDir;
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
