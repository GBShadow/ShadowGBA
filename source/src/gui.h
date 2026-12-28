/* unofficial gameplaySP kai
 *
 * Copyright (C) 2006 Exophase <exophase@gmail.com>
 * Copyright (C) 2007 takka <takka@tfact.net>
 *
 * This program is free software; you can redistribute it and/or
 * modify it under the terms of the GNU General Public License as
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

#ifndef GUI_H
#define GUI_H


extern char dir_roms[MAX_PATH];
extern char dir_save[MAX_PATH];
extern char dir_state[MAX_PATH];
extern char dir_cfg[MAX_PATH];
extern char dir_snap[MAX_PATH];
extern char dir_cheat[MAX_PATH];
extern u32  option_autosave_interval;
extern u32  option_rewind_mode;
extern u32  option_bios_mode;
extern u32  option_link_debug_overlay;
extern u32  option_link_log_level;

void reset_autosave_timer(void);
void autosave_tick(void);
void rewind_tick(void);
int  rewind_step_now(void);
void draw_link_debug_overlay(void);
void playtime_session_start(const char *rom_name);
void playtime_session_flush(void);

s32 load_file(const char **wildcards, char *result, char *default_dir_name);

s32 load_game_config_file(void);
s32 load_config_file(void);
s32 save_config_file(void);

s32 load_dir_cfg(char *file_name);

u32 menu(void);

void action_loadstate(void);
void action_savestate(void);


#endif /* GUI_H */
