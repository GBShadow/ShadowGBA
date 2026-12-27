#ifndef ROM_PATCH_H
#define ROM_PATCH_H

#include <stddef.h>
#include <stdint.h>

#define ROM_PATCH_MAX_FILE_SIZE (8u * 1024u * 1024u) /* 8 MB */

#define ROM_PATCH_OK              (0)
#define ROM_PATCH_NONE            (1)
#define ROM_PATCH_ERR_ARG        (-1)
#define ROM_PATCH_ERR_MAGIC      (-2)
#define ROM_PATCH_ERR_TRUNCATED  (-3)
#define ROM_PATCH_ERR_OVERFLOW   (-4)
#define ROM_PATCH_ERR_CRC        (-5)
#define ROM_PATCH_ERR_IO         (-6)
#define ROM_PATCH_ERR_ALLOC      (-7)

uint32_t rom_patch_crc32(const uint8_t *data, size_t len);

/* In-place IPS patcher. Updates *io_rom_size if patch extends ROM (up to max_out_size). */
int rom_patch_apply_ips(uint8_t *rom, size_t *io_rom_size, size_t max_out_size,
                        const uint8_t *patch, size_t patch_size);

/* BPS1 patcher: writes patched ROM into dst (max_out_size), verifies source/target/patch CRC32. */
int rom_patch_apply_bps(const uint8_t *src, size_t src_size,
                        uint8_t *dst, size_t max_out_size, size_t *out_size,
                        const uint8_t *patch, size_t patch_size);

/* UPS1 patcher: writes patched ROM into dst (max_out_size), verifies source/target/patch CRC32. */
int rom_patch_apply_ups(const uint8_t *src, size_t src_size,
                        uint8_t *dst, size_t max_out_size, size_t *out_size,
                        const uint8_t *patch, size_t patch_size);

/* Auto-discovers <rom_dir>/patches/<base>.bps|.ups|.ips or <rom_dir>/<base>.bps|.ups|.ips. */
int rom_patch_auto_apply(const char *rom_full_path, uint8_t *rom,
                         size_t *io_rom_size, size_t max_out_size,
                         char *matched_patch_path, size_t matched_path_size);

#endif /* ROM_PATCH_H */
