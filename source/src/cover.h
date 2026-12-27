#ifndef SHADOWGBA_COVER_H
#define SHADOWGBA_COVER_H

#define COVER_BOX_W (124)
#define COVER_BOX_H (84)

extern char dir_covers[MAX_PATH];

void draw_selected_cover(const char *current_dir, const char *rom_name, int is_dir, u16 dest_x, u16 dest_y);
void clear_cover_cache(void);

#endif /* SHADOWGBA_COVER_H */
