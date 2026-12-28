/* ShadowGBA automatic cover loader (covers/<rom_basename>.png) */
#include "common.h"
#include "cover.h"
#include "no_cover_art.h"

#define STBI_ONLY_PNG
#define STBI_NO_STDIO
#define STBI_NO_LINEAR
#define STBI_NO_HDR
#define STB_IMAGE_IMPLEMENTATION
#include "stb_image.h"

#define COVER_MAX_FILE_BYTES (2u * 1024u * 1024u)
#define COVER_MAX_DIM        (2048)

#define COVER_BG_COLOR       COLOR15( 1,  3,  5) /* #0a1828 */
#define COVER_BORDER_COLOR   COLOR15( 3,  7, 10) /* #1e3a55 */

char dir_covers[MAX_PATH];

#define COVER_CACHE_SLOTS (8)

typedef struct
{
  char key[MAX_PATH];
  u32  last_used;
  int  valid;
  int  has_cover;
  u16  pixels[COVER_BOX_W * COVER_BOX_H];
} CoverCacheEntry;

static CoverCacheEntry g_cover_cache[COVER_CACHE_SLOTS];
static u32 g_cover_lru_clock = 0;

void clear_cover_cache(void)
{
  int i;
  for (i = 0; i < COVER_CACHE_SLOTS; i++)
  {
    g_cover_cache[i].valid = 0;
    g_cover_cache[i].has_cover = 0;
    g_cover_cache[i].last_used = 0;
    g_cover_cache[i].key[0] = '\0';
  }
  g_cover_lru_clock = 0;
}

static void strip_extension(const char *filename, char *out, size_t out_size)
{
  const char *dot = strrchr(filename, '.');
  size_t len = (dot != NULL && dot > filename) ? (size_t)(dot - filename) : strlen(filename);
  if (len >= out_size)
    len = out_size - 1;
  memcpy(out, filename, len);
  out[len] = '\0';
}

static void join_dir_path(char *out, size_t out_size, const char *dir, const char *sub)
{
  size_t dlen = strlen(dir);
  if (dlen > 0 && dir[dlen - 1] == '/')
    snprintf(out, out_size, "%s%s", dir, sub);
  else
    snprintf(out, out_size, "%s/%s", dir, sub);
}

static int try_decode_cover_png(const char *path, u16 *dst_pixels)
{
  FILE *fp;
  long fsize;
  unsigned char *file_buf = NULL;
  unsigned char *rgba = NULL;
  int src_w = 0, src_h = 0, comp = 0;
  int info_ok;
  int x, y;
  int draw_w, draw_h, off_x, off_y;
  float scale_x, scale_y, scale;

  fp = fopen(path, "rb");
  if (fp == NULL)
    return 0;

  if (fseek(fp, 0, SEEK_END) != 0)
  {
    fclose(fp);
    return 0;
  }

  fsize = ftell(fp);
  if (fsize <= 0 || (unsigned long)fsize > COVER_MAX_FILE_BYTES)
  {
    fclose(fp);
    return 0;
  }

  if (fseek(fp, 0, SEEK_SET) != 0)
  {
    fclose(fp);
    return 0;
  }

  file_buf = (unsigned char *)malloc((size_t)fsize);
  if (file_buf == NULL)
  {
    fclose(fp);
    return 0;
  }

  if (fread(file_buf, 1, (size_t)fsize, fp) != (size_t)fsize)
  {
    free(file_buf);
    fclose(fp);
    return 0;
  }
  fclose(fp);

  /* Validate dimensions before allocating full decoded RGBA buffer */
  info_ok = stbi_info_from_memory(file_buf, (int)fsize, &src_w, &src_h, &comp);
  if (!info_ok || src_w <= 0 || src_h <= 0 || src_w > COVER_MAX_DIM || src_h > COVER_MAX_DIM)
  {
    free(file_buf);
    return 0;
  }

  rgba = stbi_load_from_memory(file_buf, (int)fsize, &src_w, &src_h, &comp, 4);
  free(file_buf);
  if (rgba == NULL)
    return 0;

  /* Fill letterbox background */
  for (y = 0; y < COVER_BOX_H; y++)
  {
    for (x = 0; x < COVER_BOX_W; x++)
    {
      dst_pixels[y * COVER_BOX_W + x] = COVER_BG_COLOR;
    }
  }

  /* Scale preserving aspect ratio (contain) inside inner area (1px border) */
  scale_x = (float)(COVER_BOX_W - 2) / (float)src_w;
  scale_y = (float)(COVER_BOX_H - 2) / (float)src_h;
  scale = (scale_x < scale_y) ? scale_x : scale_y;

  draw_w = (int)((float)src_w * scale);
  draw_h = (int)((float)src_h * scale);
  if (draw_w < 1) draw_w = 1;
  if (draw_h < 1) draw_h = 1;
  if (draw_w > COVER_BOX_W - 2) draw_w = COVER_BOX_W - 2;
  if (draw_h > COVER_BOX_H - 2) draw_h = COVER_BOX_H - 2;

  off_x = (COVER_BOX_W - draw_w) / 2;
  off_y = (COVER_BOX_H - draw_h) / 2;

  for (y = 0; y < draw_h; y++)
  {
    int sy = (y * src_h) / draw_h;
    for (x = 0; x < draw_w; x++)
    {
      int sx = (x * src_w) / draw_w;
      const unsigned char *p = rgba + ((sy * src_w + sx) * 4);
      unsigned int a = p[3];
      /* Alpha blend over #0a1828 background */
      unsigned int bg_r = 10, bg_g = 24, bg_b = 40;
      unsigned int r = (p[0] * a + bg_r * (255u - a)) / 255u;
      unsigned int g = (p[1] * a + bg_g * (255u - a)) / 255u;
      unsigned int b = (p[2] * a + bg_b * (255u - a)) / 255u;
      dst_pixels[(off_y + y) * COVER_BOX_W + (off_x + x)] = COLOR15(r >> 3, g >> 3, b >> 3);
    }
  }

  /* Crisp 1px steel-blue frame */
  for (x = 0; x < COVER_BOX_W; x++)
  {
    dst_pixels[x] = COVER_BORDER_COLOR;
    dst_pixels[(COVER_BOX_H - 1) * COVER_BOX_W + x] = COVER_BORDER_COLOR;
  }
  for (y = 0; y < COVER_BOX_H; y++)
  {
    dst_pixels[y * COVER_BOX_W] = COVER_BORDER_COLOR;
    dst_pixels[y * COVER_BOX_W + (COVER_BOX_W - 1)] = COVER_BORDER_COLOR;
  }

  stbi_image_free(rgba);
  return 1;
}

static int load_cover_for_rom(const char *current_dir, const char *rom_name, u16 *dst_pixels)
{
  char base[MAX_PATH];
  char rel[MAX_PATH];
  char cand[MAX_PATH];
  const char *exts[2] = { ".png", ".PNG" };
  int e;

  strip_extension(rom_name, base, sizeof(base));
  if (base[0] == '\0')
    return 0;

  /* 1. Optional cover_directory from dir.ini */
  if (dir_covers[0] != '\0')
  {
    for (e = 0; e < 2; e++)
    {
      int n = snprintf(rel, sizeof(rel), "%s%s", base, exts[e]);
      if (n > 0 && (size_t)n < sizeof(rel))
      {
        join_dir_path(cand, sizeof(cand), dir_covers, rel);
        if (try_decode_cover_png(cand, dst_pixels))
          return 1;
      }
    }
  }

  /* 2. <current_dir>/covers/<basename>.png|.PNG */
  if (current_dir && current_dir[0] != '\0')
  {
    for (e = 0; e < 2; e++)
    {
      int n = snprintf(rel, sizeof(rel), "covers/%s%s", base, exts[e]);
      if (n > 0 && (size_t)n < sizeof(rel))
      {
        join_dir_path(cand, sizeof(cand), current_dir, rel);
        if (try_decode_cover_png(cand, dst_pixels))
          return 1;
      }
    }
  }

  /* 3. <main_path>covers/<basename>.png|.PNG */
  if (main_path[0] != '\0')
  {
    for (e = 0; e < 2; e++)
    {
      int n = snprintf(rel, sizeof(rel), "covers/%s%s", base, exts[e]);
      if (n > 0 && (size_t)n < sizeof(rel))
      {
        join_dir_path(cand, sizeof(cand), main_path, rel);
        if (try_decode_cover_png(cand, dst_pixels))
          return 1;
      }
    }
  }

  return 0;
}

static int cover_cache_find_slot(const char *rom_name)
{
  int i;
  for (i = 0; i < COVER_CACHE_SLOTS; i++)
  {
    if (g_cover_cache[i].valid && strcmp(g_cover_cache[i].key, rom_name) == 0)
      return i;
  }
  return -1;
}

static int cover_cache_pick_victim(void)
{
  int i;
  int victim = 0;
  for (i = 0; i < COVER_CACHE_SLOTS; i++)
  {
    if (!g_cover_cache[i].valid)
      return i;
    if (g_cover_cache[i].last_used < g_cover_cache[victim].last_used)
      victim = i;
  }
  return victim;
}

void draw_selected_cover(const char *current_dir, const char *rom_name, int is_dir, u16 dest_x, u16 dest_y)
{
  int idx;
  if (is_dir || rom_name == NULL || rom_name[0] == '\0')
  {
    blit_to_screen((u16 *)no_cover_pixels, NO_COVER_WIDTH, NO_COVER_HEIGHT, dest_x, dest_y);
    return;
  }

  idx = cover_cache_find_slot(rom_name);
  if (idx >= 0)
  {
    g_cover_cache[idx].last_used = ++g_cover_lru_clock;
  }
  else
  {
    idx = cover_cache_pick_victim();
    strncpy(g_cover_cache[idx].key, rom_name, sizeof(g_cover_cache[idx].key) - 1);
    g_cover_cache[idx].key[sizeof(g_cover_cache[idx].key) - 1] = '\0';
    g_cover_cache[idx].last_used = ++g_cover_lru_clock;
    g_cover_cache[idx].valid = 1;
    g_cover_cache[idx].has_cover = load_cover_for_rom(current_dir, rom_name, g_cover_cache[idx].pixels);
  }

  if (g_cover_cache[idx].has_cover)
    blit_to_screen(g_cover_cache[idx].pixels, COVER_BOX_W, COVER_BOX_H, dest_x, dest_y);
  else
    blit_to_screen((u16 *)no_cover_pixels, NO_COVER_WIDTH, NO_COVER_HEIGHT, dest_x, dest_y);
}
