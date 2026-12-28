/* unofficial gameplaySP kai
 *
 * Copyright (C) 2006 Exophase <exophase@gmail.com>
 * Copyright (C) 2007 takka <takka@tfact.net>
 *
 * This program is free software; you can redistribute it and/or
 * modify it under the terms of the GNU General Public Licens e as
 * published by the Free Software Foundation; either version 2 of
 * the License, or (at your option) any later version.
 *
 * This program is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the GNU
 * General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with this program; if not, write to the Free Software
 * Foundation, Inc., 51 Franklin Street, Fifth Floor, Boston, MA 02110-1301 USA
 */

#include "common.h"
#include "cover.h"
#include "metadata.h"
#include "library_meta.h"

#define GPSP_CONFIG_FILENAME  "tempgba.cfg"
#define GPSP_LEGACY_CONFIG_NUM   (15 + 16) /* 31 words */
#define GPSP_AUTOSAVE_CONFIG_NUM (16 + 16) /* 32 words */
#define GPSP_CONFIG_40_NUM       (24 + 16) /* 40 words */
#define GPSP_CONFIG_NUM          (25 + 16) /* 41 words: + lcd_filter */
#define GPSP_GAME_CONFIG_NUM   (7 + 16)

/* Pixel GBA Design Tokens (COLOR15 = BGR555) */
#define COLOR_PIXEL_GROUND    COLOR15( 0,  1,  3) /* #050d18 */
#define COLOR_PIXEL_GROUND2   COLOR15( 1,  3,  5) /* #0a1828 */
#define COLOR_PIXEL_BORDER    COLOR15( 3,  7, 10) /* #1e3a55 */
#define COLOR_PIXEL_INK       COLOR15(30, 29, 27) /* #f4ecd8 */
#define COLOR_PIXEL_MUTED     COLOR15(25, 23, 19) /* #c9bf9e */
#define COLOR_PIXEL_ACCENT    COLOR15(30, 20,  4) /* #f5a623 */
#define COLOR_PIXEL_ACCENT_2  COLOR15(28, 17,  2) /* #e08a14 */
#define COLOR_PIXEL_OK        COLOR15(15, 25, 13) /* #7bc96f */
#define COLOR_PIXEL_DANGER    COLOR15(28, 10,  8) /* #e05545 */
#define COLOR_PIXEL_FOCUS_FG  COLOR15( 3,  2,  0) /* #1a1000 */

#define COLOR_BG            COLOR_PIXEL_GROUND
#define COLOR_ROM_INFO      COLOR_PIXEL_ACCENT
#define COLOR_ACTIVE_ITEM   COLOR_PIXEL_ACCENT
#define COLOR_INACTIVE_ITEM COLOR_PIXEL_INK

#define COLOR_HELP_TEXT     COLOR_PIXEL_MUTED
#define COLOR_INACTIVE_DIR  COLOR_PIXEL_MUTED
#define COLOR_SCROLL_BAR    COLOR_PIXEL_BORDER

#define COLOR_BATT_NORMAL   COLOR_PIXEL_MUTED
#define COLOR_BATT_LOW      COLOR_PIXEL_ACCENT
#define COLOR_BATT_CHARG    COLOR_PIXEL_OK

#define PIXEL_TOPBAR_H      (24)
#define PIXEL_FOOTER_Y      (250)
#define PIXEL_LIST_W        (216)
#define PIXEL_DETAIL_X      (PIXEL_LIST_W + 2)
#define PIXEL_BADGE_W       (26)
#define PIXEL_BADGE_GAP     (8)

#define FOOTER_MODE_LIBRARY (0)
#define FOOTER_MODE_EMPTY   (1)
#define FOOTER_MODE_MENU    (2)
#define FOOTER_MODE_SLOTS   (3)
#define FOOTER_MODE_SETTING (4)

#define FILE_LIST_ROWS      (20)
#define FILE_LIST_POS_X     (18)
#define FILE_LIST_POS_Y     (16)
#define DIR_LIST_POS_X      (360)
#define PAGE_SCROLL_NUM     (10)

#define MENU_LIST_POS_X     (18)

#define SCREEN_IMAGE_POS_X  (228)
#define SCREEN_IMAGE_POS_Y  (40)

#define BATT_STATUS_POS_X   (PSP_SCREEN_WIDTH - (FONTWIDTH * 14))  // 396
#define TIME_STATUS_POS_X   (BATT_STATUS_POS_X - (FONTWIDTH * 22)) // 264
#define DIR_NAME_LENGTH     ((TIME_STATUS_POS_X / FONTWIDTH) - 2)  // 42

// scroll bar
#define SBAR_X1  (2)
#define SBAR_X2  (12)
#define SBAR_Y1  (16)
#define SBAR_Y2  (255)

#define SBAR_T   (SBAR_Y1 + 2)
#define SBAR_B   (SBAR_Y2 - 2)
#define SBAR_H   (SBAR_B - SBAR_T)
#define SBAR_X1I (SBAR_X1 + 2)
#define SBAR_X2I (SBAR_X2 - 2)
#define SBAR_Y1I (SBAR_H * scroll_value[0] / num[0] + SBAR_T)
#define SBAR_Y2I (SBAR_H * (scroll_value[0] + FILE_LIST_ROWS) / num[0] + SBAR_T)


typedef enum
{
  NUMBER_SELECTION_OPTION = 0x01,
  STRING_SELECTION_OPTION = 0x02,
  SUBMENU_OPTION          = 0x04,
  ACTION_OPTION           = 0x08
} MENU_OPTION_TYPE_ENUM;

struct _MenuType
{
  void (*init_function)(void);
  void (*passive_function)(void);
  struct _MenuOptionType *options;
  u32 num_options;
};

typedef enum
{
  MENU_ACT_NONE = 0,
  MENU_ACT_INIT,
  MENU_ACT_EXIT,
  MENU_ACT_QUIT,
  MENU_ACT_RESET,
  MENU_ACT_SUSPEND,
  MENU_ACT_SCREEN_CAPTURE,
  MENU_ACT_SELECT_SAVESTATE,
  MENU_ACT_SAVE_STATE,
  MENU_ACT_LOAD_STATE,
  MENU_ACT_LOAD_AUTOSAVE,
  MENU_ACT_AUTOSAVE_CHANGED,
  MENU_ACT_REWIND_CHANGED,
  MENU_ACT_REWIND_STEP,
  MENU_ACT_SOLAR_CHANGED,
  MENU_ACT_SAVE_TYPE_CHANGED,
  MENU_ACT_LOAD_STATE_FILE,
  MENU_ACT_LINK_HOST,
  MENU_ACT_LINK_JOIN,
  MENU_ACT_LINK_DISCONNECT,
  MENU_ACT_LINK_ROOM_CHANGED,
  MENU_ACT_LINK_LOG_CHANGED,
  MENU_ACT_LINK_CLEAR_LOG,
  MENU_ACT_SOUND_VOLUME_CHANGED,
  MENU_ACT_TURBO_SKIP_CHANGED,
  MENU_ACT_DEFAULT,
  MENU_ACT_LOAD_CHEAT_FILE,
  MENU_ACT_LOAD_FILE
} MENU_ACTION_ID;

struct _MenuOptionType
{
  MENU_ACTION_ID action_id;
  void (*passive_function)(void);
  struct _MenuType *sub_menu;
  const char *display_string;
  void *options;
  u32 *current_option;
  u32 num_options;
  u32 help_string;
  u32 line_number;
  MENU_OPTION_TYPE_ENUM option_type;
};

typedef struct _MenuOptionType MenuOptionType;
typedef struct _MenuType MenuType;

#define MAKE_MENU(name, init_function, passive_function)                      \
  MenuType name##_menu =                                                      \
  {                                                                           \
    init_function,                                                            \
    passive_function,                                                         \
    name##_options,                                                           \
    sizeof(name##_options) / sizeof(MenuOptionType)                           \
  }                                                                           \

#define GAMEPAD_CONFIG_OPTION(display_string, number)                         \
{                                                                             \
  MENU_ACT_NONE,                                                              \
  NULL,                                                                       \
  NULL,                                                                       \
  display_string,                                                             \
  gamepad_config_buttons,                                                     \
  gamepad_config_map + gamepad_config_line_to_button[number],                 \
  sizeof(gamepad_config_buttons) / sizeof(gamepad_config_buttons[0]),         \
  MSG_PAD_MENU_HELP_0,                                                        \
  number,                                                                     \
  STRING_SELECTION_OPTION                                                     \
}                                                                             \

#define ANALOG_CONFIG_OPTION(display_string, number)                          \
{                                                                             \
  MENU_ACT_NONE,                                                              \
  NULL,                                                                       \
  NULL,                                                                       \
  display_string,                                                             \
  gamepad_config_buttons,                                                     \
  gamepad_config_map + number + 12,                                           \
  sizeof(gamepad_config_buttons) / sizeof(gamepad_config_buttons[0]),         \
  MSG_PAD_MENU_HELP_0,                                                        \
  number,                                                                     \
  STRING_SELECTION_OPTION                                                     \
}                                                                             \

#define CHEAT_OPTION(number)                                                  \
{                                                                             \
  MENU_ACT_NONE,                                                              \
  NULL,                                                                       \
  NULL,                                                                       \
  cheat_format_str[number],                                                   \
  enable_disable_options,                                                     \
  &(cheats[number].cheat_active),                                             \
  2,                                                                          \
  MSG_CHEAT_MENU_HELP_0,                                                      \
  (number) % 10,                                                              \
  STRING_SELECTION_OPTION                                                     \
}                                                                             \

#define SAVESTATE_OPTION(number)                                              \
{                                                                             \
  MENU_ACT_SELECT_SAVESTATE,                                                  \
  NULL,                                                                       \
  NULL,                                                                       \
  savestate_timestamps[number],                                               \
  NULL,                                                                       \
  &savestate_action,                                                          \
  2,                                                                          \
  MSG_STATE_MENU_HELP_0,                                                      \
  number,                                                                     \
  NUMBER_SELECTION_OPTION | ACTION_OPTION                                     \
}                                                                             \

#define ACTION_OPTION(action_function, passive_function, display_string, help_string, line_number) \
{                                                                             \
  action_function,                                                            \
  passive_function,                                                           \
  NULL,                                                                       \
  display_string,                                                             \
  NULL,                                                                       \
  NULL,                                                                       \
  0,                                                                          \
  help_string,                                                                \
  line_number,                                                                \
  ACTION_OPTION                                                               \
}                                                                             \

#define SUBMENU_OPTION(sub_menu, display_string, help_string, line_number)    \
{                                                                             \
  MENU_ACT_NONE,                                                              \
  NULL,                                                                       \
  sub_menu,                                                                   \
  display_string,                                                             \
  NULL,                                                                       \
  NULL,                                                                       \
  sizeof(sub_menu) / sizeof(MenuOptionType),                                  \
  help_string,                                                                \
  line_number,                                                                \
  SUBMENU_OPTION                                                              \
}                                                                             \

#define ACTION_SUBMENU_OPTION(sub_menu, action_function, display_string, help_string, line_number) \
{                                                                             \
  action_function,                                                            \
  NULL,                                                                       \
  sub_menu,                                                                   \
  display_string,                                                             \
  NULL,                                                                       \
  NULL,                                                                       \
  sizeof(sub_menu) / sizeof(MenuOptionType),                                  \
  help_string,                                                                \
  line_number,                                                                \
  SUBMENU_OPTION | ACTION_OPTION                                              \
}                                                                             \

#define SELECTION_OPTION(passive_function, display_string, options, option_ptr, num_options, help_string, line_number, type) \
{                                                                             \
  MENU_ACT_NONE,                                                              \
  passive_function,                                                           \
  NULL,                                                                       \
  display_string,                                                             \
  options,                                                                    \
  option_ptr,                                                                 \
  num_options,                                                                \
  help_string,                                                                \
  line_number,                                                                \
  type                                                                        \
}                                                                             \

#define ACTION_SELECTION_OPTION(action_function, passive_function, display_string, options, option_ptr, num_options, help_string, line_number, type) \
{                                                                             \
  action_function,                                                            \
  passive_function,                                                           \
  NULL,                                                                       \
  display_string,                                                             \
  options,                                                                    \
  option_ptr,                                                                 \
  num_options,                                                                \
  help_string,                                                                \
  line_number,                                                                \
  type | ACTION_OPTION                                                        \
}                                                                             \


#define STRING_SELECTION_OPTION(passive_function, display_string, options, option_ptr, num_options, help_string, line_number) \
  SELECTION_OPTION(passive_function, display_string, options, option_ptr, num_options, help_string, line_number, STRING_SELECTION_OPTION)

#define NUMERIC_SELECTION_OPTION(passive_function, display_string, option_ptr, num_options, help_string, line_number) \
  SELECTION_OPTION(passive_function, display_string, NULL, option_ptr, num_options, help_string, line_number, NUMBER_SELECTION_OPTION)

#define STRING_SELECTION_ACTION_OPTION(action_function, passive_function, display_string, options, option_ptr, num_options, help_string, line_number) \
  ACTION_SELECTION_OPTION(action_function, passive_function, display_string,  options, option_ptr, num_options, help_string, line_number, STRING_SELECTION_OPTION)

#define NUMERIC_SELECTION_ACTION_OPTION(action_function, passive_function, display_string, option_ptr, num_options, help_string, line_number) \
  ACTION_SELECTION_OPTION(action_function, passive_function, display_string,  NULL, option_ptr, num_options, help_string, line_number, NUMBER_SELECTION_OPTION)

#define NUMERIC_SELECTION_ACTION_HIDE_OPTION(action_function, passive_function, display_string, option_ptr, num_options, help_string, line_number) \
  ACTION_SELECTION_OPTION(action_function, passive_function, display_string, NULL, option_ptr, num_options, help_string, line_number, NUMBER_SELECTION_OPTION)


char dir_roms[MAX_PATH];
char dir_save[MAX_PATH];
char dir_state[MAX_PATH];
char dir_cfg[MAX_PATH];
char dir_snap[MAX_PATH];
char dir_cheat[MAX_PATH];//cheat

u32 menu_cheat_page = 0;
u32 ALIGN_DATA gamepad_config_line_to_button[] =
{
 8,
 6,
 7,
 9,
 1,
 2,
 3,
 0,
 4,
 5,
 11,
 10,
};

u32 savestate_slot = 0;
u32 option_autosave_interval = 0; /* index: 0=Off, 1=5m, 2=10m, 3=15m, 4=20m, 5=30m, 6=60m */
u32 option_rewind_mode = 0;       /* 0=Off, 1=1s, 2=2s */
u32 option_bios_mode = BIOS_MODE_AUTO; /* 0=Auto, 1=External, 2=HLE */
u32 option_solar_level = SOLAR_DEFAULT_LEVEL; /* 0..10 (Boktai) */
u32 option_save_type_override = 0; /* 0=Auto..6=None */
u32 option_link_debug_overlay = 0;
u32 option_link_log_level = 1; /* 0=Off, 1=Info, 2=Verbose */
static int  g_lib_view_mode = LIB_VIEW_ALL;
static char g_lib_query[LIB_META_QUERY_MAX + 1];
static char g_lib_genre[LIB_META_FACET_MAX];
static char g_lib_year[12];
#define LANG_PTBR (4)

static inline const char *tr(const char *en, const char *pt)
{
  return (option_language == LANG_PTBR) ? pt : en;
}

static const char *g_lib_view_names[3] = { "All", "Favorites", "Recent" };
static const char *g_lib_view_names_pt[3] = { "Todos", "Favoritos", "Recentes" };

static int sort_recent_function(const void *a, const void *b)
{
  const char *na = *(const char * const *)a;
  const char *nb = *(const char * const *)b;
  int ia = library_meta_get_recent_index(na);
  int ib = library_meta_get_recent_index(nb);
  if (ia < 0) ia = 9999;
  if (ib < 0) ib = 9999;
  if (ia != ib) return ia - ib;
  return strcasecmp(na, nb);
}

static u32 g_rewind_frames = 0;
static u8 *g_rewind_raw_buf = NULL;

static void rewind_apply_mode(void)
{
  g_rewind_frames = 0;
  if (!option_rewind_mode || adhoc_link_is_connected())
  {
    rewind_shutdown();
    if (g_rewind_raw_buf)
    {
      free(g_rewind_raw_buf);
      g_rewind_raw_buf = NULL;
    }
    return;
  }
  if (!g_rewind_raw_buf)
  {
    g_rewind_raw_buf = (u8 *)malloc(0x80000u);
    if (!g_rewind_raw_buf)
    {
      option_rewind_mode = 0;
      rewind_shutdown();
      return;
    }
  }
  if (!rewind_is_enabled())
  {
    if (rewind_init(REWIND_DEFAULT_POOL_BYTES, REWIND_DEFAULT_MAX_SLOTS) != REWIND_OK)
    {
      option_rewind_mode = 0;
      free(g_rewind_raw_buf);
      g_rewind_raw_buf = NULL;
    }
  }
}

int rewind_step_now(void)
{
  u32 out_len = 0;
  if (option_rewind_mode == 0 || adhoc_link_is_connected() || !g_rewind_raw_buf)
    return REWIND_ERR_DISABLED;
  if (rewind_pop(g_rewind_raw_buf, 0x80000u, &out_len) != REWIND_OK)
    return REWIND_ERR_EMPTY;
  return memory_restore_raw_savestate(g_rewind_raw_buf, out_len);
}

void rewind_tick(void)
{
  u32 interval;
  if (option_rewind_mode == 0 || adhoc_link_is_connected() || !g_rewind_raw_buf)
    return;

  if (get_pad_input(PSP_CTRL_LTRIGGER | PSP_CTRL_SELECT) ==
      (PSP_CTRL_LTRIGGER | PSP_CTRL_SELECT))
  {
    if (rewind_step_now() == 0)
      g_rewind_frames = 0;
    return;
  }

  interval = (option_rewind_mode == 1) ? 60u : 120u;
  g_rewind_frames++;
  if (g_rewind_frames >= interval)
  {
    int sz;
    g_rewind_frames = 0;
    sz = memory_capture_raw_savestate(g_rewind_raw_buf, 0x80000u);
    if (sz > 0)
      (void)rewind_push(g_rewind_raw_buf, (u32)sz);
  }
}

void draw_link_debug_overlay(void)
{
  AdhocLinkStatus st;
  AdhocLogSnapshot snap;
  int connected = adhoc_link_is_connected();
  char line[96];

  /* Always show a compact badge in gameplay when Ad-Hoc Link is ON (even if overlay is Off) */
  if (connected && !option_link_debug_overlay)
  {
    pixel_fill_rect(402, 2, 478, 16, COLOR_PIXEL_ACCENT);
    print_string("[LINK ON]", 408, 5, COLOR_PIXEL_FOCUS_FG, BG_NO_FILL);
    return;
  }

  if (!option_link_debug_overlay)
    return;

  adhoc_link_get_status(&st);
  adhoc_log_get_snapshot(&snap);

  pixel_fill_rect(0, 260, 480, 272, COLOR_PIXEL_GROUND);
  snprintf(line, sizeof(line),
           "LNK:%s %s RTT:%lums TX:%lu RX:%lu E:%lu MEM:%luK SCE:%08lX",
           adhoc_link_state_name(st.state),
           st.is_host ? "H" : "J",
           (unsigned long)st.rtt_ms,
           (unsigned long)st.tx_packets,
           (unsigned long)st.rx_packets,
           (unsigned long)snap.err_count,
           (unsigned long)(sceKernelTotalFreeMemSize() / 1024u),
           (unsigned long)snap.last_sce_code);
  print_string(line, 4, 262, COLOR_PIXEL_ACCENT, BG_NO_FILL);
}
static const u32 autosave_minutes_table[7] = { 0, 5, 10, 15, 20, 30, 60 };
static u32 autosave_frame_counter = 0;

static u32 clamp_autosave_index(u32 raw_val)
{
  if (raw_val == 0)
    return 0;
  if (raw_val >= 7)
    return 6;
  return raw_val;
}

static int get_autosave_filename(char *out, size_t out_size)
{
  const char *slash;
  const char *base_name;
  const char *dot;
  char stem[MAX_PATH];
  const char *dir;
  size_t len;
  int n;

  if (gamepak_filename[0] == '\0')
    return 0;

  slash = strrchr(gamepak_filename, '/');
  base_name = slash ? (slash + 1) : gamepak_filename;
  dot = strrchr(base_name, '.');
  len = (dot != NULL && dot > base_name) ? (size_t)(dot - base_name) : strlen(base_name);
  if (len == 0 || len >= sizeof(stem))
    return 0;

  memcpy(stem, base_name, len);
  stem[len] = '\0';

  dir = (dir_state[0] != '\0') ? dir_state : main_path;
  if (dir[0] != '\0' && dir[strlen(dir) - 1] == '/')
    n = snprintf(out, out_size, "%s%s_auto.svs", dir, stem);
  else
    n = snprintf(out, out_size, "%s/%s_auto.svs", dir, stem);

  return (n > 0 && (size_t)n < out_size);
}

void reset_autosave_timer(void)
{
  autosave_frame_counter = 0;
}

void autosave_tick(void)
{
  u32 idx = clamp_autosave_index(option_autosave_interval);
  u32 minutes;
  u32 target_frames;
  char auto_path[MAX_PATH];

  if (idx == 0 || gamepak_filename[0] == '\0')
    return;

  minutes = autosave_minutes_table[idx];
  if (minutes < 5)
    minutes = 5;

  target_frames = minutes * 60u * 60u;
  autosave_frame_counter++;
  if (autosave_frame_counter >= target_frames)
  {
    /* Reset before saving so failures never retry every frame */
    autosave_frame_counter = 0;
    if (get_autosave_filename(auto_path, sizeof(auto_path)))
    {
      save_state(auto_path, NULL);
    }
  }
}


void _flush_cache(void);

static int sort_function(const void *dest_str_ptr, const void *src_str_ptr);

static s32 save_game_config_file(void);

static void update_status_string(char *time_str, char *batt_str, u16 *color_batt);
static void update_status_string_gbk(char *time_str, char *batt_str, u16 *color_batt);
static void get_timestamp_string(char *buffer, u16 msg_id, ScePspDateTime *msg_time, int day_of_week);

static void get_savestate_info(char *filename, u16 *snapshot, char *timestamp);
static void get_savestate_filename(u32 slot, char *name_buffer);

static void get_snapshot_filename(char *name, const char *ext);
static void save_bmp(const char *path, u16 *screen_image);


void _flush_cache(void)
{
  sceKernelDcacheWritebackInvalidateAll();
  sceKernelIcacheInvalidateAll();
}


static int sort_function(const void *dest_str_ptr, const void *src_str_ptr)
{
  char *dest_str = *((char **)dest_str_ptr);
  char *src_str  = *((char **)src_str_ptr);

  if (src_str[0] == '.')
    return 1;

  if (dest_str[0] == '.')
    return -1;

  if ((isalpha((int)src_str[0]) != 0) || (isalpha((int)dest_str[0]) != 0))
    return strcasecmp(dest_str, src_str);

  return strcmp(dest_str, src_str);
}

static void draw_psp_key_icon(u16 x, u16 y, char kind)
{
  if (kind == 'O')
  {
    /* Rounded Circle keycap + unmistakable hollow round ring */
    pixel_fill_rect(x + 2, y,     x + 9,  y + 11, COLOR_PIXEL_ACCENT);
    pixel_fill_rect(x,     y + 2, x + 11, y + 9,  COLOR_PIXEL_ACCENT);
    pixel_fill_rect(x + 1, y + 1, x + 10, y + 10, COLOR_PIXEL_ACCENT);

    /* Outer dark border (rounded corners) */
    pixel_fill_rect(x + 2, y,     x + 9,  y,      COLOR_PIXEL_FOCUS_FG);
    pixel_fill_rect(x + 2, y + 11, x + 9, y + 11, COLOR_PIXEL_FOCUS_FG);
    pixel_fill_rect(x,     y + 2, x,      y + 9,  COLOR_PIXEL_FOCUS_FG);
    pixel_fill_rect(x + 11, y + 2, x + 11, y + 9, COLOR_PIXEL_FOCUS_FG);
    pixel_fill_rect(x + 1, y + 1, x + 1,  y + 1,  COLOR_PIXEL_FOCUS_FG);
    pixel_fill_rect(x + 10, y + 1, x + 10, y + 1, COLOR_PIXEL_FOCUS_FG);
    pixel_fill_rect(x + 1, y + 10, x + 1, y + 10, COLOR_PIXEL_FOCUS_FG);
    pixel_fill_rect(x + 10, y + 10, x + 10, y + 10, COLOR_PIXEL_FOCUS_FG);

    /* Inner hollow ring */
    pixel_fill_rect(x + 4, y + 2, x + 7, y + 2, COLOR_PIXEL_FOCUS_FG);
    pixel_fill_rect(x + 4, y + 9, x + 7, y + 9, COLOR_PIXEL_FOCUS_FG);
    pixel_fill_rect(x + 2, y + 4, x + 2, y + 7, COLOR_PIXEL_FOCUS_FG);
    pixel_fill_rect(x + 9, y + 4, x + 9, y + 7, COLOR_PIXEL_FOCUS_FG);
    pixel_fill_rect(x + 3, y + 3, x + 3, y + 3, COLOR_PIXEL_FOCUS_FG);
    pixel_fill_rect(x + 8, y + 3, x + 8, y + 3, COLOR_PIXEL_FOCUS_FG);
    pixel_fill_rect(x + 3, y + 8, x + 3, y + 8, COLOR_PIXEL_FOCUS_FG);
    pixel_fill_rect(x + 8, y + 8, x + 8, y + 8, COLOR_PIXEL_FOCUS_FG);
    return;
  }

  /* 12x12 sharp amber keycap with dark pixel glyph */
  pixel_fill_rect(x, y, x + 11, y + 11, COLOR_PIXEL_ACCENT);
  pixel_draw_rect(x, y, x + 11, y + 11, COLOR_PIXEL_FOCUS_FG);

  if (kind == 'X')
  {
    /* Cross (back / cancel) */
    u16 i;
    for (i = 0; i < 6; i++)
    {
      pixel_fill_rect(x + 3 + i, y + 3 + i, x + 3 + i, y + 3 + i, COLOR_PIXEL_FOCUS_FG);
      pixel_fill_rect(x + 8 - i, y + 3 + i, x + 8 - i, y + 3 + i, COLOR_PIXEL_FOCUS_FG);
    }
  }
  else if (kind == 'T')
  {
    /* Triangle (Folder) */
    pixel_fill_rect(x + 5, y + 3, x + 6, y + 3, COLOR_PIXEL_FOCUS_FG);
    pixel_fill_rect(x + 4, y + 4, x + 4, y + 5, COLOR_PIXEL_FOCUS_FG);
    pixel_fill_rect(x + 7, y + 4, x + 7, y + 5, COLOR_PIXEL_FOCUS_FG);
    pixel_fill_rect(x + 3, y + 6, x + 3, y + 8, COLOR_PIXEL_FOCUS_FG);
    pixel_fill_rect(x + 8, y + 6, x + 8, y + 8, COLOR_PIXEL_FOCUS_FG);
    pixel_fill_rect(x + 3, y + 8, x + 8, y + 8, COLOR_PIXEL_FOCUS_FG);
  }
  else if (kind == 'S')
  {
    /* Square (Options) — bold sharp 90-degree square */
    pixel_draw_rect(x + 2, y + 2, x + 9, y + 9, COLOR_PIXEL_FOCUS_FG);
    pixel_draw_rect(x + 3, y + 3, x + 8, y + 8, COLOR_PIXEL_FOCUS_FG);
  }
  else if (kind == 'D')
  {
    /* D-Pad Up / Down arrows (Navigate) */
    pixel_fill_rect(x + 5, y + 2, x + 6, y + 2, COLOR_PIXEL_FOCUS_FG);
    pixel_fill_rect(x + 4, y + 3, x + 7, y + 3, COLOR_PIXEL_FOCUS_FG);
    pixel_fill_rect(x + 3, y + 4, x + 8, y + 4, COLOR_PIXEL_FOCUS_FG);
    pixel_fill_rect(x + 3, y + 7, x + 8, y + 7, COLOR_PIXEL_FOCUS_FG);
    pixel_fill_rect(x + 4, y + 8, x + 7, y + 8, COLOR_PIXEL_FOCUS_FG);
    pixel_fill_rect(x + 5, y + 9, x + 6, y + 9, COLOR_PIXEL_FOCUS_FG);
  }
}

static void draw_pixel_topbar(const char *screen_title)
{
  u16 title_len = (u16)strlen(screen_title);
  s16 title_x = (s16)(PSP_SCREEN_WIDTH - (title_len * FONTWIDTH) - 10);
  if (title_x < 120)
    title_x = 120;

  pixel_fill_rect(0, 0, PSP_SCREEN_WIDTH - 1, PIXEL_TOPBAR_H - 1, COLOR_PIXEL_GROUND2);
  pixel_fill_rect(0, PIXEL_TOPBAR_H - 2, PSP_SCREEN_WIDTH - 1, PIXEL_TOPBAR_H - 1, COLOR_PIXEL_BORDER);
  print_string("ShadowGBA", 10, 6, COLOR_PIXEL_ACCENT, BG_NO_FILL);
  if (option_language == 2 || option_language == 3)
    print_string_gbk(screen_title, title_x, 6, COLOR_PIXEL_INK, BG_NO_FILL);
  else
    print_string(screen_title, title_x, 6, COLOR_PIXEL_INK, BG_NO_FILL);
}

static void draw_pixel_footer(int mode, const char *right_text)
{
  u16 x = 10;
  u16 y_icon = PIXEL_FOOTER_Y + 5;
  u16 y_text = PIXEL_FOOTER_Y + 6;

  pixel_fill_rect(0, PIXEL_FOOTER_Y, PSP_SCREEN_WIDTH - 1, PSP_SCREEN_HEIGHT - 1, COLOR_PIXEL_GROUND2);
  pixel_fill_rect(0, PIXEL_FOOTER_Y, PSP_SCREEN_WIDTH - 1, PIXEL_FOOTER_Y + 1, COLOR_PIXEL_BORDER);

  if (mode == FOOTER_MODE_LIBRARY)
  {
    draw_psp_key_icon(x, y_icon, 'O'); print_string(tr("Launch",  "Abrir"),  x + 16, y_text, COLOR_PIXEL_MUTED, BG_NO_FILL); x += 66;
    draw_psp_key_icon(x, y_icon, 'X'); print_string(tr("Back",    "Voltar"), x + 16, y_text, COLOR_PIXEL_MUTED, BG_NO_FILL); x += 54;
    draw_psp_key_icon(x, y_icon, 'T'); print_string(tr("Folder",  "Pasta"),  x + 16, y_text, COLOR_PIXEL_MUTED, BG_NO_FILL); x += 66;
    draw_psp_key_icon(x, y_icon, 'S'); print_string(tr("Options", "Opcoes"), x + 16, y_text, COLOR_PIXEL_MUTED, BG_NO_FILL);
  }
  else if (mode == FOOTER_MODE_EMPTY)
  {
    draw_psp_key_icon(x, y_icon, 'X'); print_string(tr("Back",    "Voltar"), x + 16, y_text, COLOR_PIXEL_MUTED, BG_NO_FILL); x += 54;
    draw_psp_key_icon(x, y_icon, 'S'); print_string(tr("Options", "Opcoes"), x + 16, y_text, COLOR_PIXEL_MUTED, BG_NO_FILL);
  }
  else if (mode == FOOTER_MODE_MENU)
  {
    draw_psp_key_icon(x, y_icon, 'O'); print_string(tr("Select", "Selec."), x + 16, y_text, COLOR_PIXEL_MUTED, BG_NO_FILL); x += 66;
    draw_psp_key_icon(x, y_icon, 'X'); print_string(tr("Close",  "Fechar"), x + 16, y_text, COLOR_PIXEL_MUTED, BG_NO_FILL); x += 64;
    draw_psp_key_icon(x, y_icon, 'D'); print_string(tr("Navigate", "Navegar"), x + 16, y_text, COLOR_PIXEL_MUTED, BG_NO_FILL);
  }
  else if (mode == FOOTER_MODE_SLOTS)
  {
    draw_psp_key_icon(x, y_icon, 'O'); print_string(tr("Confirm", "Conf."), x + 16, y_text, COLOR_PIXEL_MUTED, BG_NO_FILL); x += 72;
    draw_psp_key_icon(x, y_icon, 'X'); print_string(tr("Cancel",  "Canc."), x + 16, y_text, COLOR_PIXEL_MUTED, BG_NO_FILL); x += 66;
    draw_psp_key_icon(x, y_icon, 'D'); print_string(tr("Navigate", "Navegar"), x + 16, y_text, COLOR_PIXEL_MUTED, BG_NO_FILL);
  }
  else
  {
    draw_psp_key_icon(x, y_icon, 'O'); print_string(tr("Edit", "Editar"), x + 16, y_text, COLOR_PIXEL_MUTED, BG_NO_FILL); x += 60;
    draw_psp_key_icon(x, y_icon, 'X'); print_string(tr("Back", "Voltar"), x + 16, y_text, COLOR_PIXEL_MUTED, BG_NO_FILL); x += 62;
    draw_psp_key_icon(x, y_icon, 'D'); print_string(tr("Navigate", "Navegar"), x + 16, y_text, COLOR_PIXEL_MUTED, BG_NO_FILL);
  }

  if (right_text && right_text[0] != '\0')
  {
    u16 rlen = (u16)strlen(right_text);
    s16 rx = (s16)(PSP_SCREEN_WIDTH - (rlen * FONTWIDTH) - 10);
    if (rx > 0)
      print_string(right_text, rx, y_text, COLOR_PIXEL_MUTED, BG_NO_FILL);
  }
}

static void draw_entry_badge(u16 x, u16 y, int is_dir, int is_focused)
{
  u16 fg = is_focused ? COLOR_PIXEL_FOCUS_FG : COLOR_PIXEL_INK;
  pixel_draw_rect(x, y, x + PIXEL_BADGE_W - 1, y + 11, fg);
  print_string(is_dir ? "DIR" : "GBA", x + 4, y + 1, fg, BG_NO_FILL);
}

static void truncate_label(const char *src, char *dst, u32 max_chars)
{
  u32 len;
  if (max_chars < 4)
  {
    dst[0] = '\0';
    return;
  }
  len = (u32)strlen(src);
  if (len <= max_chars)
  {
    strcpy(dst, src);
    return;
  }
  memcpy(dst, src, max_chars - 3);
  dst[max_chars - 3] = '.';
  dst[max_chars - 2] = '.';
  dst[max_chars - 1] = '.';
  dst[max_chars] = '\0';
}

static u64  g_play_session_tick = 0;
static char g_play_session_rom[MAX_FILE];

void playtime_session_start(const char *rom_name)
{
  u64 tick = 0;
  if (!rom_name || rom_name[0] == '\0')
  {
    g_play_session_tick = 0;
    g_play_session_rom[0] = '\0';
    return;
  }
  strncpy(g_play_session_rom, rom_name, sizeof(g_play_session_rom) - 1);
  g_play_session_rom[sizeof(g_play_session_rom) - 1] = '\0';
  sceRtcGetCurrentTick(&tick);
  g_play_session_tick = tick;
}

void playtime_session_flush(void)
{
  u64 now = 0;
  u64 freq = 0;
  u64 start = g_play_session_tick;
  if (start == 0 || g_play_session_rom[0] == '\0')
    return;
  g_play_session_tick = 0;
  freq = sceRtcGetTickResolution();
  if (freq == 0)
    return;
  sceRtcGetCurrentTick(&now);
  if (now > start)
  {
    u64 delta = (now - start) / freq;
    if (delta > 0)
      (void)library_meta_add_playtime(g_play_session_rom, (unsigned int)(delta > 0xFFFFFFFFULL ? 0xFFFFFFFFULL : delta));
  }
}

static void show_menu_toast(const char *msg, u16 border_color)
{
  video_copy_front_to_back();
  pixel_fill_rect(120, 110, 360, 152, COLOR_PIXEL_GROUND2);
  pixel_draw_rect(120, 110, 360, 152, border_color);
  print_string(msg, 156, 126, COLOR_PIXEL_INK, BG_NO_FILL);
  flip_screen_cpu(1);
  sceKernelDelayThread(600000);
}

static void run_library_search_dialog(char *query, size_t max_len)
{
  static const char *keys = "ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789 ";
  int cursor = 0;
  char buf[LIB_META_QUERY_MAX + 1];
  int running = 1;
  size_t cap = (max_len > LIB_META_QUERY_MAX) ? LIB_META_QUERY_MAX : max_len;

  strncpy(buf, query, cap);
  buf[cap] = '\0';

  while (running)
  {
    int i;
    GUI_ACTION_TYPE act;
    pixel_fill_rect(76, 48, 404, 218, COLOR_PIXEL_GROUND2);
    pixel_draw_rect(76, 48, 404, 218, COLOR_PIXEL_ACCENT);
    pixel_draw_rect(77, 49, 403, 217, COLOR_PIXEL_ACCENT);
    print_string(tr("SEARCH GAMES", "BUSCAR JOGOS"), 92, 60, COLOR_PIXEL_ACCENT, BG_NO_FILL);

    pixel_fill_rect(92, 78, 388, 96, COLOR_PIXEL_GROUND);
    pixel_draw_rect(92, 78, 388, 96, COLOR_PIXEL_BORDER);
    print_string(buf[0] ? buf : "_", 98, 82, COLOR_PIXEL_INK, BG_NO_FILL);

    for (i = 0; i < 40; i++)
    {
      int col = i % 8;
      int row = i / 8;
      u16 bx = (u16)(94 + col * 36);
      u16 by = (u16)(106 + row * 19);
      const char *lbl;
      char single[2];
      int is_cur = (i == cursor);

      if (i < 36) { single[0] = keys[i]; single[1] = '\0'; lbl = single; }
      else if (i == 36) lbl = "SPC";
      else if (i == 37) lbl = "DEL";
      else if (i == 38) lbl = "CLR";
      else lbl = "OK";

      pixel_fill_rect(bx, by, bx + 32, by + 15, is_cur ? COLOR_PIXEL_ACCENT : COLOR_PIXEL_GROUND);
      pixel_draw_rect(bx, by, bx + 32, by + 15, is_cur ? COLOR_PIXEL_INK : COLOR_PIXEL_BORDER);
      print_string(lbl, bx + (strlen(lbl) == 1 ? 13 : 7), by + 3,
                   is_cur ? COLOR_PIXEL_FOCUS_FG : COLOR_PIXEL_INK, BG_NO_FILL);
    }

    print_string(tr("O: Type/OK   X: Cancel", "O: Digitar/OK  X: Canc."), 150, 204, COLOR_PIXEL_MUTED, BG_NO_FILL);
    flip_screen_cpu(1);

    act = get_gui_input();
    if (act == CURSOR_RIGHT) cursor = (cursor + 1) % 40;
    else if (act == CURSOR_LEFT) cursor = (cursor + 39) % 40;
    else if (act == CURSOR_DOWN) cursor = (cursor + 8) % 40;
    else if (act == CURSOR_UP) cursor = (cursor + 32) % 40;
    else if (act == CURSOR_EXIT) return;
    else if (act == CURSOR_SELECT)
    {
      size_t blen = strlen(buf);
      if (cursor < 37)
      {
        if (blen < cap)
        {
          buf[blen] = keys[cursor];
          buf[blen + 1] = '\0';
        }
      }
      else if (cursor == 37)
      {
        if (blen > 0) buf[blen - 1] = '\0';
      }
      else if (cursor == 38)
      {
        buf[0] = '\0';
      }
      else
      {
        strncpy(query, buf, cap);
        query[cap] = '\0';
        running = 0;
      }
    }
  }
}

static void collect_dir_facets(const char *current_dir_name, const char **wildcards,
                               char genres[][LIB_META_FACET_MAX], int *genre_count,
                               char years[][12], int *year_count)
{
  SceUID dir;
  SceIoDirent ent;
  int scanned = 0;

  *genre_count = 0;
  *year_count = 0;
  memset(&ent, 0, sizeof(ent));
  dir = sceIoDopen(current_dir_name);
  if (dir < 0)
    return;

  while (sceIoDread(dir, &ent) > 0 && scanned < 128)
  {
    const char *ext;
    int match = 0;
    int k;
    if (ent.d_name[0] == '.' || FIO_S_ISDIR(ent.d_stat.st_mode))
      continue;
    ext = strrchr(ent.d_name, '.');
    if (!ext)
      continue;
    for (k = 0; wildcards[k] != NULL; k++)
    {
      if (strcasecmp(ext, wildcards[k]) == 0) { match = 1; break; }
    }
    if (!match)
      continue;
    scanned++;
    {
      const RomMetadata *m = metadata_get_for_rom(current_dir_name, ent.d_name, 0);
      if (!m)
        continue;
      if (m->genre[0] != '\0' && *genre_count < 16)
      {
        int dup = 0;
        for (k = 0; k < *genre_count; k++)
          if (strcasecmp(genres[k], m->genre) == 0) { dup = 1; break; }
        if (!dup)
        {
          strncpy(genres[*genre_count], m->genre, LIB_META_FACET_MAX - 1);
          genres[*genre_count][LIB_META_FACET_MAX - 1] = '\0';
          (*genre_count)++;
        }
      }
      if (m->year[0] != '\0' && *year_count < 16)
      {
        int dup = 0;
        for (k = 0; k < *year_count; k++)
          if (strcmp(years[k], m->year) == 0) { dup = 1; break; }
        if (!dup)
        {
          strncpy(years[*year_count], m->year, 11);
          years[*year_count][11] = '\0';
          (*year_count)++;
        }
      }
    }
  }
  sceIoDclose(dir);
}

static int run_library_options_dialog(const char *current_dir_name, const char **wildcards,
                                      const char *focused_rom, int has_focused_rom)
{
  char genres[16][LIB_META_FACET_MAX];
  char years[16][12];
  int genre_count = 0;
  int year_count = 0;
  int g_idx = 0;
  int y_idx = 0;
  int sel = 0;
  int changed = 0;
  int running = 1;
  int k;

  collect_dir_facets(current_dir_name, wildcards, genres, &genre_count, years, &year_count);
  for (k = 0; k < genre_count; k++)
    if (g_lib_genre[0] && strcasecmp(g_lib_genre, genres[k]) == 0) g_idx = k + 1;
  for (k = 0; k < year_count; k++)
    if (g_lib_year[0] && strcmp(g_lib_year, years[k]) == 0) y_idx = k + 1;

  while (running)
  {
    char rows[7][48];
    int is_fav = (has_focused_rom && focused_rom && library_meta_is_favorite(focused_rom));
    GUI_ACTION_TYPE act;

    snprintf(rows[0], sizeof(rows[0]), tr("View: %s", "Visao: %s"),
             (option_language == LANG_PTBR) ? g_lib_view_names_pt[g_lib_view_mode] : g_lib_view_names[g_lib_view_mode]);
    snprintf(rows[1], sizeof(rows[1]), tr("Favorite: %s", "Favorito: %s"),
             !has_focused_rom ? tr("(select ROM)", "(selec. ROM)") : (is_fav ? tr("Remove [*]", "Remover [*]") : tr("Add [*]", "Add [*]")));
    snprintf(rows[2], sizeof(rows[2]), tr("Genre: %s", "Genero: %s"),
             g_idx == 0 ? tr("All", "Todos") : genres[g_idx - 1]);
    snprintf(rows[3], sizeof(rows[3]), tr("Year: %s", "Ano: %s"),
             y_idx == 0 ? tr("All", "Todos") : years[y_idx - 1]);
    snprintf(rows[4], sizeof(rows[4]), tr("Search: %s", "Buscar: %s"),
             g_lib_query[0] ? g_lib_query : tr("(none)", "(nenhum)"));
    snprintf(rows[5], sizeof(rows[5]), "%s", tr("Clear filters", "Limpar filtros"));
    snprintf(rows[6], sizeof(rows[6]), "%s", tr("Close", "Fechar"));

    pixel_fill_rect(96, 54, 384, 212, COLOR_PIXEL_GROUND2);
    pixel_draw_rect(96, 54, 384, 212, COLOR_PIXEL_ACCENT);
    pixel_draw_rect(97, 55, 383, 211, COLOR_PIXEL_ACCENT);
    print_string(tr("LIBRARY OPTIONS", "OPCOES DA BIBLIOTECA"), 112, 66, COLOR_PIXEL_ACCENT, BG_NO_FILL);

    for (k = 0; k < 7; k++)
    {
      u16 ry = (u16)(88 + k * 16);
      int foc = (k == sel);
      if (foc)
        pixel_fill_rect(104, ry - 1, 376, ry + 13, COLOR_PIXEL_ACCENT);
      print_string(rows[k], 114, ry + 1, foc ? COLOR_PIXEL_FOCUS_FG : COLOR_PIXEL_INK, BG_NO_FILL);
    }

    draw_pixel_footer(FOOTER_MODE_SETTING, "");
    flip_screen_cpu(1);

    act = get_gui_input();
    if (act == CURSOR_DOWN) sel = (sel + 1) % 7;
    else if (act == CURSOR_UP) sel = (sel + 6) % 7;
    else if (act == CURSOR_EXIT || act == CURSOR_BACK) running = 0;
    else if (act == CURSOR_RIGHT || act == CURSOR_LEFT || act == CURSOR_SELECT)
    {
      int dir = (act == CURSOR_LEFT) ? -1 : 1;
      if (sel == 0)
      {
        g_lib_view_mode = (g_lib_view_mode + 3 + dir) % 3;
        changed = 1;
      }
      else if (sel == 1 && act == CURSOR_SELECT && has_focused_rom && focused_rom)
      {
        (void)library_meta_toggle_favorite(focused_rom);
        changed = 1;
      }
      else if (sel == 2 && genre_count > 0)
      {
        int total_g = genre_count + 1;
        g_idx = (g_idx + total_g + dir) % total_g;
        if (g_idx == 0) g_lib_genre[0] = '\0';
        else snprintf(g_lib_genre, sizeof(g_lib_genre), "%s", genres[g_idx - 1]);
        changed = 1;
      }
      else if (sel == 3 && year_count > 0)
      {
        int total_y = year_count + 1;
        y_idx = (y_idx + total_y + dir) % total_y;
        if (y_idx == 0) g_lib_year[0] = '\0';
        else snprintf(g_lib_year, sizeof(g_lib_year), "%s", years[y_idx - 1]);
        changed = 1;
      }
      else if (sel == 4 && act == CURSOR_SELECT)
      {
        run_library_search_dialog(g_lib_query, LIB_META_QUERY_MAX);
        changed = 1;
      }
      else if (sel == 5 && act == CURSOR_SELECT)
      {
        g_lib_view_mode = LIB_VIEW_ALL;
        g_lib_query[0] = '\0';
        g_lib_genre[0] = '\0';
        g_lib_year[0] = '\0';
        g_idx = 0;
        y_idx = 0;
        changed = 1;
      }
      else if (sel == 6 && act == CURSOR_SELECT)
      {
        running = 0;
      }
    }
  }

  return changed;
}

s32 load_file(const char **wildcards, char *result, char *default_dir_name)
{
  char current_dir_name[MAX_PATH];
  char current_dir_short[81];
  u32  current_dir_length;

  SceUID current_dir;
  SceIoDirent current_file;

  u32 total_file_names_allocated;
  u32 total_dir_names_allocated;
  char **file_list;
  char **dir_list;
  char *ext_pos;

  #define FILE_LIST (0)
  #define DIR_LIST  (1)

  u32 column;
  u32 num[2];
  u32 selection[2];
  u32 scroll_value[2];
  u32 in_scroll[2];

  u32 current_file_number, current_dir_number;
  u16 current_line_color;

  u32 i;
  s32 return_value = 1;
  s32 repeat;

  GUI_ACTION_TYPE gui_action;

  char time_str[40];
  char batt_str[40];
  u16 color_batt_life = COLOR_BATT_NORMAL;
  u32 counter = 0;

  auto void filelist_term(void);
  auto void malloc_error(void);


  void filelist_term(void)
  {
    for (i = 0; i < num[FILE_LIST]; i++)
    {
      free(file_list[i]);
    }

    free(file_list);

    for (i = 0; i < num[DIR_LIST]; i++)
    {
      free(dir_list[i]);
    }

    free(dir_list);
  }

  void malloc_error(void)
  {
    clear_screen(COLOR32_BLACK);
    error_msg(MSG[MSG_ERR_MALLOC], CONFIRMATION_QUIT);
    quit();
  }

  #define CHECK_MEM_ALLOCATE(mem_block)                                       \
  {                                                                           \
    if (mem_block == NULL)                                                    \
      malloc_error();                                                         \
  }                                                                           \


  if (default_dir_name != NULL)
  {
    chdir(default_dir_name);
  }

  while (return_value == 1)
  {
    column = FILE_LIST;

    selection[FILE_LIST]    = 0;
    scroll_value[FILE_LIST] = 0;
    in_scroll[FILE_LIST]    = 0;

    selection[DIR_LIST]     = 0;
    scroll_value[DIR_LIST]  = 0;
    in_scroll[DIR_LIST]     = 0;

    memset(&current_file, 0, sizeof(current_file));

    total_file_names_allocated = 32;
    total_dir_names_allocated  = 32;

    file_list = (char **)safe_malloc(sizeof(char *) * total_file_names_allocated);
    dir_list  = (char **)safe_malloc(sizeof(char *) * total_dir_names_allocated);

    memset(file_list, 0, sizeof(char *) * total_file_names_allocated);
    memset(dir_list,  0, sizeof(char *) * total_dir_names_allocated);

    num[FILE_LIST] = 0;
    num[DIR_LIST]  = 0;

    getcwd(current_dir_name, MAX_PATH);
    strcat(current_dir_name, "/");

    if (strlen(strstr(current_dir_name, ":/")) != 2)
    {
      dir_list[num[DIR_LIST]] = (char *)safe_malloc(strlen("..") + 1);

      sprintf(dir_list[num[DIR_LIST]], "%s", "..");
      num[DIR_LIST]++;
    }

    scePowerLock(0);
    current_dir = sceIoDopen(current_dir_name);

    while (sceIoDread(current_dir, &current_file) > 0)
    {
      if (current_file.d_name[0] == '.')
        continue;

      if (FIO_S_ISDIR(current_file.d_stat.st_mode) != 0)
      {
        dir_list[num[DIR_LIST]] = (char *)safe_malloc(strlen(current_file.d_name) + 1);

        sprintf(dir_list[num[DIR_LIST]], "%s", current_file.d_name);
        num[DIR_LIST]++;
      }
      else
      {
        if ((ext_pos = strrchr(current_file.d_name, '.')) != NULL)
        {
          for (i = 0; wildcards[i] != NULL; i++)
          {
            if (strcasecmp(ext_pos, wildcards[i]) == 0)
            {
              const char *rom_genre = NULL;
              const char *rom_year = NULL;
              if (g_lib_genre[0] != '\0' || g_lib_year[0] != '\0')
              {
                const RomMetadata *rm = metadata_get_for_rom(current_dir_name, current_file.d_name, 0);
                if (rm)
                {
                  rom_genre = rm->genre;
                  rom_year = rm->year;
                }
              }
              if (library_meta_matches_filter(current_file.d_name, g_lib_view_mode,
                                              g_lib_query, g_lib_genre, g_lib_year,
                                              rom_genre, rom_year))
              {
                file_list[num[FILE_LIST]] = (char *)safe_malloc(strlen(current_file.d_name) + 1);
                sprintf(file_list[num[FILE_LIST]], "%s", current_file.d_name);
                num[FILE_LIST]++;
              }
              break;
            }
          }
        }
      }

      if (num[FILE_LIST] == total_file_names_allocated)
      {
        file_list = (char **)realloc(file_list, sizeof(char *) * (total_file_names_allocated << 1));
        CHECK_MEM_ALLOCATE(file_list);
        memset(file_list + total_file_names_allocated, 0, sizeof(char *) * total_file_names_allocated);

        total_file_names_allocated <<= 1;
      }

      if (num[DIR_LIST] == total_dir_names_allocated)
      {
        dir_list = (char **)realloc(dir_list, sizeof(char *) * (total_dir_names_allocated << 1));
        CHECK_MEM_ALLOCATE(dir_list);
        memset(dir_list + total_dir_names_allocated, 0, sizeof(char *) * total_dir_names_allocated);

        total_dir_names_allocated <<= 1;
      }

    } /* end of while */

    sceIoDclose(current_dir);
    scePowerUnlock(0);

    if (g_lib_view_mode == LIB_VIEW_RECENT && num[FILE_LIST] > 1)
      qsort((void *)file_list, num[FILE_LIST], sizeof(char *), sort_recent_function);
    else
      qsort((void *)file_list, num[FILE_LIST], sizeof(char *), sort_function);
    qsort((void *)dir_list,  num[DIR_LIST],  sizeof(char *), sort_function);


    current_dir_length = strlen(current_dir_name);

    if (current_dir_length > DIR_NAME_LENGTH)
    {
      memcpy(current_dir_short, "...", 3);
      memcpy(current_dir_short + 3, current_dir_name + (current_dir_length - (DIR_NAME_LENGTH - 3)), DIR_NAME_LENGTH - 3);
      current_dir_short[DIR_NAME_LENGTH] = 0;
    }
    else
    {
      memcpy(current_dir_short, current_dir_name, current_dir_length + 1);
    }


    repeat = 1;

    if (num[FILE_LIST] == 0)
    {
      column = DIR_LIST;
    }

    while (repeat)
    {
      u32 total_items = num[FILE_LIST] + num[DIR_LIST];
      int filter_active = (g_lib_view_mode != LIB_VIEW_ALL || g_lib_query[0] != '\0' ||
                           g_lib_genre[0] != '\0' || g_lib_year[0] != '\0');
      char topbar_title[40];
      char items_str[24];
      char name_buf[48];
      char dir_buf[40];
      u32 visible_rows = 13;
      u32 row_h = 16;
      u32 list_y0 = 32;
      u32 drawn = 0;

      if (g_lib_view_mode == LIB_VIEW_FAVORITES)
        snprintf(topbar_title, sizeof(topbar_title), "%s", tr("Library [FAV]", "Biblioteca [FAV]"));
      else if (g_lib_view_mode == LIB_VIEW_RECENT)
        snprintf(topbar_title, sizeof(topbar_title), "%s", tr("Library [REC]", "Biblioteca [REC]"));
      else if (filter_active)
        snprintf(topbar_title, sizeof(topbar_title), "%s", tr("Library [FLT]", "Biblioteca [FLT]"));
      else
        snprintf(topbar_title, sizeof(topbar_title), "%s", tr("Game Library", "Biblioteca"));

      pixel_fill_rect(0, 0, PSP_SCREEN_WIDTH - 1, PSP_SCREEN_HEIGHT - 1, COLOR_PIXEL_GROUND);
      draw_pixel_topbar(topbar_title);

      if ((counter % 30) == 0)
      {
        if (option_language == 0)
          update_status_string(time_str, batt_str, &color_batt_life);
        else
          update_status_string_gbk(time_str, batt_str, &color_batt_life);
      }
      counter++;

      /* Left column background + divider */
      pixel_fill_rect(0, PIXEL_TOPBAR_H, PIXEL_LIST_W - 1, PIXEL_FOOTER_Y - 1, COLOR_PIXEL_GROUND2);
      pixel_fill_rect(PIXEL_LIST_W, PIXEL_TOPBAR_H, PIXEL_LIST_W + 1, PIXEL_FOOTER_Y - 1, COLOR_PIXEL_BORDER);

      sprintf(items_str, tr("%lu items", "%lu itens"), (unsigned long)total_items);

      if (num[FILE_LIST] == 0 && (total_items == 0 || filter_active))
      {
        if (filter_active)
        {
          print_string(tr("NO MATCHES", "SEM RESULTADOS"), 74, 96, COLOR_PIXEL_ACCENT, BG_NO_FILL);
          print_string(tr("Use [] Options to clear", "Use [] Opcoes p/ limpar"), 38, 122, COLOR_PIXEL_MUTED, BG_NO_FILL);
          print_string(tr("or SELECT to switch view.", "ou SELECT p/ mudar visao."), 32, 138, COLOR_PIXEL_MUTED, BG_NO_FILL);
        }
        else
        {
          print_string(tr("NO GAMES FOUND", "NENHUM JOGO"), 56, 104, COLOR_PIXEL_MUTED, BG_NO_FILL);
          print_string(tr("Place .gba files in", "Coloque .gba em"), 42, 132, COLOR_PIXEL_MUTED, BG_NO_FILL);
          print_string("/roms/gba", 76, 146, COLOR_PIXEL_INK, BG_NO_FILL);
        }

        pixel_draw_rect(264, 72, 434, 198, COLOR_PIXEL_BORDER);
        print_string(tr("Selected game details", "Detalhes do jogo"), 282, 104, COLOR_PIXEL_MUTED, BG_NO_FILL);
        print_string(tr("appear here.", "aparecem aqui."), 312, 118, COLOR_PIXEL_MUTED, BG_NO_FILL);
        print_string(tr("Cover art placeholder", "Capa padrao exibida"), 282, 148, COLOR_PIXEL_MUTED, BG_NO_FILL);
        print_string(tr("is shown when missing.", "quando estiver ausente."), 278, 162, COLOR_PIXEL_MUTED, BG_NO_FILL);

        draw_pixel_footer(FOOTER_MODE_EMPTY, filter_active ? tr("0 match", "0 itens") : tr("0 items", "0 itens"));
      }
      else
      {
        /* Render active column entries first so focus is always visible */
        u32 start_idx = scroll_value[column];
        for (i = 0; i < visible_rows; i++)
        {
          u32 idx = start_idx + i;
          u32 row_y = list_y0 + (drawn * row_h);
          int is_dir = (column == DIR_LIST);
          u32 count = is_dir ? num[DIR_LIST] : num[FILE_LIST];

          if (idx < count)
          {
            const char *raw_name = is_dir ? dir_list[idx] : file_list[idx];
            int is_focused = (idx == selection[column]);
            u16 text_fg = is_focused ? COLOR_PIXEL_FOCUS_FG : COLOR_PIXEL_INK;

            if (is_focused)
            {
              pixel_fill_rect(0, row_y, PIXEL_LIST_W - 1, row_y + row_h - 1, COLOR_PIXEL_ACCENT);
              pixel_fill_rect(0, row_y, 2, row_y + row_h - 1, COLOR_PIXEL_INK);
            }
            draw_entry_badge(8, row_y + 2, is_dir, is_focused);
            truncate_label(raw_name, name_buf, (!is_dir && library_meta_is_favorite(raw_name)) ? 25 : 27);
            print_string(name_buf, 8 + PIXEL_BADGE_W + PIXEL_BADGE_GAP, row_y + 3, text_fg, BG_NO_FILL);
            if (!is_dir && library_meta_is_favorite(raw_name))
              pixel_fill_rect(PIXEL_LIST_W - 10, row_y + 6, PIXEL_LIST_W - 6, row_y + 10,
                              is_focused ? COLOR_PIXEL_FOCUS_FG : COLOR_PIXEL_ACCENT);
            drawn++;
          }
        }

        /* Fill remaining visible rows with preview of the other column */
        if (drawn < visible_rows)
        {
          int other_col = (column == FILE_LIST) ? DIR_LIST : FILE_LIST;
          u32 other_count = num[other_col];
          int other_is_dir = (other_col == DIR_LIST);
          for (i = 0; i < other_count && drawn < visible_rows; i++)
          {
            const char *raw_name = other_is_dir ? dir_list[i] : file_list[i];
            u32 row_y = list_y0 + (drawn * row_h);
            draw_entry_badge(8, row_y + 2, other_is_dir, 0);
            truncate_label(raw_name, name_buf, 27);
            print_string(name_buf, 8 + PIXEL_BADGE_W + PIXEL_BADGE_GAP, row_y + 3, COLOR_PIXEL_MUTED, BG_NO_FILL);
            drawn++;
          }
        }

        /* Right detail panel: game cover (or NO_COVER.PNG fallback) + focused metadata */
        {
          int is_dir = (column == DIR_LIST);
          const char *sel_name = is_dir ? dir_list[selection[DIR_LIST]] : file_list[selection[FILE_LIST]];
          const RomMetadata *meta = metadata_get_for_rom(current_dir_name, sel_name, is_dir);
          draw_selected_cover(current_dir_name, sel_name, is_dir, PIXEL_DETAIL_X + 14, 38);
          if (!is_dir)
          {
            unsigned int pt_secs = library_meta_get_playtime(sel_name);
            if (pt_secs > 0u)
            {
              char pt_buf[24];
              library_meta_format_playtime(pt_secs, pt_buf, (unsigned int)sizeof(pt_buf));
              print_string(tr("Played:", "Jogado:"), PIXEL_DETAIL_X + 148, 48, COLOR_PIXEL_MUTED, BG_NO_FILL);
              print_string(pt_buf, PIXEL_DETAIL_X + 148, 62, COLOR_PIXEL_ACCENT, BG_NO_FILL);
            }
          }
          truncate_label((meta && meta->title[0] != '\0') ? meta->title : sel_name, name_buf, 34);
          print_string(name_buf, PIXEL_DETAIL_X + 14, 134, COLOR_PIXEL_ACCENT, BG_NO_FILL);

          if (meta)
          {
            char line_buf[64];
            char wrap[META_WRAP_MAX_LINES][44];
            int wlines = 0;
            int wi;

            if (meta->year[0] != '\0' && meta->developer[0] != '\0')
              snprintf(line_buf, sizeof(line_buf), "%s - %s", meta->year, meta->developer);
            else if (meta->year[0] != '\0')
              snprintf(line_buf, sizeof(line_buf), "%s", meta->year);
            else if (meta->developer[0] != '\0')
              snprintf(line_buf, sizeof(line_buf), "%s", meta->developer);
            else
              snprintf(line_buf, sizeof(line_buf), "%s", tr("Type: GBA ROM", "Tipo: ROM GBA"));
            truncate_label(line_buf, dir_buf, 38);
            print_string(dir_buf, PIXEL_DETAIL_X + 14, 150, COLOR_PIXEL_INK, BG_NO_FILL);

            if (meta->genre[0] != '\0')
              snprintf(line_buf, sizeof(line_buf), tr("Genre: %s", "Genero: %s"), meta->genre);
            else
              line_buf[0] = '\0';
            if (line_buf[0] != '\0')
            {
              truncate_label(line_buf, dir_buf, 38);
              print_string(dir_buf, PIXEL_DETAIL_X + 14, 162, COLOR_PIXEL_MUTED, BG_NO_FILL);
            }

            if (meta->players[0] != '\0' && meta->rating[0] != '\0')
              snprintf(line_buf, sizeof(line_buf), tr("Players: %s  Score: %s", "Jogadores: %s Nota: %s"), meta->players, meta->rating);
            else if (meta->players[0] != '\0')
              snprintf(line_buf, sizeof(line_buf), tr("Players: %s", "Jogadores: %s"), meta->players);
            else if (meta->rating[0] != '\0')
              snprintf(line_buf, sizeof(line_buf), tr("Score: %s", "Nota: %s"), meta->rating);
            else
              line_buf[0] = '\0';
            if (line_buf[0] != '\0')
            {
              truncate_label(line_buf, dir_buf, 38);
              print_string(dir_buf, PIXEL_DETAIL_X + 14, 174, COLOR_PIXEL_INK, BG_NO_FILL);
            }

            if (meta->description[0] != '\0')
            {
              wlines = metadata_wrap_lines(meta->description, META_WRAP_COLS, META_WRAP_MAX_LINES, wrap);
              for (wi = 0; wi < wlines; wi++)
                print_string(wrap[wi], PIXEL_DETAIL_X + 14, (u16)(188 + wi * 12), COLOR_PIXEL_MUTED, BG_NO_FILL);
            }
          }
          else
          {
            print_string(is_dir ? tr("Type: Folder", "Tipo: Pasta") : tr("Type: GBA ROM", "Tipo: ROM GBA"), PIXEL_DETAIL_X + 14, 152, COLOR_PIXEL_INK, BG_NO_FILL);
            truncate_label(current_dir_short, dir_buf, 28);
            print_string(tr("Dir:", "Pasta:"), PIXEL_DETAIL_X + 14, 166, COLOR_PIXEL_MUTED, BG_NO_FILL);
            print_string(dir_buf, (u16)(PIXEL_DETAIL_X + (option_language == LANG_PTBR ? 54 : 42)), 166, COLOR_PIXEL_INK, BG_NO_FILL);
            print_string(is_dir ? tr("O: Open folder", "O: Abrir pasta") : tr("O: Launch game", "O: Abrir jogo"), PIXEL_DETAIL_X + 14, 184, COLOR_PIXEL_MUTED, BG_NO_FILL);
            print_string(tr("L/R: Switch ROM/DIR", "L/R: Trocar ROM/Pasta"), PIXEL_DETAIL_X + 14, 198, COLOR_PIXEL_MUTED, BG_NO_FILL);
          }
        }

        /* Subtle status readout at bottom of right panel */
        if (option_language == 0)
        {
          print_string(time_str, PIXEL_DETAIL_X + 14, 228, COLOR_PIXEL_MUTED, BG_NO_FILL);
          print_string(batt_str, PIXEL_DETAIL_X + 150, 228, color_batt_life, BG_NO_FILL);
        }
        else
        {
          print_string_gbk(time_str, PIXEL_DETAIL_X + 14, 228, COLOR_PIXEL_MUTED, BG_NO_FILL);
          print_string_gbk(batt_str, PIXEL_DETAIL_X + 150, 228, color_batt_life, BG_NO_FILL);
        }

        draw_pixel_footer(FOOTER_MODE_LIBRARY, items_str);
      }

      __draw_volume_status(1);
      flip_screen_cpu(1);


      gui_action = get_gui_input();

      switch (gui_action)
      {
        case CURSOR_DOWN:
          if (selection[column] < (num[column] - 1))
          {
            selection[column]++;

            if (in_scroll[column] == (FILE_LIST_ROWS - 1))
              scroll_value[column]++;
            else
              in_scroll[column]++;
          }
          break;

        case CURSOR_RTRIGGER:
          if (num[column] > PAGE_SCROLL_NUM)
          {
            if (selection[column] < (num[column] - PAGE_SCROLL_NUM))
            {
              selection[column] += PAGE_SCROLL_NUM;

              if (in_scroll[column] >= (FILE_LIST_ROWS - PAGE_SCROLL_NUM))
              {
                scroll_value[column] += PAGE_SCROLL_NUM;

                if (scroll_value[column] > (num[column] - FILE_LIST_ROWS))
                {
                  scroll_value[column] = num[column] - FILE_LIST_ROWS;
                  in_scroll[column] = selection[column] - scroll_value[column];
                }
              }
              else
              {
                in_scroll[column] += PAGE_SCROLL_NUM;
              }
            }
            else
            {
              selection[column] = num[column] - 1;
              in_scroll[column] += PAGE_SCROLL_NUM;

              if (in_scroll[column] >= (FILE_LIST_ROWS - 1))
              {
                if (num[column] > (FILE_LIST_ROWS - 1))
                {
                  in_scroll[column] = FILE_LIST_ROWS - 1;
                  scroll_value[column] = num[column] - FILE_LIST_ROWS;
                }
                else
                {
                  in_scroll[column] = num[column] - 1;
                }
              }
            }
          }
          else
          {
            selection[column] = num[column] - 1;
            in_scroll[column] = num[column] - 1;
          }
          break;

        case CURSOR_UP:
          if (selection[column] != 0)
          {
            selection[column]--;

            if (in_scroll[column] == 0)
              scroll_value[column]--;
            else
              in_scroll[column]--;
          }
          break;

        case CURSOR_LTRIGGER:
          if (selection[column] >= PAGE_SCROLL_NUM)
          {
            selection[column] -= PAGE_SCROLL_NUM;

            if (in_scroll[column] < PAGE_SCROLL_NUM)
            {
              if (scroll_value[column] >= PAGE_SCROLL_NUM)
              {
                scroll_value[column] -= PAGE_SCROLL_NUM;
              }
              else
              {
                scroll_value[column] = 0;
                in_scroll[column] = selection[column];
              }
            }
            else
            {
              in_scroll[column] -= PAGE_SCROLL_NUM;
            }
          }
          else
          {
            selection[column] = 0;
            in_scroll[column] = 0;
            scroll_value[column] = 0;
          }
          break;

        case CURSOR_RIGHT:
          if (column == FILE_LIST)
          {
            if (num[DIR_LIST] != 0)
              column = DIR_LIST;
          }
          break;

        case CURSOR_LEFT:
          if (column == DIR_LIST)
          {
            if (num[FILE_LIST] != 0)
              column = FILE_LIST;
          }
          break;

        case CURSOR_SELECT:
          if (column == DIR_LIST)
          {
            repeat = 0;
            chdir(dir_list[selection[DIR_LIST]]);
          }
          else
          {
            if (num[FILE_LIST] != 0)
            {
              repeat = 0;
              return_value = 0;
              strcpy(result, file_list[selection[FILE_LIST]]);
            }
          }
          break;

        case CURSOR_BACK:
        {
          const char *foc_rom = (column == FILE_LIST && num[FILE_LIST] > 0)
                                  ? file_list[selection[FILE_LIST]]
                                  : NULL;
          if (run_library_options_dialog(current_dir_name, wildcards, foc_rom, foc_rom != NULL))
            repeat = 0;
          break;
        }

        case CURSOR_FOLDER:
          if (column == FILE_LIST && num[DIR_LIST] > 0)
            column = DIR_LIST;
          else if (column == DIR_LIST && num[FILE_LIST] > 0)
            column = FILE_LIST;
          break;

        case CURSOR_EXIT:
          return_value = -1;
          repeat = 0;
          break;

        case CURSOR_DEFAULT:
          g_lib_view_mode = (g_lib_view_mode + 1) % 3;
          repeat = 0;
          break;

        case CURSOR_NONE:
          break;
      }

    } /* end while (repeat) */

    filelist_term();

  } /* end while (return_value == 1) */

  return return_value;
}


static void get_savestate_info_path(const char *savestate_path, u16 *snapshot, char *timestamp)
{
  SceUID savestate_file;

  scePowerLock(0);

  FILE_OPEN(savestate_file, savestate_path, READ);

  if (FILE_CHECK_VALID(savestate_file))
  {
    u64 savestate_tick_utc;
    u64 savestate_tick_local;

    ScePspDateTime savestate_time = { 0 };

    if (snapshot != NULL)
      FILE_READ(savestate_file, snapshot, GBA_SCREEN_SIZE);
    else
      FILE_SEEK(savestate_file, GBA_SCREEN_SIZE, SEEK_SET);

    FILE_READ_VARIABLE(savestate_file, savestate_tick_utc);

    FILE_CLOSE(savestate_file);

    sceRtcConvertUtcToLocalTime(&savestate_tick_utc, &savestate_tick_local);
    sceRtcSetTick(&savestate_time, &savestate_tick_local);
    int day_of_week = sceRtcGetDayOfWeek(savestate_time.year, savestate_time.month, savestate_time.day);

    get_timestamp_string(timestamp, MSG_STATE_MENU_DATE_FMT_0, &savestate_time, day_of_week);
  }
  else
  {
    if (snapshot != NULL)
    {
      memset(snapshot, 0, GBA_SCREEN_SIZE);
		if (option_language == 0)
			print_string_ext(MSG[MSG_STATE_MENU_STATE_NONE], X_POS_CENTER, 74, COLOR15_WHITE, BG_NO_FILL, snapshot, GBA_SCREEN_WIDTH);
		else
			print_string_ext_gbk(MSG[MSG_STATE_MENU_STATE_NONE], X_POS_CENTER, 74, COLOR15_WHITE, BG_NO_FILL, snapshot, GBA_SCREEN_WIDTH);
    }

    {
      int eff_fmt = (option_language == LANG_PTBR) ? 2 : date_format;
      sprintf(timestamp, "%s", MSG[(eff_fmt == 0) ? MSG_STATE_MENU_DATE_NONE_0 : MSG_STATE_MENU_DATE_NONE_1]);
    }
  }

  scePowerUnlock(0);
}

static void get_savestate_info(char *filename, u16 *snapshot, char *timestamp)
{
  char savestate_path[MAX_PATH];
  sprintf(savestate_path, "%s%s", dir_state, filename);
  get_savestate_info_path(savestate_path, snapshot, timestamp);
}

static void get_savestate_filename(u32 slot, char *name_buffer)
{
  char savestate_ext[16];

  sprintf(savestate_ext, "_%d.svs", (int)slot);
  change_ext(gamepak_filename, name_buffer, savestate_ext);
}


void action_loadstate(void)
{
  char savestate_filename[MAX_FILE];

  get_savestate_filename(savestate_slot, savestate_filename);
  load_state(savestate_filename);
}

void action_savestate(void)
{
  char savestate_filename[MAX_FILE];
  u16 *current_screen;

  current_screen = copy_screen();

  get_savestate_filename(savestate_slot, savestate_filename);
  save_state(savestate_filename, current_screen);

  free(current_screen);
}


u32 menu(void)
{
	int id_language;
  u32 i;

  u32 repeat = 1;
  u32 return_value = 0;

  u32 first_load = 0;

  GUI_ACTION_TYPE gui_action;
  SceCtrlData ctrl_data;

  char game_title[MAX_FILE];
  //char backup_id[16];
  u16 *screen_image_ptr = NULL;
  u16 *current_screen   = NULL;
  u16 *savestate_screen = NULL;

  u32 savestate_action = 0;
  char savestate_timestamps[10][40];
  u32 last_preview_mode = 0;
  u32 last_preview_slot = 0xFFFFFFFFu;
  int menu_scroll = 0;
  char preview_caption[64] = "";

  char time_str[40];
  char batt_str[40];
  u16 color_batt_life = COLOR_BATT_NORMAL;
  u32 counter = 0;

  char filename_buffer[MAX_PATH];

  char line_buffer[80];

  char cheat_format_str[MAX_CHEATS][128];// expanded for CHEAT_NAME_LENGTH=64

  MenuType *current_menu;
  MenuOptionType *current_option;
  MenuOptionType *display_option;

  u32 menu_init_flag = 0;

  u32 current_option_num = 0;
  u32 menu_main_option_num = 0;

  const char *yes_no_options[] =
  {
    MSG[MSG_NO],
    MSG[MSG_YES]
  };

  const char *enable_disable_options[] =
  {
    MSG[MSG_DISABLED],
    MSG[MSG_ENABLED]
  };

  const char *on_off_options[] =
  {
    MSG[MSG_OFF],
    MSG[MSG_ON]
  };

  const char *scale_options[] =
  {
    MSG[MSG_SCN_SCALED_NONE],
    MSG[MSG_SCN_SCALED_X15_GU],
    MSG[MSG_SCN_SCALED_X15_SW],
    MSG[MSG_SCN_SCALED_USER],
    "Fit GU",
    "16:9 GU"
  };

  const char *frameskip_options[] =
  {
    MSG[MSG_AUTO],
    MSG[MSG_MANUAL],
    MSG[MSG_OFF]
  };

  const char *stack_optimize_options[] =
  {
    MSG[MSG_OFF],
    MSG[MSG_AUTO]
  };

  const char *update_backup_options[] =
  {
    MSG[MSG_EXITONLY],
    MSG[MSG_AUTO]
  };

  const char *turbo_speed_options[] =
  {
    "Max",
    "1.5x",
    "2x",
    "3x"
  };

  const char *bios_mode_options[] =
  {
    "Auto",
    tr("External", "Externa"),
    "HLE"
  };

  const char *rewind_options[] =
  {
    tr("Off", "Desl."),
    "1s",
    "2s"
  };

  const char *link_log_options[] =
  {
    tr("Off", "Desl."),
    "Info",
    tr("Verbose", "Detalhado")
  };

  const char *lcd_filter_disp[LCD_FILTER_MODE_COUNT] =
  {
    tr("Off", "Desl."),
    tr("LCD Grid", "Grade LCD"),
    tr("GBA Color", "Cor GBA"),
    tr("LCD+Color", "LCD+Cor"),
    "Scanlines",
    "Scan+Cor"
  };
  if (option_language != LANG_PTBR)
    lcd_filter_disp[5] = "Scan+Color";

  const char *autosave_disp[7] =
  {
    tr("Off", "Desl."), "5 min", "10 min", "15 min", "20 min", "30 min", "60 min"
  };

  const char *save_type_disp[7] =
  {
    "Auto", "SRAM", "EEPROM 512B", "EEPROM 8K", "Flash 64K", "Flash 128K", tr("None", "Nenhum")
  };

  const char *link_room_options[] =
  {
    "SHADOW01",
    "SHADOW02",
    "SHADOW03",
    "SHADOW04"
  };

  static u32 option_link_room_idx = 0;

  const char *language_option[] =
  {
    MSG[MSG_LANG_JAPANESE],
    MSG[MSG_LANG_ENGLISH],
    MSG[MSG_LANG_CHS],
    MSG[MSG_LANG_CHT],
    MSG[MSG_LANG_PTBR]
  };

  const char *sound_volume_options[] =
  {
    "0%", "10%", "20%", "30%", "40%", "50%", "60%", "70%", "80%", "90%", "100%"
  };

  const char *clock_speed_options[] =
  {
    "222MHz", "266MHz", "300MHz", "333MHz"
  };

  const char *image_format_options[] =
  {
    "PNG", "BMP"
  };

  const char *gamepad_config_buttons[] =
  {
    MSG[MSG_PAD_MENU_CFG_0],
    MSG[MSG_PAD_MENU_CFG_1],
    MSG[MSG_PAD_MENU_CFG_2],
    MSG[MSG_PAD_MENU_CFG_3],
    MSG[MSG_PAD_MENU_CFG_4],
    MSG[MSG_PAD_MENU_CFG_5],
    MSG[MSG_PAD_MENU_CFG_6],
    MSG[MSG_PAD_MENU_CFG_7],
    MSG[MSG_PAD_MENU_CFG_8],
    MSG[MSG_PAD_MENU_CFG_9],
    MSG[MSG_PAD_MENU_CFG_10],
    MSG[MSG_PAD_MENU_CFG_11],
    MSG[MSG_PAD_MENU_CFG_12],
    MSG[MSG_PAD_MENU_CFG_13],
    MSG[MSG_PAD_MENU_CFG_14],
    MSG[MSG_PAD_MENU_CFG_15],
    MSG[MSG_PAD_MENU_CFG_16],
    MSG[MSG_PAD_MENU_CFG_17],
    MSG[MSG_PAD_MENU_CFG_18],
    MSG[MSG_PAD_MENU_CFG_19]
  };

  auto void choose_menu(MenuType *new_menu);

  auto void menu_init(void);
  auto void menu_term(void);
  auto void menu_exit(void);
  auto void menu_quit(void);
  auto void menu_reset(void);
  auto void menu_suspend(void);

  auto void menu_screen_capture(void);

  auto void menu_change_state(void);
  auto void menu_select_savestate(void);
  auto void menu_save_state(void);
  auto void menu_load_state(void);
  auto void menu_load_autosave(void);
  auto void menu_autosave_changed(void);
  auto void menu_rewind_changed(void);
  auto void menu_rewind_step(void);
  auto void menu_solar_changed(void);
  auto void menu_load_state_file(void);

  auto void menu_link_host(void);
  auto void menu_link_join(void);
  auto void menu_link_disconnect(void);
  auto void menu_link_room_changed(void);
  auto void menu_link_log_changed(void);
  auto void menu_link_clear_log(void);
  auto void submenu_link(void);
  auto void menu_sound_volume_changed(void);
  auto void menu_turbo_skip_changed(void);
  auto void submenu_speed(void);

  auto void menu_default(void);
  auto void menu_load_cheat_file(void);
  auto void submenu_cheats_misc(void);

  auto void menu_load_file(void);

  auto void submenu_emulator(void);
  auto void submenu_gamepad(void);
  auto void submenu_analog(void);
  auto void submenu_savestate(void);
  auto void submenu_main(void);
  auto void reload_cheats_page(void);

  auto void draw_analog_pad_range(void);
  auto void load_savestate_timestamps(void);

  auto void gamepak_file_none(void);
  auto void gamepak_file_reopen(void);

  void menu_init(void)
  {
    menu_init_flag = 1;
  }

  void menu_term(void)
  {
    screen_image_ptr = NULL;

    if (savestate_screen != NULL)
    {
      free(savestate_screen);
      savestate_screen = NULL;
    }

    if (current_screen != NULL)
    {
      free(current_screen);
      current_screen = NULL;
    }
  }

  void menu_exit(void)
  {
    if (!first_load)
      repeat = 0;
  }

  void menu_quit(void)
  {
    playtime_session_flush();
    menu_term();
    quit();
  }

  void menu_suspend(void)
  {
    playtime_session_flush();
    save_game_config_file();

    if (!first_load)
      update_backup_immediately();

    scePowerTick(0);
    scePowerRequestSuspend();
  }

  void menu_load_file(void)
  {
    const char *file_ext[] = { ".zip", ".gba", ".bin", ".agb", ".gbz", NULL };

    playtime_session_flush();
    save_game_config_file();

    if (!first_load)
      update_backup_immediately();

    if (load_file(file_ext, filename_buffer, dir_roms) == 0)
    {
      if (load_gamepak(filename_buffer) < 0)
      {
        clear_screen(COLOR32_BLACK);
        error_msg(MSG[MSG_ERR_LOAD_GAMEPACK], CONFIRMATION_CONT);

        gamepak_file_none();

        menu_init();
        choose_menu(current_menu);
        counter = 0;

        return;
      }

      reset_gba();
      reg[CHANGED_PC_STATUS] = 1;
      library_meta_record_recent(filename_buffer);

      return_value = 1;
      repeat = 0;
    }
    else
    {
      menu_init();
      choose_menu(current_menu);
      counter = 0;
    }
  }

  void menu_reset(void)
  {
    if (!first_load)
    {
      reset_gba();
      reg[CHANGED_PC_STATUS] = 1;
      library_meta_record_recent(filename_buffer);

      return_value = 1;
      repeat = 0;
    }
  }

  void menu_screen_capture(void)
  {
    if (!first_load)
    {
      scePowerLock(0);
      set_cpu_clock(PSP_CLOCK_333);

      if (option_screen_capture_format != 0)
      {
        get_snapshot_filename(filename_buffer, "bmp");
        save_bmp(filename_buffer, current_screen);
      }
      else
      {
        get_snapshot_filename(filename_buffer, "png");
        save_png(filename_buffer, current_screen);
      }

      set_cpu_clock(PSP_CLOCK_222);
      scePowerUnlock(0);
    }
  }

  void menu_change_state(void)
  {
    get_savestate_filename(savestate_slot, filename_buffer);
    get_savestate_info(filename_buffer, savestate_screen, line_buffer);
    sprintf(savestate_timestamps[savestate_slot], "%d: %s", (int)savestate_slot, line_buffer);

    screen_image_ptr = savestate_screen;
  }

  void menu_save_state(void)
  {
    if (!first_load)
    {
      SceUID existing_fd;
      get_savestate_filename(savestate_slot, filename_buffer);
      existing_fd = sceIoOpen(filename_buffer, PSP_O_RDONLY, 0);
      if (existing_fd >= 0)
      {
        char msg_line[64];
        GUI_ACTION_TYPE dlg_action;
        int wait_dlg = 1;
        sceIoClose(existing_fd);
        video_copy_front_to_back();

        while (wait_dlg)
        {
          pixel_fill_rect(90, 82, 390, 186, COLOR_PIXEL_GROUND2);
          pixel_draw_rect(90, 82, 390, 186, COLOR_PIXEL_DANGER);
          pixel_draw_rect(91, 83, 389, 185, COLOR_PIXEL_DANGER);
          print_string(tr("OVERWRITE?", "SOBRESCREVER?"), 108, 98, COLOR_PIXEL_DANGER, BG_NO_FILL);
          sprintf(msg_line, tr("Slot %d already has a saved state.", "Slot %d ja possui um save salvo."), (int)savestate_slot);
          print_string(msg_line, 108, 118, COLOR_PIXEL_INK, BG_NO_FILL);
          print_string(tr("Overwrite with current state?", "Sobrescrever com o estado atual?"), 108, 134, COLOR_PIXEL_MUTED, BG_NO_FILL);

          pixel_draw_rect(208, 156, 282, 174, COLOR_PIXEL_BORDER);
          print_string(tr("Cancel (X)", "Canc. (X)"), 216, 160, COLOR_PIXEL_INK, BG_NO_FILL);
          pixel_fill_rect(294, 156, 378, 174, COLOR_PIXEL_DANGER);
          print_string(tr("Save (O)", "Salvar (O)"), 306, 160, COLOR_PIXEL_INK, BG_NO_FILL);

          draw_pixel_footer(FOOTER_MODE_SLOTS, "");
          flip_screen(1);

          dlg_action = get_gui_input();
          if (dlg_action == CURSOR_SELECT)
            wait_dlg = 0;
          else if ((dlg_action == CURSOR_EXIT) || (dlg_action == CURSOR_BACK))
            return;
        }
      }

      save_state(filename_buffer, current_screen);

      get_savestate_info(filename_buffer, savestate_screen, line_buffer);
      sprintf(savestate_timestamps[savestate_slot], "%d: %s", (int)savestate_slot, line_buffer);
      snprintf(line_buffer, sizeof(line_buffer), tr("Saved Slot %d", "Salvo Slot %d"), (int)savestate_slot);
      show_menu_toast(line_buffer, COLOR_PIXEL_OK);
    }
  }

  void menu_load_state(void)
  {
    if (!first_load)
    {
      char toast[32];
      get_savestate_filename(savestate_slot, filename_buffer);
      load_state(filename_buffer);
      reset_autosave_timer();
      snprintf(toast, sizeof(toast), tr("Loaded Slot %d", "Carregado Slot %d"), (int)savestate_slot);
      show_menu_toast(toast, COLOR_PIXEL_ACCENT);

      return_value = 1;
      repeat = 0;
    }
  }

  void menu_autosave_changed(void)
  {
    option_autosave_interval = clamp_autosave_index(option_autosave_interval);
    reset_autosave_timer();
    save_config_file();
  }

  void menu_load_autosave(void)
  {
    if (!first_load)
    {
      char auto_path[MAX_PATH];
      SceUID fd;
      if (get_autosave_filename(auto_path, sizeof(auto_path)))
      {
        fd = sceIoOpen(auto_path, PSP_O_RDONLY, 0);
        if (fd >= 0)
        {
          sceIoClose(fd);
          load_state(auto_path);
          reset_autosave_timer();
          show_menu_toast(tr("Loaded Auto-Save", "Auto-Save carreg."), COLOR_PIXEL_ACCENT);
          return_value = 1;
          repeat = 0;
          return;
        }
      }
      video_copy_front_to_back();
      pixel_fill_rect(120, 110, 360, 152, COLOR_PIXEL_GROUND2);
      pixel_draw_rect(120, 110, 360, 152, COLOR_PIXEL_ACCENT);
      print_string(tr("No auto-save found", "Auto-save ausente"), 174, 126, COLOR_PIXEL_INK, BG_NO_FILL);
      flip_screen_cpu(1);
      sceKernelDelayThread(900000);
    }
  }

  void menu_rewind_changed(void)
  {
    if (option_rewind_mode > 2)
      option_rewind_mode = 0;
    rewind_apply_mode();
  }

  void menu_rewind_step(void)
  {
    if (adhoc_link_is_connected())
    {
      video_copy_front_to_back();
      pixel_fill_rect(96, 110, 384, 152, COLOR_PIXEL_GROUND2);
      pixel_draw_rect(96, 110, 384, 152, COLOR_PIXEL_DANGER);
      print_string(tr("Rewind disabled in Ad-Hoc", "Retroceder desl. no Ad-Hoc"), 128, 126, COLOR_PIXEL_INK, BG_NO_FILL);
      flip_screen_cpu(1);
      sceKernelDelayThread(900000);
      return;
    }
    if (!first_load && rewind_step_now() == 0)
    {
      return_value = 1;
      repeat = 0;
      return;
    }
    video_copy_front_to_back();
    pixel_fill_rect(120, 110, 360, 152, COLOR_PIXEL_GROUND2);
    pixel_draw_rect(120, 110, 360, 152, COLOR_PIXEL_ACCENT);
    print_string(tr("No rewind snapshot", "Sem snapshot rewind"), 168, 126, COLOR_PIXEL_INK, BG_NO_FILL);
    flip_screen_cpu(1);
    sceKernelDelayThread(700000);
  }

  void menu_sound_volume_changed(void)
  {
    set_sound_volume();
  }

  void menu_turbo_skip_changed(void)
  {
    option_turbo_frameskip = speed_ctrl_clamp_frameskip(option_turbo_frameskip);
  }

  void submenu_speed(void)
  {
    draw_pixel_topbar(tr("Speed & Audio", "Velocidade e Audio"));
    print_string(tr("Emu Sound Off releases audio for PSP music plugins",
                    "Som emu. DES libera audio p/ plugins de musica PSP"),
                 12, 232, COLOR_PIXEL_MUTED, BG_NO_FILL);
  }

  void menu_solar_changed(void)
  {
    solar_set_level((int)option_solar_level);
    option_solar_level = (u32)solar_get_level();
  }

  void menu_save_type_changed(void)
  {
    if (first_load)
    {
      option_save_type_override = 0;
      video_copy_front_to_back();
      pixel_fill_rect(120, 110, 360, 152, COLOR_PIXEL_GROUND2);
      pixel_draw_rect(120, 110, 360, 152, COLOR_PIXEL_ACCENT);
      print_string(tr("Load a game first", "Abra um jogo antes"), 180, 126, COLOR_PIXEL_INK, BG_NO_FILL);
      flip_screen_cpu(1);
      sceKernelDelayThread(800000);
      return;
    }
    if (option_save_type_override >= 7)
      option_save_type_override = 0;
    memory_set_save_type_override((int)option_save_type_override);
    memory_save_type_sidecar(dir_cfg, gamepak_filename, (int)option_save_type_override);
    video_copy_front_to_back();
    pixel_fill_rect(64, 108, 416, 156, COLOR_PIXEL_GROUND2);
    pixel_draw_rect(64, 108, 416, 156, COLOR_PIXEL_ACCENT);
    print_string(tr("Save type saved! Reload game.", "Tipo salvo! Reabra o jogo."), 142, 120, COLOR_PIXEL_ACCENT, BG_NO_FILL);
    print_string(tr("Existing .sav kept untouched.", ".sav atual mantido intacto."), 142, 136, COLOR_PIXEL_INK, BG_NO_FILL);
    flip_screen_cpu(1);
    sceKernelDelayThread(1100000);
  }

  void menu_link_room_changed(void)
  {
    if (option_link_room_idx >= 4)
      option_link_room_idx = 0;
    adhoc_link_set_room_code(link_room_options[option_link_room_idx]);
  }

  void menu_link_log_changed(void)
  {
    if (option_link_log_level > 2)
      option_link_log_level = 1;
    adhoc_log_set_level((AdhocLogLevel)option_link_log_level);
  }

  void menu_link_host(void)
  {
    int ret = adhoc_link_start_host(link_room_options[option_link_room_idx]);
    video_copy_front_to_back();
    pixel_fill_rect(96, 108, 384, 152, COLOR_PIXEL_GROUND2);
    pixel_draw_rect(96, 108, 384, 152, COLOR_PIXEL_ACCENT);
    print_string(ret == 0 ? tr("Hosting Ad-Hoc room...", "Criando sala Ad-Hoc...") : tr("Host failed (see log)", "Falha ao criar (ver log)"),
                 124, 126, COLOR_PIXEL_INK, BG_NO_FILL);
    flip_screen_cpu(1);
    sceKernelDelayThread(900000);
  }

  void menu_link_join(void)
  {
    int ret = adhoc_link_start_join(link_room_options[option_link_room_idx]);
    video_copy_front_to_back();
    pixel_fill_rect(96, 108, 384, 152, COLOR_PIXEL_GROUND2);
    pixel_draw_rect(96, 108, 384, 152, COLOR_PIXEL_ACCENT);
    print_string(ret == 0 ? tr("Scanning Ad-Hoc room...", "Buscando sala Ad-Hoc...") : tr("Join failed (see log)", "Falha ao entrar (ver log)"),
                 120, 126, COLOR_PIXEL_INK, BG_NO_FILL);
    flip_screen_cpu(1);
    sceKernelDelayThread(900000);
  }

  void menu_link_disconnect(void)
  {
    adhoc_link_disconnect("user_menu");
    video_copy_front_to_back();
    pixel_fill_rect(120, 108, 360, 152, COLOR_PIXEL_GROUND2);
    pixel_draw_rect(120, 108, 360, 152, COLOR_PIXEL_ACCENT);
    print_string(tr("Link disconnected", "Link desconectado"), 168, 126, COLOR_PIXEL_INK, BG_NO_FILL);
    flip_screen_cpu(1);
    sceKernelDelayThread(700000);
  }

  void menu_link_clear_log(void)
  {
    adhoc_log_clear();
    video_copy_front_to_back();
    pixel_fill_rect(120, 108, 360, 152, COLOR_PIXEL_GROUND2);
    pixel_draw_rect(120, 108, 360, 152, COLOR_PIXEL_ACCENT);
    print_string(tr("adhoc_debug.log cleared", "adhoc_debug.log limpo"), 148, 126, COLOR_PIXEL_INK, BG_NO_FILL);
    flip_screen_cpu(1);
    sceKernelDelayThread(700000);
  }

  void submenu_link(void)
  {
    AdhocLinkStatus st;
    AdhocLogSnapshot snap;
    char status_line[80];
    char err_line[80];

    draw_pixel_topbar(tr("Link Cable (Ad-Hoc 2P)", "Cabo Link (Ad-Hoc 2P)"));
    adhoc_link_get_status(&st);
    adhoc_log_get_snapshot(&snap);

    snprintf(status_line, sizeof(status_line),
             "State:%s Role:%s Room:%s RTT:%lums TX:%lu RX:%lu ERR:%lu",
             adhoc_link_state_name(st.state),
             st.is_host ? "HOST" : "JOIN",
             st.room_code,
             (unsigned long)st.rtt_ms,
             (unsigned long)st.tx_packets,
             (unsigned long)st.rx_packets,
             (unsigned long)snap.err_count);
    print_string(status_line, 12, 224, COLOR_PIXEL_ACCENT, BG_NO_FILL);

    snprintf(err_line, sizeof(err_line),
             "Last sce err: 0x%08lX (%s)",
             (unsigned long)snap.last_sce_code,
             snap.last_sce_api[0] ? snap.last_sce_api : "none");
    print_string(err_line, 12, 236, COLOR_PIXEL_MUTED, BG_NO_FILL);
  }

  void menu_select_savestate(void)
  {
    if (savestate_action != 0)
      menu_save_state();
    else
      menu_load_state();
  }

  void menu_load_state_file(void)
  {
    const char *file_ext[] = { ".svs", NULL };

    if ((load_file(file_ext, filename_buffer, dir_state) == 0) && !first_load)
    {
      load_state(filename_buffer);
      return_value = 1;
      repeat = 0;
    }
    else
    {
      menu_init();
      choose_menu(current_menu);
      counter = 0;
    }
  }

  void menu_default(void)
  {
	option_screen_scale = SCALED_X15_GU;
	option_screen_mag = 170;
	option_screen_filter = FILTER_BILINEAR;
	psp_fps_debug = 0;
	option_frameskip_type = FRAMESKIP_AUTO;
	option_frameskip_value = 9;
	option_clock_speed = PSP_CLOCK_333;
	option_sound_volume = 10;
	option_stack_optimize = 1;
	option_boot_mode = 0;
	option_update_backup = 1;		//auto
	option_screen_capture_format = 0;
	option_enable_analog = 0;
	option_analog_sensitivity = 4;
	//int id_language;
	sceUtilityGetSystemParamInt(PSP_SYSTEMPARAM_ID_INT_LANGUAGE, &id_language);
	if (id_language == PSP_SYSTEMPARAM_LANGUAGE_JAPANESE)
		option_language = 0;
	else if (id_language == PSP_SYSTEMPARAM_LANGUAGE_CHINESE_SIMPLIFIED)
		option_language = 2;
	else if (id_language == PSP_SYSTEMPARAM_LANGUAGE_CHINESE_TRADITIONAL)
		option_language = 3;
	else if (id_language == PSP_SYSTEMPARAM_LANGUAGE_PORTUGUESE)
		option_language = LANG_PTBR;
	else
		option_language = 1;

  }

  void menu_load_cheat_file(void)
  {
    const char *file_ext[] = { ".cht", NULL };
    char load_filename[MAX_FILE];

    if(load_file(file_ext, load_filename, dir_cheat) != -1)
    {

	  u32 i,j;
      for(j = 0; j < MAX_CHEATS; j++)
      {
        cheats[j].cheat_active = 0;
        cheats[j].cheat_name[0] = '\0';
      }

      add_cheats(load_filename);
      for(i = 0; i < MAX_CHEATS; i++)
      {

        if(i >= num_cheats)
        {
          sprintf(cheat_format_str[i], MSG[MSG_CHEAT_MENU_NON_LOAD], i);
        }
        else
        {
          sprintf(cheat_format_str[i], MSG[MSG_CHEAT_MENU_0], i, cheats[i].cheat_name);
        }
      }
	  //menu_cheat_page = 0;
      choose_menu(current_menu);
    }
    else
    {
      choose_menu(current_menu);
    }
  }

  #define DRAW_TITLE(title)                                                   \
   sprintf(line_buffer, "%s %s", FONT_GBA_ICON, MSG[title]);                  \
   print_string(line_buffer, 6, 2, COLOR_HELP_TEXT, BG_NO_FILL);              \

  #define DRAW_TITLE_PSP(title)                                                   \
   sprintf(line_buffer, "%s %s", FONT_PSP_ICON, MSG[title]);                  \
   print_string(line_buffer, 6, 2, COLOR_HELP_TEXT, BG_NO_FILL);              \

  #define DRAW_TITLE_SAVESTATE(title)                                                   \
   sprintf(line_buffer, "%s %s", FONT_MSC_ICON, MSG[title]);                  \
   print_string(line_buffer, 6, 2, COLOR_HELP_TEXT, BG_NO_FILL);              \


  #define DRAW_TITLE_GBK(title)                                                   \
   sprintf(line_buffer, "%s %s", FONT_GBA_ICON_GBK, MSG[title]);                  \
   print_string_gbk(line_buffer, 6, 2, COLOR_HELP_TEXT, BG_NO_FILL);              \

  #define DRAW_TITLE_PSP_GBK(title)                                                   \
   sprintf(line_buffer, "%s %s", FONT_PSP_ICON_GBK, MSG[title]);                  \
   print_string_gbk(line_buffer, 6, 2, COLOR_HELP_TEXT, BG_NO_FILL);              \

  #define DRAW_TITLE_SAVESTATE_GBK(title)                                                   \
   sprintf(line_buffer, "%s %s", FONT_MSC_ICON_GBK, MSG[title]);                  \
   print_string_gbk(line_buffer, 6, 2, COLOR_HELP_TEXT, BG_NO_FILL);              \

  #define DRAW_TITLE_OPT_GBK(title)                                                   \
   sprintf(line_buffer, "%s %s", FONT_OPT_ICON_GBK, MSG[title]);                  \
   print_string_gbk(line_buffer, 6, 2, COLOR_HELP_TEXT, BG_NO_FILL);              \

  #define DRAW_TITLE_PAD_GBK(title)                                                   \
   sprintf(line_buffer, "%s %s", FONT_PAD_ICON_GBK, MSG[title]);                  \
   print_string_gbk(line_buffer, 6, 2, COLOR_HELP_TEXT, BG_NO_FILL);              \

  void submenu_emulator(void)
  {
    draw_pixel_topbar(tr("Emulator options", "Opcoes do Emulador"));
  }


  void submenu_cheats_misc(void)
  {
    draw_pixel_topbar(MSG[MSG_CHEAT_MENU_TITLE]);
  }

  void submenu_gamepad(void)
  {
    draw_pixel_topbar(MSG[MSG_PAD_MENU_TITLE]);
  }

  void submenu_analog(void)
  {
    draw_pixel_topbar(MSG[MSG_A_PAD_MENU_TITLE]);

    draw_analog_pad_range();
  }

  void submenu_savestate(void)
  {
    draw_pixel_topbar(MSG[MSG_STATE_MENU_TITLE]);

    if (menu_init_flag != 0)
    {
      savestate_action = 0;
      menu_change_state();

      current_option_num = savestate_slot;
      current_option = current_menu->options + current_option_num;

      menu_init_flag = 0;
    }

    if (current_option_num < 10)
    {
      if (savestate_slot != current_option_num)
      {
        savestate_slot = current_option_num;
        menu_change_state();
      }
	if (option_language == 0)
      print_string(MSG[savestate_action ? MSG_SAVE : MSG_LOAD], MENU_LIST_POS_X + ((strlen(savestate_timestamps[0]) + 1) * FONTWIDTH), (current_option_num * FONTHEIGHT) + 28, COLOR_ACTIVE_ITEM, BG_NO_FILL);
	else
      print_string_gbk(MSG[savestate_action ? MSG_SAVE : MSG_LOAD], MENU_LIST_POS_X + ((strlen(savestate_timestamps[0]) + 1) * FONTWIDTH), (current_option_num * FONTHEIGHT) + 28, COLOR_ACTIVE_ITEM, BG_NO_FILL);
    }
  }

  void submenu_main(void)
  {
    if (menu_init_flag != 0)
    {
      screen_image_ptr = current_screen;
      last_preview_mode = 0;
      preview_caption[0] = '\0';
      option_save_type_override = (u32)memory_get_save_type_override();

      current_option_num = menu_main_option_num;
      current_option = current_menu->options + current_option_num;

      menu_init_flag = 0;
    }

    if (menu_main_option_num != current_option_num)
      menu_main_option_num = current_option_num;

    if (!first_load && current_option != NULL)
    {
      if (current_option->action_id == MENU_ACT_SAVE_STATE ||
          current_option->action_id == MENU_ACT_LOAD_STATE)
      {
        if (last_preview_mode != 1 || last_preview_slot != savestate_slot)
        {
          get_savestate_filename(savestate_slot, filename_buffer);
          get_savestate_info(filename_buffer, savestate_screen, line_buffer);
          sprintf(savestate_timestamps[savestate_slot], "%d: %s", (int)savestate_slot, line_buffer);
          snprintf(preview_caption, sizeof(preview_caption), "Slot %d: %s", (int)savestate_slot, line_buffer);
          last_preview_mode = 1;
          last_preview_slot = savestate_slot;
        }
        screen_image_ptr = savestate_screen;
      }
      else if (current_option->action_id == MENU_ACT_LOAD_AUTOSAVE)
      {
        if (last_preview_mode != 2)
        {
          char auto_path[MAX_PATH];
          if (get_autosave_filename(auto_path, sizeof(auto_path)))
            get_savestate_info_path(auto_path, savestate_screen, line_buffer);
          else
          {
            memset(savestate_screen, 0, GBA_SCREEN_SIZE);
            strcpy(line_buffer, tr("None", "Nenhum"));
          }
          snprintf(preview_caption, sizeof(preview_caption), "Auto-Save: %s", line_buffer);
          last_preview_mode = 2;
        }
        screen_image_ptr = savestate_screen;
      }
      else if (last_preview_mode != 0)
      {
        screen_image_ptr = current_screen;
        preview_caption[0] = '\0';
        last_preview_mode = 0;
      }
    }

    if (!first_load)
    {
      char save_label[32];
      char info_line1[64];
      char info_line2[64];
      char trunc_buf[44];
      u32 s_idx = option_screen_scale % 6;
      u32 f_idx = option_lcd_filter % LCD_FILTER_MODE_COUNT;
      u32 t_idx = speed_ctrl_clamp_mode(option_turbo_speed);
      const char *vol_str = option_sound_enabled ? sound_volume_options[option_sound_volume % 11] : tr("OFF", "DES");

      get_backup_type_label(save_label, sizeof(save_label));
      snprintf(info_line1, sizeof(info_line1), "Save:%s | %s", save_label, scale_options[s_idx]);
      truncate_label(info_line1, trunc_buf, 39);
      print_string(trunc_buf, 228, 214, COLOR_PIXEL_INK, BG_NO_FILL);

      snprintf(info_line2, sizeof(info_line2), tr("LCD:%s | Vol:%s | %s", "Filtro:%s | Som:%s | %s"),
               lcd_filter_disp[f_idx], vol_str, turbo_speed_options[t_idx]);
      truncate_label(info_line2, trunc_buf, 39);
      print_string(trunc_buf, 228, 225, COLOR_PIXEL_MUTED, BG_NO_FILL);
    }

    if (adhoc_link_is_connected())
    {
      pixel_fill_rect(356, 2, 476, 16, COLOR_PIXEL_ACCENT);
      print_string("LINK ON [NO RWD/FF]", 360, 5, COLOR_PIXEL_FOCUS_FG, BG_NO_FILL);
    }
  }

  void draw_analog_pad_range(void)
  {
    char print_buffer[40];
    u32 lx, ly;
    u32 analog_sensitivity, inv_analog_sensitivity;

    #define PAD_RANGE (255 >> 1)
    #define BASE_X (SCREEN_IMAGE_POS_X + ((GBA_SCREEN_WIDTH  - PAD_RANGE) >> 1))
    #define BASE_Y (SCREEN_IMAGE_POS_Y + ((GBA_SCREEN_HEIGHT - PAD_RANGE) >> 1))

    sceCtrlPeekBufferPositive(&ctrl_data, 1);
    lx = ctrl_data.Lx;
    ly = ctrl_data.Ly;

    analog_sensitivity = 20 + (option_analog_sensitivity * 10);
    inv_analog_sensitivity = 255 - analog_sensitivity;

    pixel_fill_rect(SCREEN_IMAGE_POS_X, SCREEN_IMAGE_POS_Y, SCREEN_IMAGE_POS_X + GBA_SCREEN_WIDTH - 1, SCREEN_IMAGE_POS_Y + GBA_SCREEN_HEIGHT - 1, COLOR_PIXEL_GROUND);

    sprintf(print_buffer, "Lx:%3d Ly:%3d", (int)lx, (int)ly);
    print_string(print_buffer, SCREEN_IMAGE_POS_X + 6, SCREEN_IMAGE_POS_Y + 2, COLOR15_WHITE, BG_NO_FILL);

    if (lx < analog_sensitivity)
      print_string(FONT_CURSOR_LEFT, BASE_X - (FONTWIDTH << 1), BASE_Y + ((PAD_RANGE - FONTHEIGHT) >> 1), COLOR15_WHITE, BG_NO_FILL);

    if (lx > inv_analog_sensitivity)
      print_string(FONT_CURSOR_RIGHT, BASE_X + PAD_RANGE, BASE_Y + ((PAD_RANGE - FONTHEIGHT) >> 1), COLOR15_WHITE, BG_NO_FILL);

    if (ly < analog_sensitivity)
      print_string(FONT_CURSOR_UP, BASE_X + (PAD_RANGE >> 1) - FONTWIDTH, BASE_Y - FONTHEIGHT, COLOR15_WHITE, BG_NO_FILL);

    if (ly > inv_analog_sensitivity)
      print_string(FONT_CURSOR_DOWN, BASE_X + (PAD_RANGE >> 1) - FONTWIDTH, BASE_Y + PAD_RANGE, COLOR15_WHITE, BG_NO_FILL);

    lx >>= 1;
    ly >>= 1;
    analog_sensitivity >>= 1;
    inv_analog_sensitivity >>= 1;

    pixel_draw_rect(BASE_X, BASE_Y, BASE_X + PAD_RANGE, BASE_Y + PAD_RANGE, COLOR15_WHITE);

    // dead zone
    pixel_fill_rect(BASE_X + analog_sensitivity, BASE_Y + analog_sensitivity, BASE_X + inv_analog_sensitivity, BASE_Y + inv_analog_sensitivity, COLOR15(10, 0, 0));
    pixel_draw_rect(BASE_X + analog_sensitivity, BASE_Y + analog_sensitivity, BASE_X + inv_analog_sensitivity, BASE_Y + inv_analog_sensitivity, COLOR15_RED);

    // pointer
    pixel_draw_rect(BASE_X + lx - 2, BASE_Y + ly - 2, BASE_X + lx + 2, BASE_Y + ly + 2, COLOR15_WHITE);
    pixel_fill_rect(BASE_X + lx - 5, BASE_Y + ly, BASE_X + lx + 5, BASE_Y + ly, COLOR15_WHITE);
    pixel_fill_rect(BASE_X + lx, BASE_Y + ly - 5, BASE_X + lx, BASE_Y + ly + 5, COLOR15_WHITE);
  }

  void load_savestate_timestamps(void)
  {
    for (i = 0; i < 10; i++)
    {
      get_savestate_filename(i, filename_buffer);
      get_savestate_info(filename_buffer, NULL, line_buffer);
      sprintf(savestate_timestamps[i], "%d: %s", i, line_buffer);
    }
  }

  void gamepak_file_none(void)
  {
    gamepak_filename[0] = 0;
    game_title[0] = 0;

    first_load = 1;

    memset(current_screen, 0x00, GBA_SCREEN_SIZE);
	if (option_language == 0)
    print_string_ext(MSG[MSG_NON_LOAD_GAME], X_POS_CENTER, 74, COLOR15_WHITE, BG_NO_FILL, current_screen, GBA_SCREEN_WIDTH);
	else
    print_string_ext_gbk(MSG[MSG_NON_LOAD_GAME], X_POS_CENTER, 74, COLOR15_WHITE, BG_NO_FILL, current_screen, GBA_SCREEN_WIDTH);
  }

  void gamepak_file_reopen(void)
  {
    for (i = 0; i < 5; i++)
    {
      FILE_OPEN(gamepak_file_large, gamepak_filename_raw, READ);

      if (FILE_CHECK_VALID(gamepak_file_large))
        return;

      sceKernelDelayThread(500 * 1000);
    }

    clear_screen(COLOR32_BLACK);
    error_msg(MSG[MSG_ERR_OPEN_GAMEPACK], CONFIRMATION_QUIT);
    quit();
  }


  // Marker for help information, don't go past this mark (except \n)------*
  MenuOptionType emulator_options[] =
  {
    STRING_SELECTION_OPTION(NULL, MSG[MSG_OPTION_MENU_0], scale_options, &option_screen_scale, 6, MSG_OPTION_MENU_HELP_0, 0),

    NUMERIC_SELECTION_OPTION(NULL, MSG[MSG_OPTION_MENU_1], &option_screen_mag, 201, MSG_OPTION_MENU_HELP_1, 1),

    STRING_SELECTION_OPTION(NULL, MSG[MSG_OPTION_MENU_2], on_off_options, &option_screen_filter, 2, MSG_OPTION_MENU_HELP_2, 2),

    STRING_SELECTION_OPTION(NULL, tr("LCD filter: %s", "Filtro LCD: %s"), lcd_filter_disp, &option_lcd_filter, LCD_FILTER_MODE_COUNT, MSG_OPTION_MENU_HELP_2, 3),

    STRING_SELECTION_OPTION(NULL, MSG[MSG_OPTION_MENU_SHOW_FPS], on_off_options, &psp_fps_debug, 2, MSG_OPTION_MENU_HELP_SHOW_FPS, 4),

    STRING_SELECTION_ACTION_OPTION(MENU_ACT_REWIND_CHANGED, NULL, tr("Rewind: %s", "Retroceder: %s"), rewind_options, &option_rewind_mode, 3, MSG_OPTION_MENU_HELP_9, 5),

    STRING_SELECTION_OPTION(NULL, MSG[MSG_OPTION_MENU_3], frameskip_options, &option_frameskip_type, 3, MSG_OPTION_MENU_HELP_3, 6),

    NUMERIC_SELECTION_OPTION(NULL, MSG[MSG_OPTION_MENU_4], &option_frameskip_value, 10, MSG_OPTION_MENU_HELP_4, 7),

    STRING_SELECTION_OPTION(NULL, MSG[MSG_OPTION_MENU_5], clock_speed_options, &option_clock_speed, 4, MSG_OPTION_MENU_HELP_5, 8), 

    STRING_SELECTION_OPTION(NULL, MSG[MSG_OPTION_MENU_6], sound_volume_options, &option_sound_volume, 11, MSG_OPTION_MENU_HELP_6, 9),

    STRING_SELECTION_OPTION(NULL, tr("BIOS mode: %s", "Modo BIOS: %s"), bios_mode_options, &option_bios_mode, 3, MSG_OPTION_MENU_HELP_8, 10),

    STRING_SELECTION_OPTION(NULL, MSG[MSG_OPTION_MENU_7], stack_optimize_options, &option_stack_optimize, 2, MSG_OPTION_MENU_HELP_7, 11),

    STRING_SELECTION_OPTION(NULL, MSG[MSG_OPTION_MENU_8], yes_no_options, &option_boot_mode, 2, MSG_OPTION_MENU_HELP_8, 12),

    STRING_SELECTION_OPTION(NULL, MSG[MSG_OPTION_MENU_9], update_backup_options, &option_update_backup, 2, MSG_OPTION_MENU_HELP_9, 13),

    STRING_SELECTION_ACTION_OPTION(MENU_ACT_AUTOSAVE_CHANGED, NULL, tr("Auto-save: %s", "Auto-salvar: %s"), autosave_disp, &option_autosave_interval, 7, MSG_OPTION_MENU_HELP_9, 14),

    STRING_SELECTION_ACTION_OPTION(MENU_ACT_EXIT, NULL, MSG[MSG_OPTION_MENU_10], language_option, &option_language, 5, MSG_OPTION_MENU_HELP_10, 15),

    NUMERIC_SELECTION_ACTION_OPTION(MENU_ACT_SOLAR_CHANGED, NULL, tr("Solar level: %d", "Nivel solar: %d"), &option_solar_level, 11, MSG_OPTION_MENU_HELP_9, 16),

    STRING_SELECTION_ACTION_OPTION(MENU_ACT_SAVE_TYPE_CHANGED, NULL, tr("Save type: %s", "Tipo de save: %s"), save_type_disp, &option_save_type_override, 7, MSG_OPTION_MENU_HELP_9, 17),

    ACTION_OPTION(MENU_ACT_DEFAULT, NULL, MSG[MSG_OPTION_MENU_DEFAULT], MSG_OPTION_MENU_HELP_DEFAULT, 18),

    ACTION_SUBMENU_OPTION(NULL, MENU_ACT_INIT, MSG[MSG_OPTION_MENU_11], MSG_OPTION_MENU_HELP_11, 19)
  };

  MAKE_MENU(emulator, NULL, NULL);


  MenuOptionType cheats_misc_options[] =
  {
    CHEAT_OPTION((10 * menu_cheat_page) + 0),
    CHEAT_OPTION((10 * menu_cheat_page) + 1),
    CHEAT_OPTION((10 * menu_cheat_page) + 2),
    CHEAT_OPTION((10 * menu_cheat_page) + 3),
    CHEAT_OPTION((10 * menu_cheat_page) + 4),
    CHEAT_OPTION((10 * menu_cheat_page) + 5),
    CHEAT_OPTION((10 * menu_cheat_page) + 6),
    CHEAT_OPTION((10 * menu_cheat_page) + 7),
    CHEAT_OPTION((10 * menu_cheat_page) + 8),
    CHEAT_OPTION((10 * menu_cheat_page) + 9),

    NUMERIC_SELECTION_OPTION(reload_cheats_page, MSG[MSG_CHEAT_MENU_3], &menu_cheat_page, MAX_CHEATS_PAGE, MSG_CHEAT_MENU_HELP_3, 11),
    ACTION_OPTION(MENU_ACT_LOAD_CHEAT_FILE, NULL, MSG[MSG_CHEAT_MENU_1], MSG_CHEAT_MENU_HELP_1, 13),

    SUBMENU_OPTION(NULL, MSG[MSG_CHEAT_MENU_2], MSG_CHEAT_MENU_HELP_2, 15)
  };

  MAKE_MENU(cheats_misc, NULL, NULL);

  MenuOptionType savestate_options[] =
  {
    SAVESTATE_OPTION(0),
    SAVESTATE_OPTION(1),
    SAVESTATE_OPTION(2),
    SAVESTATE_OPTION(3),
    SAVESTATE_OPTION(4),
    SAVESTATE_OPTION(5),
    SAVESTATE_OPTION(6),
    SAVESTATE_OPTION(7),
    SAVESTATE_OPTION(8),
    SAVESTATE_OPTION(9),

    ACTION_OPTION(MENU_ACT_LOAD_STATE_FILE, NULL, MSG[MSG_STATE_MENU_1], MSG_STATE_MENU_HELP_1, 11),

    ACTION_SUBMENU_OPTION(NULL, MENU_ACT_INIT, MSG[MSG_STATE_MENU_2], MSG_STATE_MENU_HELP_2, 13)
  };

  MAKE_MENU(savestate, NULL, NULL);

  MenuOptionType gamepad_config_options[] =
  {
    GAMEPAD_CONFIG_OPTION(MSG[MSG_PAD_MENU_0], 0),
    GAMEPAD_CONFIG_OPTION(MSG[MSG_PAD_MENU_1], 1),
    GAMEPAD_CONFIG_OPTION(MSG[MSG_PAD_MENU_2], 2),
    GAMEPAD_CONFIG_OPTION(MSG[MSG_PAD_MENU_3], 3),
    GAMEPAD_CONFIG_OPTION(MSG[MSG_PAD_MENU_4], 4),
    GAMEPAD_CONFIG_OPTION(MSG[MSG_PAD_MENU_5], 5),
    GAMEPAD_CONFIG_OPTION(MSG[MSG_PAD_MENU_6], 6),
    GAMEPAD_CONFIG_OPTION(MSG[MSG_PAD_MENU_7], 7),
    GAMEPAD_CONFIG_OPTION(MSG[MSG_PAD_MENU_8], 8),
    GAMEPAD_CONFIG_OPTION(MSG[MSG_PAD_MENU_9], 9),
    GAMEPAD_CONFIG_OPTION(MSG[MSG_PAD_MENU_10], 10),
    GAMEPAD_CONFIG_OPTION(MSG[MSG_PAD_MENU_11], 11),

    ACTION_SUBMENU_OPTION(NULL, MENU_ACT_INIT, MSG[MSG_PAD_MENU_12], MSG_PAD_MENU_HELP_1, 13)
  };

  MAKE_MENU(gamepad_config, NULL, NULL);

  MenuOptionType analog_config_options[] =
  {
    ANALOG_CONFIG_OPTION(MSG[MSG_A_PAD_MENU_0], 0),
    ANALOG_CONFIG_OPTION(MSG[MSG_A_PAD_MENU_1], 1),
    ANALOG_CONFIG_OPTION(MSG[MSG_A_PAD_MENU_2], 2),
    ANALOG_CONFIG_OPTION(MSG[MSG_A_PAD_MENU_3], 3),

    STRING_SELECTION_OPTION(NULL, MSG[MSG_A_PAD_MENU_4], yes_no_options, &option_enable_analog, 2, MSG_A_PAD_MENU_HELP_0, 5),
    NUMERIC_SELECTION_OPTION(NULL, MSG[MSG_A_PAD_MENU_5], &option_analog_sensitivity, 10, MSG_A_PAD_MENU_HELP_1, 6),

    ACTION_SUBMENU_OPTION(NULL, MENU_ACT_INIT, MSG[MSG_A_PAD_MENU_6], MSG_A_PAD_MENU_HELP_2, 8)
  };

  MAKE_MENU(analog_config, NULL, NULL);

  MenuOptionType link_options[] =
  {
    ACTION_OPTION(MENU_ACT_LINK_HOST, NULL, tr("Host Room", "Criar Sala"), MSG_MAIN_MENU_HELP_4, 0),
    ACTION_OPTION(MENU_ACT_LINK_JOIN, NULL, tr("Join Room", "Entrar Sala"), MSG_MAIN_MENU_HELP_4, 1),
    ACTION_OPTION(MENU_ACT_LINK_DISCONNECT, NULL, tr("Disconnect", "Desconectar"), MSG_MAIN_MENU_HELP_4, 2),
    STRING_SELECTION_ACTION_OPTION(MENU_ACT_LINK_ROOM_CHANGED, NULL, tr("Room: %s", "Sala: %s"), link_room_options, &option_link_room_idx, 4, MSG_MAIN_MENU_HELP_4, 4),
    STRING_SELECTION_ACTION_OPTION(MENU_ACT_LINK_LOG_CHANGED, NULL, tr("Log level: %s", "Nivel log: %s"), link_log_options, &option_link_log_level, 3, MSG_MAIN_MENU_HELP_4, 5),
    STRING_SELECTION_OPTION(NULL, tr("Debug overlay: %s", "Overlay debug: %s"), on_off_options, &option_link_debug_overlay, 2, MSG_MAIN_MENU_HELP_4, 6),
    ACTION_OPTION(MENU_ACT_LINK_CLEAR_LOG, NULL, tr("Clear debug log", "Limpar log debug"), MSG_MAIN_MENU_HELP_4, 8),
    ACTION_SUBMENU_OPTION(NULL, MENU_ACT_INIT, tr("Back", "Voltar"), MSG_MAIN_MENU_HELP_4, 10)
  };

  MAKE_MENU(link, NULL, NULL);

  MenuOptionType speed_options[] =
  {
    STRING_SELECTION_OPTION(NULL, tr("Turbo speed: %s", "Veloc. Turbo: %s"), turbo_speed_options, &option_turbo_speed, 4, MSG_OPTION_MENU_HELP_9, 0),
    NUMERIC_SELECTION_ACTION_OPTION(MENU_ACT_TURBO_SKIP_CHANGED, NULL, tr("Turbo skip: %d", "Pulo Turbo: %d"), &option_turbo_frameskip, 10, MSG_OPTION_MENU_HELP_9, 1),
    STRING_SELECTION_OPTION(NULL, tr("Turbo mute: %s", "Mudo Turbo: %s"), on_off_options, &option_turbo_mute, 2, MSG_OPTION_MENU_HELP_9, 2),
    STRING_SELECTION_OPTION(NULL, tr("Emu sound: %s", "Som emu.: %s"), on_off_options, &option_sound_enabled, 2, MSG_OPTION_MENU_HELP_6, 4),
    STRING_SELECTION_ACTION_OPTION(MENU_ACT_SOUND_VOLUME_CHANGED, NULL, tr("Emu volume: %s", "Volume emu.: %s"), sound_volume_options, &option_sound_volume, 11, MSG_OPTION_MENU_HELP_6, 5),
    ACTION_SUBMENU_OPTION(NULL, MENU_ACT_INIT, tr("Back", "Voltar"), MSG_OPTION_MENU_HELP_11, 7)
  };

  MAKE_MENU(speed, NULL, NULL);

  MenuOptionType main_options[] =
  {
    ACTION_OPTION(MENU_ACT_EXIT, NULL, MSG[MSG_MAIN_MENU_9], MSG_MAIN_MENU_HELP_9, 0),

    NUMERIC_SELECTION_ACTION_OPTION(MENU_ACT_SAVE_STATE, NULL, MSG[MSG_MAIN_MENU_1], &savestate_slot, 10, MSG_MAIN_MENU_HELP_1, 2),

    NUMERIC_SELECTION_ACTION_OPTION(MENU_ACT_LOAD_STATE, NULL, MSG[MSG_MAIN_MENU_0], &savestate_slot, 10, MSG_MAIN_MENU_HELP_0, 3),

    ACTION_SUBMENU_OPTION(&savestate_menu, MENU_ACT_INIT, MSG[MSG_MAIN_MENU_2], MSG_MAIN_MENU_HELP_2, 4),

    ACTION_OPTION(MENU_ACT_LOAD_AUTOSAVE, NULL, tr("Load Auto-Save", "Carregar Auto-Save"), MSG_MAIN_MENU_HELP_0, 5),

    STRING_SELECTION_ACTION_OPTION(MENU_ACT_SCREEN_CAPTURE, NULL, MSG[MSG_MAIN_MENU_3], image_format_options, &option_screen_capture_format, 2, MSG_MAIN_MENU_HELP_3, 6),

    ACTION_OPTION(MENU_ACT_REWIND_STEP, NULL, tr("Rewind step", "Retroceder 1x"), MSG_MAIN_MENU_HELP_0, 7),

    SUBMENU_OPTION(&emulator_menu, MSG[MSG_MAIN_MENU_4], MSG_MAIN_MENU_HELP_4, 8),

    SUBMENU_OPTION(&gamepad_config_menu, MSG[MSG_MAIN_MENU_5], MSG_MAIN_MENU_HELP_5, 9),

    SUBMENU_OPTION(&analog_config_menu, MSG[MSG_MAIN_MENU_6], MSG_MAIN_MENU_HELP_6, 10),

    SUBMENU_OPTION(&cheats_misc_menu, MSG[MSG_MAIN_MENU_CHEAT], MSG_MAIN_MENU_HELP_CHEAT, 11),

    SUBMENU_OPTION(&link_menu, tr("Link Cable (Ad-Hoc)", "Cabo Link (Ad-Hoc)"), MSG_MAIN_MENU_HELP_4, 12),

    ACTION_OPTION(MENU_ACT_LOAD_FILE, NULL, MSG[MSG_MAIN_MENU_7], MSG_MAIN_MENU_HELP_7, 13),

    ACTION_OPTION(MENU_ACT_RESET, NULL, MSG[MSG_MAIN_MENU_8], MSG_MAIN_MENU_HELP_8, 14),

    SUBMENU_OPTION(&speed_menu, tr("Speed & Audio", "Velocidade e Audio"), MSG_OPTION_MENU_HELP_6, 15),

    ACTION_OPTION(MENU_ACT_SUSPEND, NULL, MSG[MSG_MAIN_MENU_10], MSG_MAIN_MENU_HELP_10, 16),

    ACTION_OPTION(MENU_ACT_QUIT, NULL, MSG[MSG_MAIN_MENU_11], MSG_MAIN_MENU_HELP_11, 17)
  };

  MAKE_MENU(main, NULL, NULL);

  void dispatch_menu_action(MENU_ACTION_ID action_id)
  {
    switch (action_id)
    {
      case MENU_ACT_INIT:                menu_init(); break;
      case MENU_ACT_EXIT:                menu_exit(); break;
      case MENU_ACT_QUIT:                menu_quit(); break;
      case MENU_ACT_RESET:               menu_reset(); break;
      case MENU_ACT_SUSPEND:             menu_suspend(); break;
      case MENU_ACT_SCREEN_CAPTURE:      menu_screen_capture(); break;
      case MENU_ACT_SELECT_SAVESTATE:    menu_select_savestate(); break;
      case MENU_ACT_SAVE_STATE:          menu_save_state(); break;
      case MENU_ACT_LOAD_STATE:          menu_load_state(); break;
      case MENU_ACT_LOAD_AUTOSAVE:       menu_load_autosave(); break;
      case MENU_ACT_AUTOSAVE_CHANGED:    menu_autosave_changed(); break;
      case MENU_ACT_REWIND_CHANGED:      menu_rewind_changed(); break;
      case MENU_ACT_REWIND_STEP:         menu_rewind_step(); break;
      case MENU_ACT_SOLAR_CHANGED:       menu_solar_changed(); break;
      case MENU_ACT_SAVE_TYPE_CHANGED:   menu_save_type_changed(); break;
      case MENU_ACT_LOAD_STATE_FILE:     menu_load_state_file(); break;
      case MENU_ACT_LINK_HOST:           menu_link_host(); break;
      case MENU_ACT_LINK_JOIN:           menu_link_join(); break;
      case MENU_ACT_LINK_DISCONNECT:     menu_link_disconnect(); break;
      case MENU_ACT_LINK_ROOM_CHANGED:   menu_link_room_changed(); break;
      case MENU_ACT_LINK_LOG_CHANGED:    menu_link_log_changed(); break;
      case MENU_ACT_LINK_CLEAR_LOG:      menu_link_clear_log(); break;
      case MENU_ACT_SOUND_VOLUME_CHANGED:menu_sound_volume_changed(); break;
      case MENU_ACT_TURBO_SKIP_CHANGED:  menu_turbo_skip_changed(); break;
      case MENU_ACT_DEFAULT:             menu_default(); break;
      case MENU_ACT_LOAD_CHEAT_FILE:     menu_load_cheat_file(); break;
      case MENU_ACT_LOAD_FILE:           menu_load_file(); break;
      default: break;
    }
  }

  void choose_menu(MenuType *new_menu)
  {
    if (new_menu == NULL)
      new_menu = &main_menu;

    current_menu = new_menu;
    current_option = new_menu->options;
    current_option_num = 0;
  }

  void reload_cheats_page()
  {
    for(i = 0; i<10; i++)
    {
      cheats_misc_options[i].display_string = cheat_format_str[(10 * menu_cheat_page) + i];
      cheats_misc_options[i].current_option = &(cheats[(10 * menu_cheat_page) + i].cheat_active);
    }
  }


  sound_pause = 1;
  playtime_session_flush();

  current_screen = copy_screen();
  savestate_screen = (u16 *)safe_malloc(GBA_SCREEN_SIZE);

  if (gamepak_filename[0] == 0)
    gamepak_file_none();
  else
    change_ext(gamepak_filename, game_title, "");

  screen_image_ptr = current_screen;

  load_savestate_timestamps();

  if (FILE_CHECK_VALID(gamepak_file_large))
  {
    FILE_CLOSE(gamepak_file_large);
    gamepak_file_large = -2;
  }


  for(i = 0; i < MAX_CHEATS; i++)
  {
    if(i >= num_cheats)
    {
      sprintf(cheat_format_str[i], MSG[MSG_CHEAT_MENU_NON_LOAD], i);
    }
    else
    {
      sprintf(cheat_format_str[i], MSG[MSG_CHEAT_MENU_0], i, cheats[i].cheat_name);
    }
  }
  //menu_cheat_page = 0;
  reload_cheats_page();

  video_resolution_large();
  set_cpu_clock(PSP_CLOCK_222);
  choose_menu(&main_menu);

  while (repeat)
  {
    pixel_fill_rect(0, 0, PSP_SCREEN_WIDTH - 1, PSP_SCREEN_HEIGHT - 1, COLOR_PIXEL_GROUND);
    draw_pixel_topbar("Menu");

    if ((counter % 30) == 0)
    {
      if (option_language == 0)
        update_status_string(time_str, batt_str, &color_batt_life);
      else
        update_status_string_gbk(time_str, batt_str, &color_batt_life);
    }
    counter++;

    /* Left menu panel + divider */
    pixel_fill_rect(0, PIXEL_TOPBAR_H, PIXEL_LIST_W - 1, PIXEL_FOOTER_Y - 1, COLOR_PIXEL_GROUND2);
    pixel_fill_rect(PIXEL_LIST_W, PIXEL_TOPBAR_H, PIXEL_LIST_W + 1, PIXEL_FOOTER_Y - 1, COLOR_PIXEL_BORDER);

    /* Right preview frame */
    print_string(game_title, 228, 27, COLOR_PIXEL_ACCENT, BG_NO_FILL);
    pixel_draw_rect(SCREEN_IMAGE_POS_X - 2, SCREEN_IMAGE_POS_Y - 2,
                    SCREEN_IMAGE_POS_X + GBA_SCREEN_WIDTH + 1, SCREEN_IMAGE_POS_Y + GBA_SCREEN_HEIGHT + 1,
                    COLOR_PIXEL_BORDER);
    blit_to_screen(screen_image_ptr, GBA_SCREEN_WIDTH, GBA_SCREEN_HEIGHT, SCREEN_IMAGE_POS_X, SCREEN_IMAGE_POS_Y);

    if (preview_caption[0] != '\0')
    {
      char cap_buf[44];
      truncate_label(preview_caption, cap_buf, 39);
      print_string(cap_buf, 228, 203, COLOR_PIXEL_INK, BG_NO_FILL);
    }

    /* Time & battery under preview */
    if (option_language == 0)
    {
      print_string(time_str, 228, 236, COLOR_PIXEL_MUTED, BG_NO_FILL);
      print_string(batt_str, 368, 236, color_batt_life, BG_NO_FILL);
    }
    else
    {
      print_string_gbk(time_str, 228, 236, COLOR_PIXEL_MUTED, BG_NO_FILL);
      print_string_gbk(batt_str, 368, 236, color_batt_life, BG_NO_FILL);
    }

    if (current_menu == &main_menu)
      submenu_main();
    else if (current_menu == &emulator_menu)
      submenu_emulator();
    else if (current_menu == &cheats_misc_menu)
      submenu_cheats_misc();
    else if (current_menu == &savestate_menu)
      submenu_savestate();
    else if (current_menu == &gamepad_config_menu)
      submenu_gamepad();
    else if (current_menu == &analog_config_menu)
      submenu_analog();
    else if (current_menu == &link_menu)
      submenu_link();
    else if (current_menu == &speed_menu)
      submenu_speed();
    else if (current_menu->init_function != NULL)
      current_menu->init_function();

    {
      int max_vis = (PIXEL_FOOTER_Y - 28) / FONTHEIGHT;
      int foc_line = current_option ? (int)current_option->line_number : 0;
      if (foc_line < menu_scroll)
        menu_scroll = foc_line;
      else if (foc_line >= menu_scroll + max_vis)
        menu_scroll = foc_line - max_vis + 1;
      if (current_menu->options[current_menu->num_options - 1].line_number < (u32)max_vis)
        menu_scroll = 0;
    }

    display_option = current_menu->options;

    for (i = 0; i < current_menu->num_options; i++, display_option++)
    {
      int vis_line = (int)display_option->line_number - menu_scroll;
      u16 row_y;
      int is_focused = (display_option == current_option);

      if (vis_line < 0)
        continue;
      row_y = (u16)((vis_line * FONTHEIGHT) + 28);

      if (display_option->option_type & NUMBER_SELECTION_OPTION)
      {
        sprintf(line_buffer, display_option->display_string, *(display_option->current_option));
      }
      else
      {
        if (display_option->option_type & STRING_SELECTION_OPTION)
          sprintf(line_buffer, display_option->display_string, ((u32 *)display_option->options)[*(display_option->current_option)]);
        else
          strcpy(line_buffer, display_option->display_string);
      }

      if (is_focused && row_y + FONTHEIGHT < PIXEL_FOOTER_Y)
      {
        pixel_fill_rect(0, row_y - 1, PIXEL_LIST_W - 1, row_y + FONTHEIGHT - 1, COLOR_PIXEL_ACCENT);
        pixel_fill_rect(0, row_y - 1, 2, row_y + FONTHEIGHT - 1, COLOR_PIXEL_INK);
      }

      if (row_y + FONTHEIGHT <= PIXEL_FOOTER_Y)
      {
        u16 fg = is_focused ? COLOR_PIXEL_FOCUS_FG : COLOR_PIXEL_INK;
        if (option_language == 0)
          print_string(line_buffer, MENU_LIST_POS_X - 4, row_y, fg, BG_NO_FILL);
        else
          print_string_gbk(line_buffer, MENU_LIST_POS_X - 4, row_y, fg, BG_NO_FILL);
      }
    }

    draw_pixel_footer(FOOTER_MODE_MENU, "");

    // PSP controller - hold
    if (get_pad_input(PSP_CTRL_HOLD) != 0)
      print_string(FONT_KEY_ICON, 462, PIXEL_FOOTER_Y + 6, COLOR_PIXEL_ACCENT, BG_NO_FILL);

    __draw_volume_status(1);
    flip_screen_cpu(1);


    gui_action = get_gui_input();

    switch (gui_action)
    {
      case CURSOR_DOWN:
        current_option_num = (current_option_num + 1) % current_menu->num_options;

        current_option = current_menu->options + current_option_num;
        break;

      case CURSOR_UP:
        if (current_option_num != 0)
          current_option_num--;
        else
          current_option_num = current_menu->num_options - 1;

        current_option = current_menu->options + current_option_num;
        break;

      case CURSOR_RIGHT:
        if ((current_option->option_type & (NUMBER_SELECTION_OPTION | STRING_SELECTION_OPTION)) != 0)
        {
          *(current_option->current_option) = (*current_option->current_option + 1) % current_option->num_options;

          if (current_option->passive_function != NULL)
            current_option->passive_function();
        }
        break;

      case CURSOR_LEFT:
        if ((current_option->option_type & (NUMBER_SELECTION_OPTION | STRING_SELECTION_OPTION)) != 0)
        {
          u32 current_option_val = *(current_option->current_option);

          if (current_option_val != 0)
            current_option_val--;
          else
            current_option_val = current_option->num_options - 1;

          *(current_option->current_option) = current_option_val;

          if (current_option->passive_function != NULL)
            current_option->passive_function();
        }
        break;

      case CURSOR_RTRIGGER:
        if (current_menu == &main_menu)
        {
          menu_init();
          choose_menu(&savestate_menu);
        }
        else if (current_menu == &emulator_menu || current_menu == &speed_menu ||
                 current_menu == &link_menu || current_menu == &gamepad_config_menu ||
                 current_menu == &analog_config_menu)
        {
          u32 next_opt = current_option_num + 5;
          if (next_opt >= current_menu->num_options)
            next_opt = current_menu->num_options - 1;
          current_option_num = next_opt;
          current_option = current_menu->options + current_option_num;
        }
        break;

      case CURSOR_LTRIGGER:
        if (current_menu == &main_menu)
          menu_load_file();
        else if (current_menu == &cheats_misc_menu)
          menu_load_cheat_file();
        else if (current_menu == &emulator_menu || current_menu == &speed_menu ||
                 current_menu == &link_menu || current_menu == &gamepad_config_menu ||
                 current_menu == &analog_config_menu)
        {
          current_option_num = (current_option_num > 5) ? (current_option_num - 5) : 0;
          current_option = current_menu->options + current_option_num;
        }
        break;

      case CURSOR_DEFAULT:
	  {
        /*if (current_menu == &emulator_menu)
		{	
			option_screen_scale = SCALED_X15_GU;
			option_screen_mag = 170;
			option_screen_filter = FILTER_BILINEAR;
			psp_fps_debug = 0;
			option_frameskip_type = FRAMESKIP_AUTO;
			option_frameskip_value = 9;
			option_clock_speed = PSP_CLOCK_333;
			option_sound_volume = 10;
			option_stack_optimize = 1;
			option_boot_mode = 0;
			option_update_backup = 0;
			option_screen_capture_format = 0;
			option_enable_analog = 0;
			option_analog_sensitivity = 4;
		}*/
	}
        break;

      case CURSOR_EXIT:
        if (current_menu == &main_menu)
        {
          menu_exit();
        }
        else
        {
          menu_init();
          choose_menu(&main_menu);
        }
        break;

      case CURSOR_SELECT:
        switch (current_option->option_type & (ACTION_OPTION | SUBMENU_OPTION))
        {
          case (ACTION_OPTION | SUBMENU_OPTION):
            dispatch_menu_action(current_option->action_id);
            choose_menu(current_option->sub_menu);
            break;

          case ACTION_OPTION:
            dispatch_menu_action(current_option->action_id);
            break;

          case SUBMENU_OPTION:
            choose_menu(current_option->sub_menu);
            break;

          default:
            break;
        }
        break;

      case CURSOR_BACK:
      case CURSOR_NONE:
        break;
    }

  } /* end while */


  scePowerLock(0);

  if (gamepak_file_large == -2)
    gamepak_file_reopen();

  while (get_pad_input(0x0001FFFF) != 0);

  menu_term();

  set_sound_volume();
  set_cpu_clock(option_clock_speed);

  sceDisplayWaitVblankStart();
  video_resolution_small();

  sound_pause = 0;
  if (!first_load && gamepak_filename[0] != '\0')
    playtime_session_start(gamepak_filename);
  //menu_cheat_page = 0;//

  scePowerUnlock(0);

  return return_value;
}


/*-----------------------------------------------------------------------------
  Status bar
-----------------------------------------------------------------------------*/

static void update_status_string(char *time_str, char *batt_str, u16 *color_batt)
{
  ScePspDateTime current_time = { 0 };

  u32 i = 0;
  int batt_life_per;
  int batt_life_time;

  char batt_icon[4][4] =
  {
    FONT_BATTERY0 "\0", // empty
    FONT_BATTERY1 "\0",
    FONT_BATTERY2 "\0",
    FONT_BATTERY3 "\0", // full
  };

  sceRtcGetCurrentClockLocalTime(&current_time);
  int day_of_week = sceRtcGetDayOfWeek(current_time.year, current_time.month, current_time.day);

  get_timestamp_string(time_str, MSG_MENU_DATE_FMT_0, &current_time, day_of_week);


  batt_life_per = scePowerGetBatteryLifePercent();

  if (batt_life_per < 0)
  {
    sprintf(batt_str, "%3s --%%", batt_icon[0]);
  }
  else
  {
    if (batt_life_per > 66)      i = 3;
    else if (batt_life_per > 33) i = 2;
    else if (batt_life_per >  9) i = 1;
    else                         i = 0;

    sprintf(batt_str, "%3s%3d%%", batt_icon[i], batt_life_per);
  }

  if (scePowerIsPowerOnline() == 1)
  {
    sprintf(batt_str, "%s%s", batt_str, MSG[MSG_CHARGE]);
  }
  else
  {
    batt_life_time = scePowerGetBatteryLifeTime();

    if (batt_life_time < 0)
      sprintf(batt_str, "%s%s", batt_str, "[--:--]");
    else
      sprintf(batt_str, "%s[%2d:%02d]", batt_str, (batt_life_time / 60) % 100, batt_life_time % 60);
  }

  if (scePowerIsBatteryCharging() == 1)
  {
    *color_batt = COLOR_BATT_CHARG;
  }
  else
  {
    if (scePowerIsLowBattery() == 1)
      *color_batt = COLOR_BATT_LOW;
    else
      *color_batt = COLOR_BATT_NORMAL;
  }
}

static void update_status_string_gbk(char *time_str, char *batt_str, u16 *color_batt)
{
  ScePspDateTime current_time = { 0 };

  u32 i = 0;
  int batt_life_per;
  int batt_life_time;

  char batt_icon[4][4] =
  {
    FONT_BATTERY0_GBK "\0", // empty
    FONT_BATTERY1_GBK "\0",
    FONT_BATTERY2_GBK "\0",
    FONT_BATTERY3_GBK "\0", // full
  };

  sceRtcGetCurrentClockLocalTime(&current_time);
  int day_of_week = sceRtcGetDayOfWeek(current_time.year, current_time.month, current_time.day);

  get_timestamp_string(time_str, MSG_MENU_DATE_FMT_0, &current_time, day_of_week);


  batt_life_per = scePowerGetBatteryLifePercent();

  if (batt_life_per < 0)
  {
    sprintf(batt_str, "%3s --%%", batt_icon[0]);
  }
  else
  {
    if (batt_life_per > 66)      i = 3;
    else if (batt_life_per > 33) i = 2;
    else if (batt_life_per >  9) i = 1;
    else                         i = 0;

    sprintf(batt_str, "%3s%3d%%", batt_icon[i], batt_life_per);
  }

  if (scePowerIsPowerOnline() == 1)
  {
    sprintf(batt_str, "%s%s", batt_str, MSG[MSG_CHARGE]);
  }
  else
  {
    batt_life_time = scePowerGetBatteryLifeTime();

    if (batt_life_time < 0)
      sprintf(batt_str, "%s%s", batt_str, "[--:--]");
    else
      sprintf(batt_str, "%s[%2d:%02d]", batt_str, (batt_life_time / 60) % 100, batt_life_time % 60);
  }

  if (scePowerIsBatteryCharging() == 1)
  {
    *color_batt = COLOR_BATT_CHARG;
  }
  else
  {
    if (scePowerIsLowBattery() == 1)
      *color_batt = COLOR_BATT_LOW;
    else
      *color_batt = COLOR_BATT_NORMAL;
  }
}


static void get_timestamp_string(char *buffer, u16 msg_id, ScePspDateTime *msg_time, int day_of_week)
{
  const char *week_str[] =
  {
    MSG[MSG_DAYW_0], MSG[MSG_DAYW_1], MSG[MSG_DAYW_2], MSG[MSG_DAYW_3], MSG[MSG_DAYW_4], MSG[MSG_DAYW_5], MSG[MSG_DAYW_6], ""
  };

  int eff_fmt = (option_language == LANG_PTBR) ? 2 : date_format;
  switch (eff_fmt)
  {
    case 0: // DATE_FORMAT_YYYYMMDD
      sprintf(buffer, MSG[msg_id + 0], msg_time->year, msg_time->month, msg_time->day, week_str[day_of_week], msg_time->hour, msg_time->minute, msg_time->second, (msg_time->microsecond / 1000));
      break;
    case 1: // DATE_FORMAT_MMDDYYYY
      sprintf(buffer, MSG[msg_id + 1], msg_time->month, msg_time->day, msg_time->year, week_str[day_of_week], msg_time->hour, msg_time->minute, msg_time->second, (msg_time->microsecond / 1000));
      break;
    case 2: // DATE_FORMAT_DDMMYYYY
      sprintf(buffer, MSG[msg_id + 1], msg_time->day, msg_time->month, msg_time->year, week_str[day_of_week], msg_time->hour, msg_time->minute, msg_time->second, (msg_time->microsecond / 1000));
      break;
  }
}


/*-----------------------------------------------------------------------------
  Save Config Files
-----------------------------------------------------------------------------*/

static s32 save_game_config_file(void)
{
  SceUID game_config_file;
  char game_config_path[MAX_PATH];
  char game_config_filename[MAX_FILE];
  s32 return_value = -1;

  if (gamepak_filename[0] == 0)
    return return_value;

  change_ext(gamepak_filename, game_config_filename, ".cfg");
  sprintf(game_config_path, "%s%s", dir_cfg, game_config_filename);

  scePowerLock(0);

  FILE_OPEN(game_config_file, game_config_path, WRITE);

  if (FILE_CHECK_VALID(game_config_file))
  {
    u32 i;
    u32 file_options[GPSP_GAME_CONFIG_NUM];

    file_options[0]  = option_screen_scale;
    file_options[1]  = option_screen_mag;
    file_options[2]  = option_screen_filter;
    file_options[3] = option_frameskip_type;
    file_options[4] = option_frameskip_value;
    file_options[5] = option_clock_speed;
    file_options[6]  = option_sound_volume;

    for (i = 0; i < 16; i++)
    {
      file_options[7 + i] = gamepad_config_map[i];
    }

    FILE_WRITE_ARRAY(game_config_file, file_options);
    FILE_CLOSE(game_config_file);

    return_value = 0;
  }

  scePowerUnlock(0);

  return return_value;
}

s32 save_config_file(void)
{
  SceUID config_file;
  char config_path[MAX_PATH];

  s32 ret_value = -1;

  save_game_config_file();

  sprintf(config_path, "%s%s", main_path, GPSP_CONFIG_FILENAME);

  scePowerLock(0);

  FILE_OPEN(config_file, config_path, WRITE);

  if (FILE_CHECK_VALID(config_file))
  {
    u32 i;
    u32 file_options[GPSP_CONFIG_NUM];

    file_options[0]  = option_screen_scale;
    file_options[1]  = option_screen_mag;
    file_options[2]  = option_screen_filter;
    file_options[3] = psp_fps_debug;
    file_options[4] = option_frameskip_type;
    file_options[5] = option_frameskip_value;
    file_options[6] = option_clock_speed;
    file_options[7]  = option_sound_volume;
    file_options[8]  = option_stack_optimize;
    file_options[9]  = option_boot_mode;
    file_options[10]  = option_update_backup;
    file_options[11]  = option_screen_capture_format;
    file_options[12]  = option_enable_analog;
    file_options[13]  = option_analog_sensitivity;
    file_options[14] = option_language;

    for (i = 0; i < 16; i++)
    {
      file_options[15 + i] = gamepad_config_map[i];
    }

    file_options[31] = clamp_autosave_index(option_autosave_interval);
    file_options[32] = option_rewind_mode % 3;
    file_options[33] = option_bios_mode % 3;
    file_options[34] = option_solar_level % 11;
    file_options[35] = speed_ctrl_clamp_mode(option_turbo_speed);
    file_options[36] = speed_ctrl_clamp_frameskip(option_turbo_frameskip);
    file_options[37] = option_turbo_mute % 2;
    file_options[38] = option_sound_enabled % 2;
    file_options[39] = option_link_log_level % 3;
    file_options[40] = option_lcd_filter % LCD_FILTER_MODE_COUNT;

    FILE_WRITE_ARRAY(config_file, file_options);
    FILE_CLOSE(config_file);

    ret_value = 0;
  }

  scePowerUnlock(0);

  return ret_value;
}


/*-----------------------------------------------------------------------------
  Load Config Files
-----------------------------------------------------------------------------*/

s32 load_game_config_file(void)
{
  SceUID game_config_file;
  char game_config_filename[MAX_FILE];
  char game_config_path[MAX_PATH];

  change_ext(gamepak_filename, game_config_filename, ".cfg");
  sprintf(game_config_path, "%s%s", dir_cfg, game_config_filename);

  FILE_OPEN(game_config_file, game_config_path, READ);

  if (FILE_CHECK_VALID(game_config_file))
  {
    u32 file_size = file_length(game_config_path);

    // Sanity check: File size must be the right size
    if (file_size == (GPSP_GAME_CONFIG_NUM * 4))
    {
      u32 i;
      u32 file_options[file_size / 4];
      s32 menu_button = -1;

      FILE_READ_ARRAY(game_config_file, file_options);

      option_screen_scale   = file_options[0] % 6;
      option_screen_mag     = file_options[1] % 201;
      option_screen_filter  = file_options[2] % 2;
      option_frameskip_type  = file_options[3] % 3;
      option_frameskip_value = file_options[4];
      option_clock_speed     = file_options[5] % 4;
      option_sound_volume   = file_options[6] % 11;

      for (i = 0; i < 16; i++)
      {
        gamepad_config_map[i] = file_options[7 + i] % (BUTTON_ID_NONE + 1);

        if (gamepad_config_map[i] == BUTTON_ID_MENU)
          menu_button = i;
      }

      if ((enable_home_menu == 0) && (menu_button == -1))
        gamepad_config_map[0] = BUTTON_ID_MENU;

      if (option_frameskip_value > 9)
        option_frameskip_value = 9;

	  u32 j;
      for(j = 0; j < MAX_CHEATS; j++)
      {
        cheats[j].cheat_active = 0;
        cheats[j].cheat_name[0] = '\0';
      }

      FILE_CLOSE(game_config_file);

      return 0;
    }
  }

  option_frameskip_type = FRAMESKIP_AUTO;
  option_frameskip_value = 9;
  option_clock_speed = PSP_CLOCK_333;

  return -1;
}

s32 load_config_file(void)
{
  SceUID config_file;
  char config_path[MAX_PATH];

  sprintf(config_path, "%s%s", main_path, GPSP_CONFIG_FILENAME);

  FILE_OPEN(config_file, config_path, READ);

  if (FILE_CHECK_VALID(config_file))
  {
    u32 file_size = file_length(config_path);

    // Sanity check: Accept current (41), 40-word, autosave-era (32), and legacy (31) config sizes
    if ((file_size == (GPSP_CONFIG_NUM * 4)) ||
        (file_size == (GPSP_CONFIG_40_NUM * 4)) ||
        (file_size == (GPSP_AUTOSAVE_CONFIG_NUM * 4)) ||
        (file_size == (GPSP_LEGACY_CONFIG_NUM * 4)))
    {
      u32 i;
      u32 file_options[file_size / 4];
      s32 menu_button = -1;

      FILE_READ_ARRAY(config_file, file_options);

      option_screen_scale   = file_options[0] % 6;
      option_screen_mag     = file_options[1] % 201;
      option_screen_filter  = file_options[2] % 2;
      psp_fps_debug       = file_options[3] % 2;
      option_frameskip_type  = file_options[4] % 3;
      option_frameskip_value = file_options[5];
      option_clock_speed     = file_options[6] % 4;
      option_sound_volume   = file_options[7] % 11;
      option_stack_optimize = file_options[8] % 2;
      option_boot_mode      = file_options[9] % 2;
      option_update_backup  = file_options[10] % 2;
      option_screen_capture_format = file_options[11] % 2;
      option_enable_analog  = file_options[12] % 2;
      option_analog_sensitivity = file_options[13] % 10;
      option_language       = file_options[14] % 5;

      for (i = 0; i < 16; i++)
      {
        gamepad_config_map[i] = file_options[15 + i] % (BUTTON_ID_NONE + 1);

        if (gamepad_config_map[i] == BUTTON_ID_MENU)
          menu_button = i;
      }

      if (file_size >= (GPSP_AUTOSAVE_CONFIG_NUM * 4))
        option_autosave_interval = clamp_autosave_index(file_options[31]);
      else
        option_autosave_interval = 0;

      if (file_size >= (GPSP_CONFIG_40_NUM * 4))
      {
        option_rewind_mode     = file_options[32] % 3;
        option_bios_mode       = file_options[33] % 3;
        option_solar_level     = file_options[34] % 11;
        option_turbo_speed     = speed_ctrl_clamp_mode(file_options[35]);
        option_turbo_frameskip = speed_ctrl_clamp_frameskip(file_options[36]);
        option_turbo_mute      = file_options[37] % 2;
        option_sound_enabled   = file_options[38] % 2;
        option_link_log_level  = file_options[39] % 3;
        solar_set_level((int)option_solar_level);
        adhoc_log_set_level((AdhocLogLevel)option_link_log_level);
        rewind_apply_mode();
      }
      if (file_size == (GPSP_CONFIG_NUM * 4))
        option_lcd_filter = file_options[40] % LCD_FILTER_MODE_COUNT;
      else
        option_lcd_filter = LCD_FILTER_OFF;

      if ((enable_home_menu == 0) && (menu_button == -1))
        gamepad_config_map[0] = BUTTON_ID_MENU;

      FILE_CLOSE(config_file);
    }

    return 0;
  }

  option_screen_scale = SCALED_X15_GU;
  option_screen_mag = 170;
  option_screen_filter = FILTER_BILINEAR;
  option_lcd_filter = LCD_FILTER_OFF;
  psp_fps_debug = 0;
  option_sound_volume = 10;
  option_stack_optimize = 1;
  option_boot_mode = 0;
  option_update_backup = 1;		//auto
  option_screen_capture_format = 0;
  option_enable_analog = 0;
  option_analog_sensitivity = 4;

  int id_language;
  sceUtilityGetSystemParamInt(PSP_SYSTEMPARAM_ID_INT_LANGUAGE, &id_language);
  if (id_language == PSP_SYSTEMPARAM_LANGUAGE_JAPANESE)
    option_language = 0;
  else if (id_language == PSP_SYSTEMPARAM_LANGUAGE_CHINESE_SIMPLIFIED)
    option_language = 2;
  else if (id_language == PSP_SYSTEMPARAM_LANGUAGE_CHINESE_TRADITIONAL)
    option_language = 3;
  else if (id_language == PSP_SYSTEMPARAM_LANGUAGE_PORTUGUESE)
    option_language = LANG_PTBR;
  else
    option_language = 1;

  return -1;
}


s32 load_dir_cfg(char *file_name)
{
  char current_line[256];
  char current_variable[256];
  char current_value[256];

  const char item_roms[]  = "rom_directory";
  const char item_save[]  = "save_directory";
  const char item_state[] = "save_state_directory";
  const char item_cfg[]   = "game_config_directory";
  const char item_snap[]  = "snapshot_directory";
  const char item_cheat[] = "cheat_directory";
  const char item_cover[] = "cover_directory";

  FILE *dir_config;
  SceUID check_dir = -1;

  char str_buf[256];
  u32 str_line = 7;

  auto void add_launch_directory(void);
  auto void set_directory(char *dir_name, const char *item_name);
  auto void check_directory(char *dir_name, const char *item_name);

  void add_launch_directory(void)
  {
    if (strchr(current_value, ':') == NULL)
    {
      strcpy(str_buf, current_value);
      sprintf(current_value, "%s%s", main_path, str_buf);
    }

    if (current_value[strlen(current_value) - 1] != '/')
    {
      strcat(current_value, "/");
    }
  }

  void set_directory(char *dir_name, const char *item_name)
  {
    if (strcasecmp(current_variable, item_name) == 0)
    {
      if ((check_dir = sceIoDopen(current_value)) >= 0)
      {
        strcpy(dir_name, current_value);
        sceIoDclose(check_dir);
      }
      else
      {
        sprintf(str_buf, MSG[MSG_ERR_SET_DIR_0], current_variable);
	    if (option_language == 0)
        print_string(str_buf, 7, str_line, COLOR15_WHITE, COLOR15_BLACK);
		else
        print_string_gbk(str_buf, 7, str_line, COLOR15_WHITE, COLOR15_BLACK);
        str_line += FONTHEIGHT;

        strcpy(dir_name, main_path);
      }
    }
  }

  void check_directory(char *dir_name, const char *item_name)
  {
    if (dir_name[0] == 0)
    {
      sprintf(str_buf, MSG[MSG_ERR_SET_DIR_1], item_name);
	  if (option_language == 0)
      print_string(str_buf, 7, str_line, COLOR15_WHITE, COLOR15_BLACK);
	  else
      print_string_gbk(str_buf, 7, str_line, COLOR15_WHITE, COLOR15_BLACK);
      str_line += FONTHEIGHT;

      strcpy(dir_name, main_path);
    }
  }

  dir_roms[0]  = 0;
  dir_save[0]  = 0;
  dir_state[0] = 0;
  dir_cfg[0]   = 0;
  dir_snap[0]  = 0;
  dir_cheat[0] = 0;
  dir_covers[0] = 0;

  dir_config = fopen(file_name, "r");

  if (dir_config != NULL)
  {
    while (fgets(current_line, 256, dir_config))
    {
      if (parse_config_line(current_line, current_variable, current_value) != -1)
      {
        add_launch_directory();

        set_directory(dir_roms,  item_roms);
        set_directory(dir_save,  item_save);
        set_directory(dir_state, item_state);
        set_directory(dir_cfg,   item_cfg);
        set_directory(dir_snap,  item_snap);
        set_directory(dir_cheat, item_cheat);
        set_directory(dir_covers, item_cover);
      }
    }

    fclose(dir_config);

    check_directory(dir_roms,  item_roms);
    check_directory(dir_save,  item_save);
    check_directory(dir_state, item_state);
    check_directory(dir_cfg,   item_cfg);
    check_directory(dir_snap,  item_snap);
    check_directory(dir_cheat, item_cheat);

    if (str_line > 7)
    {
      sprintf(str_buf, MSG[MSG_ERR_SET_DIR_2], main_path);
      sprintf(str_buf, "%s\n\n%s", str_buf, MSG[MSG_ERR_CONT]);

      str_line += FONTHEIGHT;
	  if (option_language == 0)
      print_string(str_buf, 7, str_line, COLOR15_WHITE, COLOR15_BLACK);
	  else
      print_string_gbk(str_buf, 7, str_line, COLOR15_WHITE, COLOR15_BLACK);
      error_msg("", CONFIRMATION_NONE);
    }

    return 0;
  }

  // set launch directory
  strcpy(dir_roms,  main_path);
  strcpy(dir_save,  main_path);
  strcpy(dir_state, main_path);
  strcpy(dir_cfg,   main_path);
  strcpy(dir_snap,  main_path);
  strcpy(dir_cheat, main_path);
  return -1;
}


/*-----------------------------------------------------------------------------
  Screen Capture
-----------------------------------------------------------------------------*/

static void get_snapshot_filename(char *name, const char *ext)
{
  char filename[MAX_FILE];
  char timestamp[80];

  ScePspDateTime current_time = { 0 };

  change_ext(gamepak_filename, filename, "_");

  sceRtcGetCurrentClockLocalTime(&current_time);
  get_timestamp_string(timestamp, MSG_SS_DATE_FMT_0, &current_time, 7);

  sprintf(name, "%s%s%s.%s", dir_snap, filename, timestamp, ext);
}

static void save_bmp(const char *path, u16 *screen_image)
{
  const u8 ALIGN_DATA header[] =
  {
     'B',  'M', 0x36, 0xC2, 0x01, 0x00, 0x00, 0x00, 0x00, 0x00, 0x36, 0x00, 0x00, 0x00, 0x28, 0x00,
    0x00, 0x00,  240, 0x00, 0x00, 0x00,  160, 0x00, 0x00, 0x00, 0x01, 0x00, 0x18, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0xC2, 0x01, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00
  };

  SceUID ss;

  u32 x, y;
  u16 color;
  u16 *src_ptr;
  u8  *bmp_data, *dest_ptr;

  bmp_data = (u8 *)malloc(GBA_SCREEN_WIDTH * GBA_SCREEN_HEIGHT * 3);

  if (bmp_data == NULL)
  {
    clear_screen(COLOR32_BLACK);
    error_msg(MSG[MSG_ERR_MALLOC], CONFIRMATION_CONT);
    return;
  }

  dest_ptr = bmp_data;

  for (y = 0; y < GBA_SCREEN_HEIGHT; y++)
  {
    src_ptr = &screen_image[(GBA_SCREEN_HEIGHT - y - 1) * GBA_SCREEN_WIDTH];

    for (x = 0; x < GBA_SCREEN_WIDTH; x++)
    {
      color = src_ptr[x];

      *dest_ptr++ = (u8)COL15_GET_B8(color);
      *dest_ptr++ = (u8)COL15_GET_G8(color);
      *dest_ptr++ = (u8)COL15_GET_R8(color);
    }
  }

  FILE_OPEN(ss, path, WRITE);

  if (FILE_CHECK_VALID(ss))
  {
    FILE_WRITE_VARIABLE(ss, header);
    FILE_WRITE(ss, bmp_data, GBA_SCREEN_WIDTH * GBA_SCREEN_HEIGHT * 3);
    FILE_CLOSE(ss);
  }

  free(bmp_data);
}

