#include "rewind.h"

#include <stdlib.h>
#include <string.h>

#if defined(__PSP__) || defined(REWIND_USE_ZLIB)
#include "zlib/zlib.h"
#endif

typedef struct
{
  uint32_t offset;
  uint32_t comp_len;
  uint32_t raw_len;
  uint32_t seq;
} RewindSlot;

static uint8_t *g_pool = NULL;
static uint8_t *g_scratch = NULL;
static uint32_t g_pool_bytes = 0;
static uint32_t g_bytes_used = 0;
static uint32_t g_max_slots = 0;
static uint32_t g_slots_used = 0;
static uint32_t g_next_seq = 0;
static uint32_t g_capture_count = 0;
static uint32_t g_restore_count = 0;
static uint32_t g_evicted_count = 0;
static int      g_last_err = REWIND_OK;
static int      g_enabled = 0;
static RewindSlot g_slots[REWIND_MAX_SLOTS];

static RewindCompressFn   g_comp_fn = NULL;
static RewindDecompressFn g_decomp_fn = NULL;

static int default_compress(uint8_t *dst, uint32_t *dst_len,
                            const uint8_t *src, uint32_t src_len)
{
#if defined(__PSP__) || defined(REWIND_USE_ZLIB)
  uLongf dl = (uLongf)(*dst_len);
  int zrc = compress2(dst, &dl, src, (uLong)src_len, Z_BEST_SPEED);
  if (zrc != Z_OK)
    return REWIND_ERR_COMPRESS;
  *dst_len = (uint32_t)dl;
  return REWIND_OK;
#else
  if (src_len > *dst_len)
    return REWIND_ERR_TOO_LARGE;
  memcpy(dst, src, src_len);
  *dst_len = src_len;
  return REWIND_OK;
#endif
}

static int default_decompress(uint8_t *dst, uint32_t *dst_len,
                              const uint8_t *src, uint32_t src_len)
{
#if defined(__PSP__) || defined(REWIND_USE_ZLIB)
  uLongf dl = (uLongf)(*dst_len);
  int zrc = uncompress(dst, &dl, src, (uLong)src_len);
  if (zrc != Z_OK)
    return REWIND_ERR_DECOMPRESS;
  *dst_len = (uint32_t)dl;
  return REWIND_OK;
#else
  if (src_len > *dst_len)
    return REWIND_ERR_SIZE;
  memcpy(dst, src, src_len);
  *dst_len = src_len;
  return REWIND_OK;
#endif
}

static void evict_oldest(void)
{
  uint32_t drop_len, i;
  if (g_slots_used == 0)
    return;

  drop_len = g_slots[0].comp_len;
  if (g_slots_used > 1)
  {
    memmove(g_pool, g_pool + drop_len, g_bytes_used - drop_len);
    for (i = 1; i < g_slots_used; i++)
    {
      g_slots[i - 1] = g_slots[i];
      g_slots[i - 1].offset -= drop_len;
    }
  }
  g_bytes_used -= drop_len;
  g_slots_used--;
  g_evicted_count++;
}

void rewind_set_codec(RewindCompressFn comp_fn, RewindDecompressFn decomp_fn)
{
  g_comp_fn = comp_fn;
  g_decomp_fn = decomp_fn;
}

int rewind_init(uint32_t pool_bytes, uint32_t max_slots)
{
  rewind_shutdown();

  if (pool_bytes == 0)
    pool_bytes = REWIND_DEFAULT_POOL_BYTES;
  if (pool_bytes > REWIND_MAX_POOL_BYTES)
    pool_bytes = REWIND_MAX_POOL_BYTES;
  if (max_slots == 0)
    max_slots = REWIND_DEFAULT_MAX_SLOTS;
  if (max_slots > REWIND_MAX_SLOTS)
    max_slots = REWIND_MAX_SLOTS;

  g_pool = (uint8_t *)malloc(pool_bytes);
  g_scratch = (uint8_t *)malloc(pool_bytes);
  if (!g_pool || !g_scratch)
  {
    rewind_shutdown();
    g_last_err = REWIND_ERR_OOM;
    return REWIND_ERR_OOM;
  }

  g_pool_bytes = pool_bytes;
  g_max_slots = max_slots;
  g_enabled = 1;
  g_last_err = REWIND_OK;
  rewind_clear();
  return REWIND_OK;
}

void rewind_shutdown(void)
{
  if (g_pool)
  {
    free(g_pool);
    g_pool = NULL;
  }
  if (g_scratch)
  {
    free(g_scratch);
    g_scratch = NULL;
  }
  g_pool_bytes = 0;
  g_bytes_used = 0;
  g_max_slots = 0;
  g_slots_used = 0;
  g_enabled = 0;
}

void rewind_clear(void)
{
  g_bytes_used = 0;
  g_slots_used = 0;
  g_next_seq = 0;
  memset(g_slots, 0, sizeof(g_slots));
}

int rewind_is_enabled(void)
{
  return g_enabled;
}

int rewind_push(const uint8_t *raw, uint32_t raw_len)
{
  uint32_t comp_len;
  int rc;
  RewindCompressFn comp = g_comp_fn ? g_comp_fn : default_compress;

  if (!g_enabled || !g_pool || !g_scratch)
  {
    g_last_err = REWIND_ERR_DISABLED;
    return REWIND_ERR_DISABLED;
  }
  if (!raw || raw_len == 0)
  {
    g_last_err = REWIND_ERR_ARG;
    return REWIND_ERR_ARG;
  }

  comp_len = g_pool_bytes;
  rc = comp(g_scratch, &comp_len, raw, raw_len);
  if (rc != REWIND_OK)
  {
    g_last_err = rc;
    return rc;
  }
  if (comp_len == 0 || comp_len > g_pool_bytes)
  {
    g_last_err = REWIND_ERR_TOO_LARGE;
    return REWIND_ERR_TOO_LARGE;
  }

  while (g_slots_used >= g_max_slots || (g_bytes_used + comp_len) > g_pool_bytes)
  {
    evict_oldest();
  }

  memcpy(g_pool + g_bytes_used, g_scratch, comp_len);
  g_slots[g_slots_used].offset = g_bytes_used;
  g_slots[g_slots_used].comp_len = comp_len;
  g_slots[g_slots_used].raw_len = raw_len;
  g_slots[g_slots_used].seq = ++g_next_seq;
  g_bytes_used += comp_len;
  g_slots_used++;
  g_capture_count++;
  g_last_err = REWIND_OK;
  return REWIND_OK;
}

int rewind_pop(uint8_t *out_raw, uint32_t max_raw_len, uint32_t *out_len)
{
  RewindSlot top;
  uint32_t decoded_len;
  int rc;
  RewindDecompressFn decomp = g_decomp_fn ? g_decomp_fn : default_decompress;

  if (!g_enabled || !g_pool)
  {
    g_last_err = REWIND_ERR_DISABLED;
    return REWIND_ERR_DISABLED;
  }
  if (!out_raw || max_raw_len == 0)
  {
    g_last_err = REWIND_ERR_ARG;
    return REWIND_ERR_ARG;
  }
  if (g_slots_used == 0)
  {
    g_last_err = REWIND_ERR_EMPTY;
    return REWIND_ERR_EMPTY;
  }

  top = g_slots[g_slots_used - 1];
  if (top.raw_len > max_raw_len)
  {
    g_last_err = REWIND_ERR_SIZE;
    return REWIND_ERR_SIZE;
  }

  decoded_len = top.raw_len;
  rc = decomp(out_raw, &decoded_len, g_pool + top.offset, top.comp_len);
  if (rc != REWIND_OK)
  {
    g_last_err = rc;
    return rc;
  }
  if (decoded_len != top.raw_len)
  {
    g_last_err = REWIND_ERR_DECOMPRESS;
    return REWIND_ERR_DECOMPRESS;
  }

  g_bytes_used -= top.comp_len;
  g_slots_used--;
  g_restore_count++;
  if (out_len)
    *out_len = decoded_len;
  g_last_err = REWIND_OK;
  return REWIND_OK;
}

void rewind_get_stats(RewindStats *out)
{
  if (!out)
    return;
  out->enabled = g_enabled;
  out->pool_bytes = g_pool_bytes;
  out->bytes_used = g_bytes_used;
  out->max_slots = g_max_slots;
  out->slots_used = g_slots_used;
  out->capture_count = g_capture_count;
  out->restore_count = g_restore_count;
  out->evicted_count = g_evicted_count;
  out->last_err = g_last_err;
}
