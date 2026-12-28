/* ShadowGBA favorites, recents, and library filter helpers */
#include "library_meta.h"

#include <ctype.h>
#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define LIB_META_PATH_MAX (512)

static char g_fav_path[LIB_META_PATH_MAX];
static char g_rec_path[LIB_META_PATH_MAX];
static char g_play_path[LIB_META_PATH_MAX];
static char g_fav_tmp_path[LIB_META_PATH_MAX];
static char g_rec_tmp_path[LIB_META_PATH_MAX];
static char g_play_tmp_path[LIB_META_PATH_MAX];

static char g_favorites[LIB_META_MAX_FAVORITES][LIB_META_NAME_MAX];
static int  g_fav_count = 0;

static char g_recents[LIB_META_MAX_RECENT][LIB_META_NAME_MAX];
static int  g_rec_count = 0;

static char g_play_names[LIB_META_MAX_PLAYTIME][LIB_META_NAME_MAX];
static unsigned int g_play_secs[LIB_META_MAX_PLAYTIME];
static int  g_play_count = 0;

static void copy_trimmed_name(char *dst, size_t dst_size, const char *src)
{
  size_t len;
  if (!dst || dst_size == 0)
    return;
  dst[0] = '\0';
  if (!src)
    return;
  while (*src == ' ' || *src == '\t' || *src == '\r' || *src == '\n')
    src++;
  len = strlen(src);
  while (len > 0 && (src[len - 1] == ' ' || src[len - 1] == '\t' ||
                     src[len - 1] == '\r' || src[len - 1] == '\n'))
    len--;
  if (len == 0)
    return;
  if (len >= dst_size)
    len = dst_size - 1;
  memcpy(dst, src, len);
  dst[len] = '\0';
}

static const char *extract_basename(const char *path)
{
  const char *slash;
  const char *bslash;
  if (!path)
    return "";
  slash = strrchr(path, '/');
  bslash = strrchr(path, '\\');
  if (bslash && (!slash || bslash > slash))
    slash = bslash;
  return slash ? (slash + 1) : path;
}

static void build_file_path(char *out, size_t out_size, const char *base, const char *name)
{
  size_t len;
  if (!base || base[0] == '\0')
  {
    snprintf(out, out_size, "%s", name);
    return;
  }
  len = strlen(base);
  if (base[len - 1] == '/' || base[len - 1] == '\\')
    snprintf(out, out_size, "%s%s", base, name);
  else
    snprintf(out, out_size, "%s/%s", base, name);
}

static int equals_ci(const char *a, const char *b)
{
  if (!a || !b)
    return 0;
  while (*a && *b)
  {
    if (tolower((unsigned char)*a) != tolower((unsigned char)*b))
      return 0;
    a++;
    b++;
  }
  return (*a == '\0' && *b == '\0');
}

static int find_in_list(char list[][LIB_META_NAME_MAX], int count, const char *name)
{
  int i;
  for (i = 0; i < count; i++)
  {
    if (equals_ci(list[i], name))
      return i;
  }
  return -1;
}

static int load_list_file(const char *path, char list[][LIB_META_NAME_MAX], int max_items)
{
  FILE *fp;
  char line[LIB_META_NAME_MAX + 32];
  int count = 0;

  if (!path || path[0] == '\0')
    return 0;

  fp = fopen(path, "rb");
  if (!fp)
    return 0;

  while (fgets(line, (int)sizeof(line), fp) && count < max_items)
  {
    char clean[LIB_META_NAME_MAX];
    const char *raw = line;
    /* Strip UTF-8 BOM on first line */
    if (count == 0 && (unsigned char)raw[0] == 0xEF &&
        (unsigned char)raw[1] == 0xBB && (unsigned char)raw[2] == 0xBF)
      raw += 3;
    copy_trimmed_name(clean, sizeof(clean), raw);
    if (clean[0] == '\0')
      continue;
    if (find_in_list(list, count, clean) >= 0)
      continue;
    snprintf(list[count], LIB_META_NAME_MAX, "%s", clean);
    count++;
  }

  fclose(fp);
  return count;
}

static int save_list_file(const char *path, const char *tmp_path,
                          char list[][LIB_META_NAME_MAX], int count)
{
  FILE *fp;
  int i;

  if (!path || path[0] == '\0' || !tmp_path || tmp_path[0] == '\0')
    return -1;

  fp = fopen(tmp_path, "wb");
  if (!fp)
    return -1;

  for (i = 0; i < count; i++)
  {
    if (fprintf(fp, "%s\n", list[i]) < 0)
    {
      fclose(fp);
      remove(tmp_path);
      return -1;
    }
  }

  if (fclose(fp) != 0)
  {
    remove(tmp_path);
    return -1;
  }

  remove(path);
  if (rename(tmp_path, path) != 0)
  {
    remove(tmp_path);
    return -1;
  }
  return 0;
}

void library_meta_reset_state(void)
{
  g_fav_count = 0;
  g_rec_count = 0;
  g_play_count = 0;
  memset(g_favorites, 0, sizeof(g_favorites));
  memset(g_recents, 0, sizeof(g_recents));
  memset(g_play_names, 0, sizeof(g_play_names));
  memset(g_play_secs, 0, sizeof(g_play_secs));
}

void library_meta_init(const char *base_path)
{
  build_file_path(g_fav_path, sizeof(g_fav_path), base_path, "favorites.txt");
  build_file_path(g_fav_tmp_path, sizeof(g_fav_tmp_path), base_path, "favorites.txt.tmp");
  build_file_path(g_rec_path, sizeof(g_rec_path), base_path, "recent.txt");
  build_file_path(g_rec_tmp_path, sizeof(g_rec_tmp_path), base_path, "recent.txt.tmp");
  build_file_path(g_play_path, sizeof(g_play_path), base_path, "playtime.txt");
  build_file_path(g_play_tmp_path, sizeof(g_play_tmp_path), base_path, "playtime.txt.tmp");
  library_meta_reset_state();
  (void)library_meta_load_favorites();
  (void)library_meta_load_recent();
  (void)library_meta_load_playtime();
}

int library_meta_load_favorites(void)
{
  g_fav_count = load_list_file(g_fav_path, g_favorites, LIB_META_MAX_FAVORITES);
  return g_fav_count;
}

int library_meta_load_recent(void)
{
  g_rec_count = load_list_file(g_rec_path, g_recents, LIB_META_MAX_RECENT);
  return g_rec_count;
}

int library_meta_save_favorites(void)
{
  return save_list_file(g_fav_path, g_fav_tmp_path, g_favorites, g_fav_count);
}

int library_meta_save_recent(void)
{
  return save_list_file(g_rec_path, g_rec_tmp_path, g_recents, g_rec_count);
}

int library_meta_is_favorite(const char *filename)
{
  char clean[LIB_META_NAME_MAX];
  copy_trimmed_name(clean, sizeof(clean), extract_basename(filename));
  if (clean[0] == '\0')
    return 0;
  return find_in_list(g_favorites, g_fav_count, clean) >= 0 ? 1 : 0;
}

int library_meta_toggle_favorite(const char *filename)
{
  char clean[LIB_META_NAME_MAX];
  int idx;
  int i;

  copy_trimmed_name(clean, sizeof(clean), extract_basename(filename));
  if (clean[0] == '\0')
    return -1;

  idx = find_in_list(g_favorites, g_fav_count, clean);
  if (idx >= 0)
  {
    for (i = idx; i + 1 < g_fav_count; i++)
      memmove(g_favorites[i], g_favorites[i + 1], LIB_META_NAME_MAX);
    g_fav_count--;
    (void)library_meta_save_favorites();
    return 0;
  }

  if (g_fav_count >= LIB_META_MAX_FAVORITES)
    return -1;

  snprintf(g_favorites[g_fav_count], LIB_META_NAME_MAX, "%s", clean);
  g_fav_count++;
  (void)library_meta_save_favorites();
  return 1;
}

int library_meta_get_favorite_count(void)
{
  return g_fav_count;
}

int library_meta_record_recent(const char *filename)
{
  char clean[LIB_META_NAME_MAX];
  int idx;
  int i;

  copy_trimmed_name(clean, sizeof(clean), extract_basename(filename));
  if (clean[0] == '\0')
    return -1;

  idx = find_in_list(g_recents, g_rec_count, clean);
  if (idx >= 0)
  {
    for (i = idx; i > 0; i--)
      memmove(g_recents[i], g_recents[i - 1], LIB_META_NAME_MAX);
    snprintf(g_recents[0], LIB_META_NAME_MAX, "%s", clean);
    (void)library_meta_save_recent();
    return g_rec_count;
  }

  if (g_rec_count < LIB_META_MAX_RECENT)
    g_rec_count++;
  for (i = g_rec_count - 1; i > 0; i--)
    memmove(g_recents[i], g_recents[i - 1], LIB_META_NAME_MAX);
  snprintf(g_recents[0], LIB_META_NAME_MAX, "%s", clean);
  (void)library_meta_save_recent();
  return g_rec_count;
}

int library_meta_get_recent_index(const char *filename)
{
  char clean[LIB_META_NAME_MAX];
  copy_trimmed_name(clean, sizeof(clean), extract_basename(filename));
  if (clean[0] == '\0')
    return -1;
  return find_in_list(g_recents, g_rec_count, clean);
}

int library_meta_get_recent_count(void)
{
  return g_rec_count;
}

int library_meta_substr_ci(const char *haystack, const char *needle)
{
  size_t i, j;
  if (!needle || needle[0] == '\0')
    return 1;
  if (!haystack || haystack[0] == '\0')
    return 0;

  for (i = 0; haystack[i] != '\0'; i++)
  {
    for (j = 0; needle[j] != '\0' && haystack[i + j] != '\0'; j++)
    {
      if (tolower((unsigned char)haystack[i + j]) != tolower((unsigned char)needle[j]))
        break;
    }
    if (needle[j] == '\0')
      return 1;
  }
  return 0;
}

int library_meta_matches_filter(const char *filename,
                                int view_mode,
                                const char *query,
                                const char *genre_filter,
                                const char *year_filter,
                                const char *rom_genre,
                                const char *rom_year)
{
  if (!filename || filename[0] == '\0')
    return 0;
  if (view_mode == LIB_VIEW_FAVORITES && !library_meta_is_favorite(filename))
    return 0;
  if (view_mode == LIB_VIEW_RECENT && library_meta_get_recent_index(filename) < 0)
    return 0;
  if (query && query[0] != '\0' && !library_meta_substr_ci(filename, query))
    return 0;
  if (genre_filter && genre_filter[0] != '\0' &&
      !library_meta_substr_ci(rom_genre ? rom_genre : "", genre_filter))
    return 0;
  if (year_filter && year_filter[0] != '\0' &&
      !equals_ci(rom_year ? rom_year : "", year_filter))
    return 0;
  return 1;
}

int library_meta_load_playtime(void)
{
  FILE *fp;
  char line[LIB_META_NAME_MAX + 64];
  int first = 1;

  g_play_count = 0;
  if (g_play_path[0] == '\0')
    return 0;
  fp = fopen(g_play_path, "rb");
  if (!fp)
    return 0;

  while (fgets(line, (int)sizeof(line), fp) && g_play_count < LIB_META_MAX_PLAYTIME)
  {
    const char *raw = line;
    char *sep;
    char clean[LIB_META_NAME_MAX];
    char *endp = NULL;
    unsigned long secs;
    int existing;

    if (first && (unsigned char)raw[0] == 0xEF &&
        (unsigned char)raw[1] == 0xBB && (unsigned char)raw[2] == 0xBF)
      raw += 3;
    first = 0;

    sep = strrchr((char *)raw, '|');
    if (!sep)
      continue;
    *sep = '\0';
    sep++;
    while (*sep == ' ' || *sep == '\t') sep++;
    if (*sep == '-' || !isdigit((unsigned char)*sep))
      continue;
    secs = strtoul(sep, &endp, 10);
    if (endp == sep || secs == ULONG_MAX || secs > UINT_MAX)
      continue;
    while (*endp == ' ' || *endp == '\t' || *endp == '\r' || *endp == '\n') endp++;
    if (*endp != '\0')
      continue;

    copy_trimmed_name(clean, sizeof(clean), raw);
    if (clean[0] == '\0')
      continue;
    existing = find_in_list(g_play_names, g_play_count, clean);
    if (existing >= 0)
    {
      g_play_secs[existing] = (unsigned int)secs;
      continue;
    }
    snprintf(g_play_names[g_play_count], LIB_META_NAME_MAX, "%s", clean);
    g_play_secs[g_play_count] = (unsigned int)secs;
    g_play_count++;
  }

  fclose(fp);
  return g_play_count;
}

int library_meta_save_playtime(void)
{
  FILE *fp;
  int i;

  if (g_play_path[0] == '\0' || g_play_tmp_path[0] == '\0')
    return -1;
  fp = fopen(g_play_tmp_path, "wb");
  if (!fp)
    return -1;
  for (i = 0; i < g_play_count; i++)
  {
    if (fprintf(fp, "%s|%u\n", g_play_names[i], g_play_secs[i]) < 0)
    {
      fclose(fp);
      remove(g_play_tmp_path);
      return -1;
    }
  }
  if (fclose(fp) != 0)
  {
    remove(g_play_tmp_path);
    return -1;
  }
  remove(g_play_path);
  if (rename(g_play_tmp_path, g_play_path) != 0)
  {
    remove(g_play_tmp_path);
    return -1;
  }
  return 0;
}

int library_meta_get_playtime_count(void)
{
  return g_play_count;
}

unsigned int library_meta_get_playtime(const char *filename)
{
  char clean[LIB_META_NAME_MAX];
  int idx;
  copy_trimmed_name(clean, sizeof(clean), extract_basename(filename));
  if (clean[0] == '\0')
    return 0u;
  idx = find_in_list(g_play_names, g_play_count, clean);
  return idx >= 0 ? g_play_secs[idx] : 0u;
}

int library_meta_add_playtime(const char *filename, unsigned int seconds)
{
  char clean[LIB_META_NAME_MAX];
  int idx;
  copy_trimmed_name(clean, sizeof(clean), extract_basename(filename));
  if (clean[0] == '\0')
    return -1;
  if (seconds == 0u)
    return 0;

  idx = find_in_list(g_play_names, g_play_count, clean);
  if (idx >= 0)
  {
    if (UINT_MAX - g_play_secs[idx] < seconds)
      g_play_secs[idx] = UINT_MAX;
    else
      g_play_secs[idx] += seconds;
    return library_meta_save_playtime();
  }
  if (g_play_count >= LIB_META_MAX_PLAYTIME)
    return -1;

  snprintf(g_play_names[g_play_count], LIB_META_NAME_MAX, "%s", clean);
  g_play_secs[g_play_count] = seconds;
  g_play_count++;
  return library_meta_save_playtime();
}

void library_meta_format_playtime(unsigned int seconds, char *out, unsigned int out_size)
{
  unsigned int mins;
  if (!out || out_size == 0)
    return;
  mins = seconds / 60u;
  if (mins < 60u)
    snprintf(out, out_size, "%um", mins);
  else
    snprintf(out, out_size, "%uh %02um", mins / 60u, mins % 60u);
}
