<script lang="ts">
  import { ScraperStore } from './lib/scraperState.svelte';

  const store = new ScraperStore();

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
    <div class="subtitle">127.0.0.1 local</div>
  </header>

  <section class="controls">
    <div class="row">
      <input
        class="path-input"
        type="text"
        placeholder="Caminho da pasta de ROMs (ex.: ms0:/PSP/GAME/ShadowGBA/roms/gba ou C:\Games\GBA)"
        bind:value={store.romDir}
      />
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
      {#if store.items.length === 0}
        <div class="empty-state">
          {store.scanned
            ? 'Nenhuma ROM GBA (.gba, .zip, .bin, .agb, .gbz) encontrada nessa pasta.'
            : 'Informe uma pasta de ROMs e clique em ESCANEAR.'}
        </div>
      {:else}
        {#each store.items as item (item.basename)}
          <button
            class={['rom-row', store.selectedItem?.basename === item.basename && 'selected']}
            onclick={() => (store.selectedBasename = item.basename)}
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
      {#if store.selectedItem}
        <div class="cover-frame">
          {#if store.selectedItem.hasCover}
            <img src={coverUrl(store.selectedItem.basename)} alt={store.selectedItem.basename} />
          {:else}
            <div class="no-cover">NO COVER<br />PLACEHOLDER</div>
          {/if}
        </div>

        <h2 class="detail-title">
          {store.selectedItem.metadata?.title ?? store.selectedItem.basename}
        </h2>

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
      Saída: covers/&lt;rom&gt;.png + .txt
    </span>
    <span class="key-hint">Credenciais via .env.local (nunca commitadas)</span>
  </footer>
</div>
