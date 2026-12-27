#include "speed_ctrl.h"

uint32_t speed_ctrl_clamp_mode(uint32_t mode)
{
  if (mode > TURBO_SPEED_3X)
    return TURBO_SPEED_MAX;
  return mode;
}

uint32_t speed_ctrl_target_us(uint32_t mode)
{
  switch (speed_ctrl_clamp_mode(mode))
  {
    case TURBO_SPEED_1_5X: return 11111u;
    case TURBO_SPEED_2X:   return 8333u;
    case TURBO_SPEED_3X:   return 5555u;
    case TURBO_SPEED_MAX:
    default:               return 0u;
  }
}

uint32_t speed_ctrl_clamp_frameskip(uint32_t skip)
{
  if (skip < TURBO_SKIP_MIN)
    return TURBO_SKIP_MIN;
  if (skip > TURBO_SKIP_MAX)
    return TURBO_SKIP_MAX;
  return skip;
}

int32_t speed_ctrl_calc_fps(uint32_t vblank_count, int32_t fallback_fps)
{
  (void)fallback_fps;
  if (vblank_count == 0u)
    return 999;
  return (int32_t)(3600u / vblank_count);
}

int speed_ctrl_is_turbo_allowed(int adhoc_connected)
{
  return adhoc_connected ? 0 : 1;
}

const char *speed_ctrl_hud_tag(uint32_t mode)
{
  switch (speed_ctrl_clamp_mode(mode))
  {
    case TURBO_SPEED_1_5X: return "T1.5";
    case TURBO_SPEED_2X:   return "T2";
    case TURBO_SPEED_3X:   return "T3";
    case TURBO_SPEED_MAX:
    default:               return "TM";
  }
}

int speed_ctrl_should_wait(SpeedPacerState *st, uint32_t now_us,
                           uint32_t mode, uint32_t *out_wait_us)
{
  uint32_t target = speed_ctrl_target_us(mode);
  uint32_t elapsed;

  if (out_wait_us)
    *out_wait_us = 0u;

  if (!st || target == 0u)
    return 0;

  if (!st->initialized || now_us < st->last_frame_us)
  {
    st->last_frame_us = now_us;
    st->initialized = 1;
    return 0;
  }

  elapsed = now_us - st->last_frame_us;
  if (elapsed < target)
  {
    if (out_wait_us)
      *out_wait_us = target - elapsed;
    return 1;
  }

  st->last_frame_us = now_us;
  return 0;
}
