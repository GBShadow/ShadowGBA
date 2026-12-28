<script lang="ts">
  import { META_WRAP_COLS, META_WRAP_MAX_LINES, PSP_TITLE_COLS, truncateLabel, wrapMetadataLines } from './metadataWrap';

  interface PreviewMeta {
    title?: string;
    year?: string;
    developer?: string;
    genre?: string;
    players?: string;
    rating?: string;
    description?: string;
  }

  let {
    basename,
    coverSrc = '',
    hasCover = false,
    metadata = null
  }: {
    basename: string;
    coverSrc?: string;
    hasCover?: boolean;
    metadata?: PreviewMeta | null;
  } = $props();

  let titleLine = $derived(truncateLabel(metadata?.title || basename, PSP_TITLE_COLS));
  let subLine = $derived.by(() => {
    if (metadata?.year && metadata?.developer) return truncateLabel(`${metadata.year} - ${metadata.developer}`, 38);
    if (metadata?.year) return truncateLabel(metadata.year, 38);
    if (metadata?.developer) return truncateLabel(metadata.developer, 38);
    return 'Type: GBA ROM';
  });
  let genreLine = $derived(metadata?.genre ? truncateLabel(`Genre: ${metadata.genre}`, 38) : '');
  let playersLine = $derived.by(() => {
    if (metadata?.players && metadata?.rating) return truncateLabel(`Players: ${metadata.players}  Score: ${metadata.rating}`, 38);
    if (metadata?.players) return truncateLabel(`Players: ${metadata.players}`, 38);
    if (metadata?.rating) return truncateLabel(`Score: ${metadata.rating}`, 38);
    return '';
  });
  let descLines = $derived(
    metadata?.description ? wrapMetadataLines(metadata.description, META_WRAP_COLS, META_WRAP_MAX_LINES) : []
  );
</script>

<div class="psp-preview-wrap" aria-label="Preview fiel ao PSP 480x272">
  <div class="psp-preview-label">PREVIEW PSP (480×272)</div>
  <div class="psp-screen">
    <div class="psp-topbar">
      <span class="psp-brand">ShadowGBA</span>
      <span class="psp-page">Game Library</span>
    </div>

    <div class="psp-body">
      <div class="psp-list">
        <div class="psp-row focus">
          <span class="psp-badge focus">GBA</span>
          <span class="psp-name">{truncateLabel(basename, 25)}</span>
        </div>
        <div class="psp-row">
          <span class="psp-badge">GBA</span>
          <span class="psp-name">...</span>
        </div>
      </div>

      <div class="psp-detail">
        <div class="psp-cover">
          {#if hasCover && coverSrc}
            <img src={coverSrc} alt={basename} />
          {:else}
            <span class="psp-no-cover">NO COVER<br />PLACEHOLDER</span>
          {/if}
        </div>
        <div class="psp-title">{titleLine}</div>
        <div class="psp-line ink">{subLine}</div>
        {#if genreLine}<div class="psp-line muted">{genreLine}</div>{/if}
        {#if playersLine}<div class="psp-line ink">{playersLine}</div>{/if}
        <div class="psp-desc">
          {#each descLines as line, idx (idx)}
            <div class="psp-line muted">{line}</div>
          {/each}
        </div>
      </div>
    </div>

    <div class="psp-footer">
      <span>○ Launch</span>
      <span>× Back</span>
      <span>△ Folder</span>
      <span>□ Options</span>
    </div>
  </div>
</div>

<style>
  .psp-preview-wrap {
    margin-top: 8px;
    display: grid;
    gap: 6px;
  }
  .psp-preview-label {
    font-family: var(--font-display);
    font-size: 9px;
    color: var(--pixel-ink-muted);
  }
  .psp-screen {
    width: 100%;
    max-width: 480px;
    aspect-ratio: 480 / 272;
    background: #050d18;
    border: 2px solid #1e3a55;
    display: flex;
    flex-direction: column;
    font-family: 'Courier New', monospace;
    font-size: 8.5px;
    line-height: 1.15;
    overflow: hidden;
  }
  .psp-topbar {
    height: 8.8%;
    background: #0a1828;
    border-bottom: 2px solid #1e3a55;
    display: flex;
    align-items: center;
    justify-content: space-between;
    padding: 0 8px;
  }
  .psp-brand { color: #f5a623; font-weight: 700; }
  .psp-page { color: #f4ecd8; }
  .psp-body {
    flex: 1;
    display: grid;
    grid-template-columns: 45% 55%;
    min-height: 0;
  }
  .psp-list {
    background: #0a1828;
    border-right: 2px solid #1e3a55;
    padding-top: 6px;
    display: flex;
    flex-direction: column;
    gap: 2px;
  }
  .psp-row {
    display: flex;
    align-items: center;
    gap: 5px;
    padding: 2px 6px;
    color: #c9bf9e;
    white-space: nowrap;
    overflow: hidden;
  }
  .psp-row.focus {
    background: #f5a623;
    color: #1a1000;
    border-left: 2px solid #f4ecd8;
  }
  .psp-badge {
    border: 1px solid #f4ecd8;
    color: #f4ecd8;
    padding: 0 3px;
    font-size: 7px;
  }
  .psp-badge.focus {
    border-color: #1a1000;
    color: #1a1000;
  }
  .psp-name {
    overflow: hidden;
    text-overflow: ellipsis;
  }
  .psp-detail {
    padding: 8px 10px 4px;
    display: flex;
    flex-direction: column;
    gap: 2px;
    overflow: hidden;
  }
  .psp-cover {
    width: 52%;
    aspect-ratio: 124 / 84;
    border: 1px solid #1e3a55;
    background: #0a1828;
    display: flex;
    align-items: center;
    justify-content: center;
    margin-bottom: 4px;
    overflow: hidden;
  }
  .psp-cover img {
    width: 100%;
    height: 100%;
    object-fit: contain;
    image-rendering: pixelated;
  }
  .psp-no-cover {
    font-size: 7px;
    color: #c9bf9e;
    text-align: center;
  }
  .psp-title {
    color: #f5a623;
    font-weight: 700;
    white-space: nowrap;
    overflow: hidden;
  }
  .psp-desc { margin-top: 2px; }
  .psp-line { white-space: pre; overflow: hidden; }
  .psp-line.ink { color: #f4ecd8; }
  .psp-line.muted { color: #c9bf9e; }
  .psp-footer {
    height: 8%;
    background: #0a1828;
    border-top: 2px solid #1e3a55;
    display: flex;
    align-items: center;
    gap: 10px;
    padding: 0 8px;
    color: #c9bf9e;
    font-size: 7.5px;
  }
</style>
