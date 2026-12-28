<script lang="ts">
  import { ScraperStore } from './lib/scraperState.svelte';
  import PspPreview from './lib/PspPreview.svelte';

  const store = new ScraperStore();
  let coverFileInput = $state<HTMLInputElement | null>(null);
  let dragActive = $state(false);

  async function onCoverFilePicked(e: Event) {
    const input = e.currentTarget as HTMLInputElement;
    const file = input.files?.[0];
    input.value = '';
    if (file) await store.uploadCoverForSelected(file);
  }

  async function onCoverDrop(e: DragEvent) {
    e.preventDefault();
    dragActive = false;
    if (store.running || store.itemBusy) return;
    const file = e.dataTransfer?.files?.[0];
    if (file) await store.uploadCoverForSelected(file);
  }

  let ssUser = $state('');
  let ssPass = $state('');
  let ssDevId = $state('');
  let ssDevPass = $state('');
  let tgdbKey = $state('');

  let ssProvider = $derived(store.providers.find((p) => p.id === 'screenscraper') ?? null);
  let tgdbProvider = $derived(store.providers.find((p) => p.id === 'thegamesdb') ?? null);

  async function openAuth() {
    store.authMessage = '';
    store.authError = '';
    ssUser = ssProvider?.username ?? '';
    ssPass = '';
    ssDevPass = '';
    tgdbKey = '';
    store.authOpen = true;
  }

  async function submitScreenScraper(e: SubmitEvent) {
    e.preventDefault();
    const ok = await store.loginScreenScraper({
      user: ssUser,
      pass: ssPass,
      devId: ssDevId,
      devPass: ssDevPass
    });
    if (ok) {
      ssPass = '';
      ssDevPass = '';
    }
  }

  async function submitTgdb(e: SubmitEvent) {
    e.preventDefault();
    const ok = await store.loginTheGamesDb(tgdbKey);
    if (ok) tgdbKey = '';
  }

  $effect(() => {
    void store.loadConfig();
  });

  $effect(() => {
    if (!store.running) return;
    const id = window.setInterval(() => {
      void store.pollStatus();
    }, 600);
    return () => window.clearInterval(id);
  });

  function badgeLabel(status: string): string {
    switch (status) {
      case 'downloaded': return 'OK';
      case 'skipped': return 'SKIP';
      case 'running': return '...';
      case 'missing': return 'MISS';
      case 'error': return 'ERR';
      default: return 'GBA';
    }
  }

  function coverUrl(basename: string): string {
    return `/api/cover?romDir=${encodeURIComponent(store.romDir)}&basename=${encodeURIComponent(basename)}&t=${store.coverBust}`;
  }
</script>

<div class="shell">
  <header class="topbar">
    <div>
      <div class="brand">SHADOWGBA SCRAPER</div>
      <div class="subtitle">Capas 124×84 e metadados covers/&lt;rom&gt;.txt · Windows, Linux &amp; macOS</div>
    </div>
    <div class="row">
      <div class="subtitle">127.0.0.1 local</div>
      <button class="btn" onclick={() => openAuth()}>
        <svg width="10" height="10" viewBox="0 0 12 12" aria-hidden="true">
          <rect x="2" y="2" width="8" height="8" fill="none" stroke="currentColor" stroke-width="1.5" />
        </svg>
        CONTA / LOGIN
      </button>
    </div>
  </header>

  <section class="controls">
    <div class="row">
      <input
        class="path-input"
        type="text"
        list="recent-rom-dirs"
        placeholder="Aponte para ShadowGBA/roms/gba (ex.: E:\PSP\GAME\ShadowGBA\roms\gba)"
        bind:value={store.romDir}
      />
      <datalist id="recent-rom-dirs">
        {#each store.recentDirs as dir (dir)}
          <option value={dir}></option>
        {/each}
      </datalist>
      <button class="btn" onclick={() => store.scan()} disabled={store.running}>
        <svg width="10" height="10" viewBox="0 0 12 12" aria-hidden="true">
          <polygon points="6,1 11,10 1,10" fill="none" stroke="currentColor" stroke-width="1.5" />
        </svg>
        ESCANEAR
      </button>
      <button class="btn btn-primary" onclick={() => store.startScrape()} disabled={store.running}>
        <svg width="10" height="10" viewBox="0 0 12 12" aria-hidden="true">
          <circle cx="6" cy="6" r="4.5" fill="none" stroke="currentColor" stroke-width="1.5" />
        </svg>
        {store.running ? 'BUSCANDO...' : 'BUSCAR CAPAS'}
      </button>
    </div>

    <div class="row">
      {#each store.providers as p (p.id)}
        <label class="pill-check" title={p.hint}>
          <input type="checkbox" bind:checked={store.selectedSources[p.id]} />
          <span class={['cred-dot', p.configured && 'ok']}></span>
          <span>{p.label}</span>
          <span class="meta-label">({p.configured ? 'key ok' : 'sem key'})</span>
        </label>
      {/each}

      <label class="pill-check">
        <span class="meta-label">Região:</span>
        <select class="pixel-select" bind:value={store.region}>
          <option value="us">USA</option>
          <option value="eu">EUR</option>
          <option value="br">BR</option>
          <option value="jp">JPN</option>
        </select>
      </label>

      <label class="pill-check">
        <input type="checkbox" bind:checked={store.overwrite} />
        <span>Sobrescrever existentes</span>
      </label>

      <label class="pill-check">
        <input type="checkbox" bind:checked={store.exportXml} />
        <span>Exportar gamelist.xml</span>
      </label>
    </div>

    {#if store.recentDirs.length > 0}
      <div class="recent-row">
        <span class="meta-label">Recentes:</span>
        {#each store.recentDirs as dir (dir)}
          <button class="recent-chip" type="button" onclick={() => { store.romDir = dir; void store.scan(); }}>
            {dir}
          </button>
        {/each}
      </div>
    {/if}

    <div class="row">
      <input
        class="filter-input"
        type="search"
        placeholder="Filtrar por nome ou título..."
        bind:value={store.filterQuery}
      />
      <select class="pixel-select" aria-label="Filtrar status" bind:value={store.statusFilter}>
        <option value="all">Todas</option>
        <option value="todo">Pendentes / Ausentes / Falhas</option>
        <option value="ok">OK / Ignoradas</option>
      </select>
      <button class="btn" type="button" onclick={() => void store.openCoversFolder()} disabled={!store.romDir.trim()}>
        ABRIR COVERS/
      </button>
    </div>

    <div class="stats">
      <span>Encontradas: <strong>{store.total}</strong></span>
      <span>Progresso: <strong>{store.done}/{store.total}</strong></span>
      <span>Baixadas: <strong class="ok">{store.downloaded}</strong></span>
      <span>Ignoradas: <strong>{store.skipped}</strong></span>
      <span>Ausentes: <strong>{store.missing}</strong></span>
      <span>Falhas: <strong class="err">{store.failed}</strong></span>
      {#if store.xmlExported}
        <span class="ok">gamelist.xml exportado</span>
      {/if}
    </div>
  </section>

  {#if store.errorMsg}
    <div class="error-banner">{store.errorMsg}</div>
  {/if}

  <main class="workspace">
    <section class="list-pane" aria-label="Lista de ROMs">
      {#if store.filteredItems.length === 0}
        <div class="empty-state">
          {store.scanned
            ? (store.items.length === 0
                ? 'Nenhuma ROM GBA (.gba, .zip, .bin, .agb, .gbz) encontrada nessa pasta.'
                : 'Nenhuma ROM corresponde ao filtro atual.')
            : 'Informe uma pasta de ROMs e clique em ESCANEAR.'}
        </div>
      {:else}
        {#each store.filteredItems as item (item.basename)}
          <button
            class={['rom-row', store.selectedItem?.basename === item.basename && 'selected']}
            onclick={() => void store.selectItem(item.basename)}
          >
            <span
              class={[
                'badge',
                item.status === 'downloaded' && 'ok',
                item.status === 'error' && 'err'
              ]}
            >
              {badgeLabel(item.status)}
            </span>
            <span class="rom-title">{item.filename}</span>
          </button>
        {/each}
      {/if}
    </section>

    <aside class="detail-pane" aria-label="Detalhes da ROM">
      {#if store.itemMsg}
        <div class="item-note">{store.itemMsg}</div>
      {/if}
      {#if store.selectedItem}
        <div
          class={['cover-frame', dragActive && 'drop-active']}
          role="region"
          aria-label="Área para soltar capa PNG ou JPEG"
          ondragover={(e) => { e.preventDefault(); dragActive = true; }}
          ondragleave={() => (dragActive = false)}
          ondrop={onCoverDrop}
        >
          {#if store.selectedItem.hasCover}
            <img src={coverUrl(store.selectedItem.basename)} alt={store.selectedItem.basename} />
          {:else}
            <div class="no-cover">NO COVER<br />PLACEHOLDER<br /><span class="drop-hint">Solte PNG/JPG aqui</span></div>
          {/if}
        </div>

        <h2 class="detail-title">
          {store.selectedItem.metadata?.title ?? store.selectedItem.basename}
        </h2>

        <div class="row">
          <button class="btn" type="button" disabled={store.running || store.itemBusy} onclick={() => void store.rescrapeSelected()}>
            REFAZER SCRAPE
          </button>
          <button class="btn" type="button" disabled={store.running || store.itemBusy} onclick={() => coverFileInput?.click()}>
            ENVIAR CAPA
          </button>
          <input type="file" accept="image/png,image/jpeg" hidden bind:this={coverFileInput} onchange={onCoverFilePicked} />
        </div>

        <PspPreview
          basename={store.selectedItem.basename}
          hasCover={store.selectedItem.hasCover}
          coverSrc={store.selectedItem.hasCover ? coverUrl(store.selectedItem.basename) : ''}
          metadata={store.selectedItem.metadata ?? null}
        />

        <div class="meta-grid">
          <div><span class="meta-label">CRC32:</span> {store.selectedItem.crc32}</div>
          <div>
            <span class="meta-label">Status:</span> {store.selectedItem.status}
            {#if store.selectedItem.provider} · {store.selectedItem.provider}{/if}
          </div>
          {#if store.selectedItem.metadata}
            <div>
              <span class="meta-label">Ano / Dev:</span>
              {[store.selectedItem.metadata.year, store.selectedItem.metadata.developer].filter(Boolean).join(' - ') || '-'}
            </div>
            <div><span class="meta-label">Gênero:</span> {store.selectedItem.metadata.genre || '-'}</div>
            <div>
              <span class="meta-label">Jogadores / Nota:</span>
              {store.selectedItem.metadata.players || '-'} | {store.selectedItem.metadata.rating || '-'}
            </div>
            <p class="meta-desc">{store.selectedItem.metadata.description}</p>
          {:else if store.selectedItem.reason}
            <p class="meta-desc">{store.selectedItem.reason}</p>
          {/if}
        </div>
      {:else}
        <div class="empty-state">Selecione uma ROM para visualizar capa e metadados.</div>
      {/if}
    </aside>
  </main>

  <footer class="footer">
    <span class="key-hint">
      <svg width="10" height="10" viewBox="0 0 12 12" aria-hidden="true">
        <circle cx="6" cy="6" r="4.5" fill="none" stroke="#f5a623" stroke-width="1.5" />
      </svg>
      Buscar capas
    </span>
    <span class="key-hint">
      <svg width="10" height="10" viewBox="0 0 12 12" aria-hidden="true">
        <polygon points="6,1 11,10 1,10" fill="none" stroke="#f5a623" stroke-width="1.5" />
      </svg>
      Escanear pasta
    </span>
    <span class="key-hint">
      <svg width="10" height="10" viewBox="0 0 12 12" aria-hidden="true">
        <rect x="2" y="2" width="8" height="8" fill="none" stroke="#f5a623" stroke-width="1.5" />
      </svg>
      Conta / Login (.env.local)
    </span>
    <span class="key-hint">Credenciais salvas localmente (nunca commitadas)</span>
  </footer>
</div>

{#if store.authOpen}
  <div class="modal-backdrop" role="dialog" aria-modal="true" aria-label="Login das fontes">
    <div class="modal-card">
      <div class="modal-head">
        <span class="brand">CONTA / LOGIN</span>
        <button class="btn" onclick={() => (store.authOpen = false)}>
          <svg width="10" height="10" viewBox="0 0 12 12" aria-hidden="true">
            <line x1="2" y1="2" x2="10" y2="10" stroke="currentColor" stroke-width="1.6" />
            <line x1="10" y1="2" x2="2" y2="10" stroke="currentColor" stroke-width="1.6" />
          </svg>
          FECHAR
        </button>
      </div>

      {#if store.authMessage}
        <div class="ok-banner">{store.authMessage}</div>
      {/if}
      {#if store.authError}
        <div class="error-banner modal-banner">{store.authError}</div>
      {/if}

      <div class="auth-grid">
        <form class="auth-box" onsubmit={submitScreenScraper}>
          <div class="auth-title">
            <span>ScreenScraper</span>
            <span class={['cred-dot', ssProvider?.configured && 'ok']}></span>
          </div>
          <p class="auth-note">
            Conta gratuita em screenscraper.fr. A API também requer <code>devId</code> / <code>devPassword</code> do app.
          </p>
          <label class="field">
            <span>Usuário (opcional)</span>
            <input class="path-input" type="text" bind:value={ssUser} autocomplete="username" />
          </label>
          <label class="field">
            <span>Senha (opcional)</span>
            <input class="path-input" type="password" bind:value={ssPass} autocomplete="current-password" />
          </label>
          <label class="field">
            <span>Dev ID (API)</span>
            <input class="path-input" type="text" bind:value={ssDevId} />
          </label>
          <label class="field">
            <span>Dev Password (API)</span>
            <input class="path-input" type="password" bind:value={ssDevPass} />
          </label>
          <div class="row">
            <button class="btn btn-primary" type="submit" disabled={store.authBusy}>SALVAR / ENTRAR</button>
            {#if ssProvider?.configured || ssProvider?.hasAccount}
              <button class="btn" type="button" disabled={store.authBusy} onclick={() => store.logoutProvider('screenscraper')}>SAIR</button>
            {/if}
          </div>
        </form>

        <form class="auth-box" onsubmit={submitTgdb}>
          <div class="auth-title">
            <span>TheGamesDB</span>
            <span class={['cred-dot', tgdbProvider?.configured && 'ok']}></span>
          </div>
          <p class="auth-note">
            Crie conta gratuita em thegamesdb.net e gere sua API Key pessoal.
          </p>
          <label class="field">
            <span>API Key</span>
            <input class="path-input" type="password" bind:value={tgdbKey} />
          </label>
          <div class="row">
            <button class="btn btn-primary" type="submit" disabled={store.authBusy}>VALIDAR &amp; SALVAR</button>
            {#if tgdbProvider?.configured}
              <button class="btn" type="button" disabled={store.authBusy} onclick={() => store.logoutProvider('thegamesdb')}>SAIR</button>
            {/if}
          </div>

          <div class="auth-libretro">
            <div class="auth-title">
              <span>Libretro Thumbnails</span>
              <span class="cred-dot ok"></span>
            </div>
            <p class="auth-note">Ativo sem login — baixa capas oficiais No-Intro diretamente.</p>
          </div>
        </form>
      </div>
    </div>
  </div>
{/if}
