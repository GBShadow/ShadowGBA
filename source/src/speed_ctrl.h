#ifndef SPEED_CTRL_H
#define SPEED_CTRL_H

#include <stdint.h>

#define TURBO_SPEED_MAX    (0u)
#define TURBO_SPEED_1_5X   (1u)
#define TURBO_SPEED_2X     (2u)
#define TURBO_SPEED_3X     (3u)

#define TURBO_SKIP_MIN     (2u)
#define TURBO_SKIP_MAX     (9u)
#define TURBO_SKIP_DEFAULT (6u)

typedef struct
{
  uint32_t last_frame_us;
  int      initialized;
} SpeedPacerState;

uint32_t    speed_ctrl_target_us(uint32_t mode);
uint32_t    speed_ctrl_clamp_mode(uint32_t mode);
uint32_t    speed_ctrl_clamp_frameskip(uint32_t skip);
int32_t     speed_ctrl_calc_fps(uint32_t vblank_count, int32_t fallback_fps);
int         speed_ctrl_is_turbo_allowed(int adhoc_connected);
const char *speed_ctrl_hud_tag(uint32_t mode);
int         speed_ctrl_should_wait(SpeedPacerState *st, uint32_t now_us,
                                   uint32_t mode, uint32_t *out_wait_us);

#endif /* SPEED_CTRL_H */
