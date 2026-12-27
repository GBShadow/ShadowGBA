#include "solar.h"

#include <string.h>

static int      g_solar_enabled = 0;
static int      g_solar_level   = SOLAR_DEFAULT_LEVEL;
static uint16_t g_solar_counter = 0;
static uint16_t g_solar_prev    = 0;

int solar_detect_game(const char *game_code)
{
  if (!game_code)
    return 0;
  if (strncmp(game_code, "U3I", 3) == 0 ||
      strncmp(game_code, "U32", 3) == 0 ||
      strncmp(game_code, "U33", 3) == 0)
  {
    return 1;
  }
  return 0;
}

void solar_reset(const char *game_code)
{
  g_solar_enabled = solar_detect_game(game_code);
  g_solar_counter = 0;
  g_solar_prev    = 0;
}

int solar_is_enabled(void)
{
  return g_solar_enabled;
}

void solar_set_level(int level)
{
  if (level < SOLAR_MIN_LEVEL)
    level = SOLAR_MIN_LEVEL;
  if (level > SOLAR_MAX_LEVEL)
    level = SOLAR_MAX_LEVEL;
  g_solar_level = level;
}

int solar_get_level(void)
{
  return g_solar_level;
}

uint8_t solar_get_threshold(void)
{
  /* level 0 -> 0xE8 (darkness), level 10 -> 0x0C (bright sun) */
  return (uint8_t)(0xE8 - (g_solar_level * 0x16));
}

void solar_write_gpio(uint16_t data_val)
{
  uint16_t clk = (uint16_t)(data_val & 0x01u);
  uint16_t rst = (uint16_t)(data_val & 0x02u);

  if (!g_solar_enabled)
    return;

  if (rst != 0u)
  {
    g_solar_counter = 0u;
  }
  else if (clk != 0u && (g_solar_prev & 0x01u) == 0u)
  {
    if (g_solar_counter < 0xFFu)
      g_solar_counter++;
  }

  g_solar_prev = data_val;
}

uint16_t solar_read_data(uint16_t base_val)
{
  if (!g_solar_enabled)
    return base_val;

  if (g_solar_counter >= (uint16_t)solar_get_threshold())
    return (uint16_t)(base_val | 0x08u);

  return (uint16_t)(base_val & (uint16_t)~0x08u);
}
