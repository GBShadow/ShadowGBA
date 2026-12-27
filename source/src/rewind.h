#ifndef REWIND_H
#define REWIND_H

#include <stddef.h>
#include <stdint.h>

#define REWIND_DEFAULT_POOL_BYTES (2u * 1024u * 1024u) /* 2 MB */
#define REWIND_MAX_POOL_BYTES     (4u * 1024u * 1024u) /* 4 MB */
#define REWIND_DEFAULT_MAX_SLOTS  (12u)
#define REWIND_MAX_SLOTS          (16u)

#define REWIND_OK              (0)
#define REWIND_ERR_ARG         (-1)
#define REWIND_ERR_DISABLED    (-2)
#define REWIND_ERR_OOM         (-3)
#define REWIND_ERR_EMPTY       (-4)
#define REWIND_ERR_TOO_LARGE   (-5)
#define REWIND_ERR_COMPRESS    (-6)
#define REWIND_ERR_DECOMPRESS  (-7)
#define REWIND_ERR_SIZE        (-8)

typedef int (*RewindCompressFn)(uint8_t *dst, uint32_t *dst_len,
                                const uint8_t *src, uint32_t src_len);
typedef int (*RewindDecompressFn)(uint8_t *dst, uint32_t *dst_len,
                                  const uint8_t *src, uint32_t src_len);

typedef struct
{
  int      enabled;
  uint32_t pool_bytes;
  uint32_t bytes_used;
  uint32_t max_slots;
  uint32_t slots_used;
  uint32_t capture_count;
  uint32_t restore_count;
  uint32_t evicted_count;
  int      last_err;
} RewindStats;

void rewind_set_codec(RewindCompressFn comp_fn, RewindDecompressFn decomp_fn);
int  rewind_init(uint32_t pool_bytes, uint32_t max_slots);
void rewind_shutdown(void);
void rewind_clear(void);
int  rewind_is_enabled(void);
int  rewind_push(const uint8_t *raw, uint32_t raw_len);
int  rewind_pop(uint8_t *out_raw, uint32_t max_raw_len, uint32_t *out_len);
void rewind_get_stats(RewindStats *out);

#endif /* REWIND_H */
