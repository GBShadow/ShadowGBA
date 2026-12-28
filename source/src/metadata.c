/* ShadowGBA lightweight ROM metadata loader (covers/<rom_basename>.txt) */
#ifndef METADATA_HOST_TEST
#include "common.h"
#include "cover.h"
#else
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#ifndef MAX_PATH
#define MAX_PATH (512)
#endif
extern char dir_covers[MAX_PATH];
extern char main_path[MAX_PATH];
#endif

#include "metadata.h"

#define META_CACHE_SLOTS (8)

typedef struct
{
  char key[MAX_PATH];
  unsigned int last_used;
  int valid;
  RomMetadata data;
} MetaCacheEntry;

static MetaCacheEntry g_meta_cache[META_CACHE_SLOTS];
static unsigned int g_meta_lru_clock = 0;

void clear_metadata_cache(void)
{
  memset(g_meta_cache, 0, sizeof(g_meta_cache));
  g_meta_lru_clock = 0;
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

static void copy_sanitized(char *dst, size_t dst_size, const char *src)
{
  size_t j = 0;
  int prev_space = 1;
  size_t i;

  if (!dst || dst_size == 0)
    return;

  for (i = 0; src && src[i] != '\0' && j + 1 < dst_size; i++)
  {
    unsigned char ch = (unsigned char)src[i];
    if (ch == '\r' || ch == '\n' || ch == '\t')
      ch = ' ';
    if (ch < 0x20 || ch > 0x7E)
      continue;
    if (ch == ' ')
    {
      if (prev_space)
        continue;
      prev_space = 1;
    }
    else
    {
      prev_space = 0;
    }
    dst[j++] = (char)ch;
  }

  while (j > 0 && dst[j - 1] == ' ')
    j--;
  dst[j] = '\0';
}

int metadata_parse_buffer(const char *buf, size_t len, RomMetadata *out)
{
  size_t pos = 0;
  int any_field = 0;

  if (!out)
    return 0;
  memset(out, 0, sizeof(*out));
  if (!buf || len == 0)
    return 0;

  if (len > META_MAX_FILE_BYTES)
    len = META_MAX_FILE_BYTES;

  /* Skip optional UTF-8 BOM */
  if (len >= 3 && (unsigned char)buf[0] == 0xEF &&
      (unsigned char)buf[1] == 0xBB && (unsigned char)buf[2] == 0xBF)
  {
    pos = 3;
  }

  while (pos < len)
  {
    size_t line_start = pos;
    size_t line_end;
    char line[320];
    size_t line_len;
    char *eq;
    char *key;
    char *val;

    while (pos < len && buf[pos] != '\n')
      pos++;
    line_end = pos;
    if (pos < len && buf[pos] == '\n')
      pos++;

    while (line_end > line_start && buf[line_end - 1] == '\r')
      line_end--;

    line_len = line_end - line_start;
    if (line_len == 0)
      continue;
    if (line_len >= sizeof(line))
      line_len = sizeof(line) - 1;
    memcpy(line, buf + line_start, line_len);
    line[line_len] = '\0';

    if (line[0] == '#' || line[0] == ';')
      continue;

    eq = strchr(line, '=');
    if (!eq)
      continue;
    *eq = '\0';
    key = line;
    val = eq + 1;

    while (*key == ' ' || *key == '\t') key++;
    {
      size_t klen = strlen(key);
      while (klen > 0 && (key[klen - 1] == ' ' || key[klen - 1] == '\t'))
        key[--klen] = '\0';
    }

    if (strcmp(key, "title") == 0)
    {
      copy_sanitized(out->title, sizeof(out->title), val);
      any_field |= (out->title[0] != '\0');
    }
    else if (strcmp(key, "year") == 0)
    {
      copy_sanitized(out->year, sizeof(out->year), val);
      any_field |= (out->year[0] != '\0');
    }
    else if (strcmp(key, "developer") == 0)
    {
      copy_sanitized(out->developer, sizeof(out->developer), val);
      any_field |= (out->developer[0] != '\0');
    }
    else if (strcmp(key, "publisher") == 0)
    {
      copy_sanitized(out->publisher, sizeof(out->publisher), val);
      any_field |= (out->publisher[0] != '\0');
    }
    else if (strcmp(key, "genre") == 0)
    {
      copy_sanitized(out->genre, sizeof(out->genre), val);
      any_field |= (out->genre[0] != '\0');
    }
    else if (strcmp(key, "players") == 0)
    {
      copy_sanitized(out->players, sizeof(out->players), val);
      any_field |= (out->players[0] != '\0');
    }
    else if (strcmp(key, "rating") == 0)
    {
      copy_sanitized(out->rating, sizeof(out->rating), val);
      any_field |= (out->rating[0] != '\0');
    }
    else if (strcmp(key, "description") == 0)
    {
      copy_sanitized(out->description, sizeof(out->description), val);
      any_field |= (out->description[0] != '\0');
    }
  }

  out->loaded = any_field ? 1 : 0;
  return out->loaded;
}

int metadata_wrap_lines(const char *text, int max_cols, int max_lines, char out_lines[][44])
{
  int line = 0;
  size_t pos = 0;
  size_t len;

  if (!text || !out_lines || max_cols <= 0 || max_lines <= 0)
    return 0;
  if (max_cols > 42)
    max_cols = 42;

  len = strlen(text);
  while (pos < len && line < max_lines)
  {
    size_t take;
    size_t split;

    while (pos < len && text[pos] == ' ')
      pos++;
    if (pos >= len)
      break;

    if (len - pos <= (size_t)max_cols)
    {
      take = len - pos;
      memcpy(out_lines[line], text + pos, take);
      out_lines[line][take] = '\0';
      line++;
      break;
    }

    if (line == max_lines - 1)
    {
      size_t keep = (max_cols > 3) ? (size_t)(max_cols - 3) : (size_t)max_cols;
      memcpy(out_lines[line], text + pos, keep);
      if (max_cols > 3)
      {
        memcpy(out_lines[line] + keep, "...", 3);
        out_lines[line][keep + 3] = '\0';
      }
      else
      {
        out_lines[line][keep] = '\0';
      }
      line++;
      break;
    }

    split = pos + (size_t)max_cols;
    while (split > pos && text[split] != ' ')
      split--;
    if (split == pos)
      split = pos + (size_t)max_cols;

    take = split - pos;
    memcpy(out_lines[line], text + pos, take);
    out_lines[line][take] = '\0';
    pos = split;
    line++;
  }

  return line;
}

static int try_load_metadata_txt(const char *path, RomMetadata *out)
{
  FILE *fp;
  long fsize;
  char buf[META_MAX_FILE_BYTES];
  size_t nread;

  fp = fopen(path, "rb");
  if (!fp)
    return 0;

  if (fseek(fp, 0, SEEK_END) != 0)
  {
    fclose(fp);
    return 0;
  }
  fsize = ftell(fp);
  if (fsize <= 0 || (unsigned long)fsize > META_MAX_FILE_BYTES)
  {
    fclose(fp);
    return 0;
  }
  if (fseek(fp, 0, SEEK_SET) != 0)
  {
    fclose(fp);
    return 0;
  }

  nread = fread(buf, 1, (size_t)fsize, fp);
  fclose(fp);
  if (nread == 0)
    return 0;

  return metadata_parse_buffer(buf, nread, out);
}

static int load_metadata_for_rom(const char *current_dir, const char *rom_name, RomMetadata *out)
{
  char base[MAX_PATH];
  char rel[MAX_PATH];
  char cand[MAX_PATH];
  int n;

  strip_extension(rom_name, base, sizeof(base));
  if (base[0] == '\0')
    return 0;

  if (dir_covers[0] != '\0')
  {
    n = snprintf(rel, sizeof(rel), "%s.txt", base);
    if (n > 0 && (size_t)n < sizeof(rel))
    {
      join_dir_path(cand, sizeof(cand), dir_covers, rel);
      if (try_load_metadata_txt(cand, out))
        return 1;
    }
  }

  if (current_dir && current_dir[0] != '\0')
  {
    n = snprintf(rel, sizeof(rel), "covers/%s.txt", base);
    if (n > 0 && (size_t)n < sizeof(rel))
    {
      join_dir_path(cand, sizeof(cand), current_dir, rel);
      if (try_load_metadata_txt(cand, out))
        return 1;
    }
  }

  if (main_path[0] != '\0')
  {
    n = snprintf(rel, sizeof(rel), "covers/%s.txt", base);
    if (n > 0 && (size_t)n < sizeof(rel))
    {
      join_dir_path(cand, sizeof(cand), main_path, rel);
      if (try_load_metadata_txt(cand, out))
        return 1;
    }
  }

  return 0;
}

/* BEGIN_META_LRU_LOOKUP */
static int meta_cache_find_slot(const char *rom_name)
{
  int i;
  for (i = 0; i < META_CACHE_SLOTS; i++)
  {
    if (g_meta_cache[i].valid && strcmp(g_meta_cache[i].key, rom_name) == 0)
      return i;
  }
  return -1;
}

static int meta_cache_pick_victim(void)
{
  int i;
  int victim = 0;
  for (i = 0; i < META_CACHE_SLOTS; i++)
  {
    if (!g_meta_cache[i].valid)
      return i;
    if (g_meta_cache[i].last_used < g_meta_cache[victim].last_used)
      victim = i;
  }
  return victim;
}

const RomMetadata *metadata_get_for_rom(const char *current_dir, const char *rom_name, int is_dir)
{
  int idx;
  if (is_dir || !rom_name || rom_name[0] == '\0')
    return NULL;

  idx = meta_cache_find_slot(rom_name);
  if (idx >= 0)
  {
    g_meta_cache[idx].last_used = ++g_meta_lru_clock;
    return g_meta_cache[idx].data.loaded ? &g_meta_cache[idx].data : NULL;
  }

  idx = meta_cache_pick_victim();
  memset(&g_meta_cache[idx], 0, sizeof(g_meta_cache[idx]));
  strncpy(g_meta_cache[idx].key, rom_name, sizeof(g_meta_cache[idx].key) - 1);
  g_meta_cache[idx].key[sizeof(g_meta_cache[idx].key) - 1] = '\0';
  g_meta_cache[idx].last_used = ++g_meta_lru_clock;
  g_meta_cache[idx].valid = 1;
  (void)load_metadata_for_rom(current_dir, rom_name, &g_meta_cache[idx].data);

  return g_meta_cache[idx].data.loaded ? &g_meta_cache[idx].data : NULL;
}
/* END_META_LRU_LOOKUP */
