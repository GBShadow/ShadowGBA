#include "rom_patch.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static uint32_t read_u32_le(const uint8_t *p)
{
  return (uint32_t)p[0] |
         ((uint32_t)p[1] << 8) |
         ((uint32_t)p[2] << 16) |
         ((uint32_t)p[3] << 24);
}

static uint32_t read_u24_be(const uint8_t *p)
{
  return ((uint32_t)p[0] << 16) |
         ((uint32_t)p[1] << 8) |
         (uint32_t)p[2];
}

static uint16_t read_u16_be(const uint8_t *p)
{
  return (uint16_t)(((uint16_t)p[0] << 8) | (uint16_t)p[1]);
}

uint32_t rom_patch_crc32(const uint8_t *data, size_t len)
{
  uint32_t crc = 0xFFFFFFFFu;
  size_t i;
  int b;

  for (i = 0; i < len; i++)
  {
    crc ^= (uint32_t)data[i];
    for (b = 0; b < 8; b++)
    {
      if (crc & 1u)
        crc = (crc >> 1) ^ 0xEDB88320u;
      else
        crc >>= 1;
    }
  }
  return crc ^ 0xFFFFFFFFu;
}

static int decode_vlv_bps(const uint8_t *buf, size_t end, size_t *pos, uint64_t *out)
{
  uint64_t data = 0;
  uint64_t shift = 1;

  while (*pos < end)
  {
    uint8_t x = buf[(*pos)++];
    data += (uint64_t)(x & 0x7Fu) * shift;
    if (x & 0x80u)
    {
      *out = data;
      return 0;
    }
    shift <<= 7;
    data += shift;
  }
  return ROM_PATCH_ERR_TRUNCATED;
}

static int decode_vlv_ups(const uint8_t *buf, size_t end, size_t *pos, uint64_t *out)
{
  uint64_t data = 0;
  uint64_t shift = 1;

  while (*pos < end)
  {
    uint8_t x = buf[(*pos)++];
    data += (uint64_t)(x & 0x7Fu) * shift;
    if (x & 0x80u)
    {
      *out = data;
      return 0;
    }
    shift <<= 7;
    data += shift;
  }
  return ROM_PATCH_ERR_TRUNCATED;
}

int rom_patch_apply_ips(uint8_t *rom, size_t *io_rom_size, size_t max_out_size,
                        const uint8_t *patch, size_t patch_size)
{
  size_t pos = 5;
  size_t rom_size;

  if (!rom || !io_rom_size || !patch)
    return ROM_PATCH_ERR_ARG;
  if (patch_size < 8 || memcmp(patch, "PATCH", 5) != 0)
    return ROM_PATCH_ERR_MAGIC;

  rom_size = *io_rom_size;

  while (pos < patch_size)
  {
    uint32_t offset;
    uint16_t size;

    if (pos + 3 > patch_size)
      return ROM_PATCH_ERR_TRUNCATED;

    if (memcmp(patch + pos, "EOF", 3) == 0)
    {
      *io_rom_size = rom_size;
      return ROM_PATCH_OK;
    }

    offset = read_u24_be(patch + pos);
    pos += 3;

    if (pos + 2 > patch_size)
      return ROM_PATCH_ERR_TRUNCATED;
    size = read_u16_be(patch + pos);
    pos += 2;

    if (size == 0)
    {
      /* RLE record */
      uint16_t rle_len;
      uint8_t rle_byte;
      if (pos + 3 > patch_size)
        return ROM_PATCH_ERR_TRUNCATED;
      rle_len = read_u16_be(patch + pos);
      rle_byte = patch[pos + 2];
      pos += 3;

      if ((size_t)offset + (size_t)rle_len > max_out_size)
        return ROM_PATCH_ERR_OVERFLOW;
      memset(rom + offset, rle_byte, rle_len);
      if ((size_t)offset + (size_t)rle_len > rom_size)
        rom_size = (size_t)offset + (size_t)rle_len;
    }
    else
    {
      if (pos + (size_t)size > patch_size)
        return ROM_PATCH_ERR_TRUNCATED;
      if ((size_t)offset + (size_t)size > max_out_size)
        return ROM_PATCH_ERR_OVERFLOW;
      memcpy(rom + offset, patch + pos, size);
      pos += size;
      if ((size_t)offset + (size_t)size > rom_size)
        rom_size = (size_t)offset + (size_t)size;
    }
  }

  return ROM_PATCH_ERR_TRUNCATED;
}

int rom_patch_apply_bps(const uint8_t *src, size_t src_size,
                        uint8_t *dst, size_t max_out_size, size_t *out_size,
                        const uint8_t *patch, size_t patch_size)
{
  size_t pos = 4;
  size_t end;
  uint64_t p_src_size = 0, p_dst_size = 0, meta_size = 0;
  uint32_t exp_src_crc, exp_dst_crc, exp_patch_crc;
  size_t out_off = 0;
  int64_t src_rel = 0, dst_rel = 0;

  if (!src || !dst || !out_size || !patch)
    return ROM_PATCH_ERR_ARG;
  if (patch_size < 16 || memcmp(patch, "BPS1", 4) != 0)
    return ROM_PATCH_ERR_MAGIC;

  end = patch_size - 12;
  exp_src_crc   = read_u32_le(patch + patch_size - 12);
  exp_dst_crc   = read_u32_le(patch + patch_size - 8);
  exp_patch_crc = read_u32_le(patch + patch_size - 4);

  if (rom_patch_crc32(patch, patch_size - 4) != exp_patch_crc)
    return ROM_PATCH_ERR_CRC;
  if (rom_patch_crc32(src, src_size) != exp_src_crc)
    return ROM_PATCH_ERR_CRC;

  if (decode_vlv_bps(patch, end, &pos, &p_src_size) != 0 ||
      decode_vlv_bps(patch, end, &pos, &p_dst_size) != 0 ||
      decode_vlv_bps(patch, end, &pos, &meta_size) != 0)
    return ROM_PATCH_ERR_TRUNCATED;

  if (p_src_size != (uint64_t)src_size)
    return ROM_PATCH_ERR_CRC;
  if (p_dst_size > (uint64_t)max_out_size)
    return ROM_PATCH_ERR_OVERFLOW;
  if (pos + (size_t)meta_size > end)
    return ROM_PATCH_ERR_TRUNCATED;
  pos += (size_t)meta_size;

  while (pos < end)
  {
    uint64_t cmd = 0;
    uint64_t action, length;
    if (decode_vlv_bps(patch, end, &pos, &cmd) != 0)
      return ROM_PATCH_ERR_TRUNCATED;

    action = cmd & 3u;
    length = (cmd >> 2) + 1u;

    if (out_off + (size_t)length > (size_t)p_dst_size)
      return ROM_PATCH_ERR_OVERFLOW;

    switch (action)
    {
      case 0: /* SourceRead */
        if (out_off + (size_t)length > src_size)
          return ROM_PATCH_ERR_OVERFLOW;
        memcpy(dst + out_off, src + out_off, (size_t)length);
        out_off += (size_t)length;
        break;

      case 1: /* TargetRead */
        if (pos + (size_t)length > end)
          return ROM_PATCH_ERR_TRUNCATED;
        memcpy(dst + out_off, patch + pos, (size_t)length);
        pos += (size_t)length;
        out_off += (size_t)length;
        break;

      case 2: /* SourceCopy */
      {
        uint64_t enc = 0;
        int64_t delta;
        uint64_t k;
        if (decode_vlv_bps(patch, end, &pos, &enc) != 0)
          return ROM_PATCH_ERR_TRUNCATED;
        delta = (int64_t)(enc >> 1);
        src_rel += (enc & 1u) ? -delta : delta;
        if (src_rel < 0 || (uint64_t)src_rel + length > (uint64_t)src_size)
          return ROM_PATCH_ERR_OVERFLOW;
        for (k = 0; k < length; k++)
          dst[out_off++] = src[src_rel++];
        break;
      }

      case 3: /* TargetCopy */
      {
        uint64_t enc = 0;
        int64_t delta;
        uint64_t k;
        if (decode_vlv_bps(patch, end, &pos, &enc) != 0)
          return ROM_PATCH_ERR_TRUNCATED;
        delta = (int64_t)(enc >> 1);
        dst_rel += (enc & 1u) ? -delta : delta;
        if (dst_rel < 0 || (size_t)dst_rel >= out_off)
          return ROM_PATCH_ERR_OVERFLOW;
        for (k = 0; k < length; k++)
          dst[out_off++] = dst[dst_rel++];
        break;
      }
    }
  }

  if (out_off != (size_t)p_dst_size)
    return ROM_PATCH_ERR_TRUNCATED;
  if (rom_patch_crc32(dst, out_off) != exp_dst_crc)
    return ROM_PATCH_ERR_CRC;

  *out_size = out_off;
  return ROM_PATCH_OK;
}

int rom_patch_apply_ups(const uint8_t *src, size_t src_size,
                        uint8_t *dst, size_t max_out_size, size_t *out_size,
                        const uint8_t *patch, size_t patch_size)
{
  size_t pos = 4;
  size_t end;
  uint64_t p_src_size = 0, p_dst_size = 0;
  uint32_t exp_src_crc, exp_dst_crc, exp_patch_crc;
  size_t target_size;
  size_t off = 0;

  if (!src || !dst || !out_size || !patch)
    return ROM_PATCH_ERR_ARG;
  if (patch_size < 16 || memcmp(patch, "UPS1", 4) != 0)
    return ROM_PATCH_ERR_MAGIC;

  end = patch_size - 12;
  exp_src_crc   = read_u32_le(patch + patch_size - 12);
  exp_dst_crc   = read_u32_le(patch + patch_size - 8);
  exp_patch_crc = read_u32_le(patch + patch_size - 4);

  if (rom_patch_crc32(patch, patch_size - 4) != exp_patch_crc)
    return ROM_PATCH_ERR_CRC;
  if (rom_patch_crc32(src, src_size) != exp_src_crc)
    return ROM_PATCH_ERR_CRC;

  if (decode_vlv_ups(patch, end, &pos, &p_src_size) != 0 ||
      decode_vlv_ups(patch, end, &pos, &p_dst_size) != 0)
    return ROM_PATCH_ERR_TRUNCATED;

  if (p_src_size != (uint64_t)src_size)
    return ROM_PATCH_ERR_CRC;
  if (p_dst_size > (uint64_t)max_out_size)
    return ROM_PATCH_ERR_OVERFLOW;

  target_size = (size_t)p_dst_size;
  if (target_size <= src_size)
  {
    memcpy(dst, src, target_size);
  }
  else
  {
    memcpy(dst, src, src_size);
    memset(dst + src_size, 0, target_size - src_size);
  }

  while (pos < end)
  {
    uint64_t rel = 0;
    if (decode_vlv_ups(patch, end, &pos, &rel) != 0)
      return ROM_PATCH_ERR_TRUNCATED;
    off += (size_t)rel;

    while (pos < end)
    {
      uint8_t b = patch[pos++];
      if (b == 0)
      {
        off++;
        break;
      }
      if (off >= target_size)
        return ROM_PATCH_ERR_OVERFLOW;
      dst[off++] ^= b;
    }
  }

  if (rom_patch_crc32(dst, target_size) != exp_dst_crc)
    return ROM_PATCH_ERR_CRC;

  *out_size = target_size;
  return ROM_PATCH_OK;
}

static void split_dir_and_base(const char *full_path, char *dir_out, size_t dir_sz,
                               char *base_out, size_t base_sz)
{
  const char *slash = strrchr(full_path, '/');
  const char *bslash = strrchr(full_path, '\\');
  const char *sep = (slash && bslash) ? ((slash > bslash) ? slash : bslash) : (slash ? slash : bslash);
  const char *name;
  const char *dot;
  size_t len;

  if (sep)
  {
    len = (size_t)(sep - full_path + 1);
    if (len >= dir_sz) len = dir_sz - 1;
    memcpy(dir_out, full_path, len);
    dir_out[len] = '\0';
    name = sep + 1;
  }
  else
  {
    dir_out[0] = '\0';
    name = full_path;
  }

  dot = strrchr(name, '.');
  len = dot ? (size_t)(dot - name) : strlen(name);
  if (len >= base_sz) len = base_sz - 1;
  memcpy(base_out, name, len);
  base_out[len] = '\0';
}

static uint8_t *read_patch_file(const char *path, size_t *out_len)
{
  FILE *fp = fopen(path, "rb");
  long sz;
  uint8_t *buf;

  if (!fp)
    return NULL;
  if (fseek(fp, 0, SEEK_END) != 0)
  {
    fclose(fp);
    return NULL;
  }
  sz = ftell(fp);
  if (sz <= 0 || (size_t)sz > ROM_PATCH_MAX_FILE_SIZE)
  {
    fclose(fp);
    return NULL;
  }
  if (fseek(fp, 0, SEEK_SET) != 0)
  {
    fclose(fp);
    return NULL;
  }
  buf = (uint8_t *)malloc((size_t)sz);
  if (!buf)
  {
    fclose(fp);
    return NULL;
  }
  if (fread(buf, 1, (size_t)sz, fp) != (size_t)sz)
  {
    free(buf);
    fclose(fp);
    return NULL;
  }
  fclose(fp);
  *out_len = (size_t)sz;
  return buf;
}

int rom_patch_auto_apply(const char *rom_full_path, uint8_t *rom,
                         size_t *io_rom_size, size_t max_out_size,
                         char *matched_patch_path, size_t matched_path_size)
{
  static const char *const exts[3] = { ".bps", ".ups", ".ips" };
  static const char *const subdirs[2] = { "patches/", "" };
  char dir[256], base[256], candidate[512];
  int s, e;

  if (!rom_full_path || !rom || !io_rom_size)
    return ROM_PATCH_ERR_ARG;

  split_dir_and_base(rom_full_path, dir, sizeof(dir), base, sizeof(base));
  if (base[0] == '\0')
    return ROM_PATCH_NONE;

  for (s = 0; s < 2; s++)
  {
    for (e = 0; e < 3; e++)
    {
      uint8_t *patch_buf;
      size_t patch_len = 0;
      int rc;

      snprintf(candidate, sizeof(candidate), "%s%s%s%s", dir, subdirs[s], base, exts[e]);
      patch_buf = read_patch_file(candidate, &patch_len);
      if (!patch_buf)
        continue;

      if (e == 2) /* IPS */
      {
        rc = rom_patch_apply_ips(rom, io_rom_size, max_out_size, patch_buf, patch_len);
      }
      else
      {
        size_t out_sz = 0;
        uint8_t *dst = (uint8_t *)malloc(max_out_size);
        if (!dst)
        {
          free(patch_buf);
          return ROM_PATCH_ERR_ALLOC;
        }
        rc = (e == 0)
          ? rom_patch_apply_bps(rom, *io_rom_size, dst, max_out_size, &out_sz, patch_buf, patch_len)
          : rom_patch_apply_ups(rom, *io_rom_size, dst, max_out_size, &out_sz, patch_buf, patch_len);
        if (rc == ROM_PATCH_OK)
        {
          memcpy(rom, dst, out_sz);
          *io_rom_size = out_sz;
        }
        free(dst);
      }

      free(patch_buf);
      if (rc == ROM_PATCH_OK && matched_patch_path && matched_path_size > 0)
      {
        snprintf(matched_patch_path, matched_path_size, "%s", candidate);
      }
      return rc;
    }
  }

  return ROM_PATCH_NONE;
}
