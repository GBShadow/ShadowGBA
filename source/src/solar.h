#ifndef SOLAR_H
#define SOLAR_H

#include <stdint.h>

#define SOLAR_MIN_LEVEL (0)
#define SOLAR_MAX_LEVEL (10)
#define SOLAR_DEFAULT_LEVEL (5)

int      solar_detect_game(const char *game_code);
void     solar_reset(const char *game_code);
int      solar_is_enabled(void);
void     solar_set_level(int level);
int      solar_get_level(void);
uint8_t  solar_get_threshold(void);
void     solar_write_gpio(uint16_t data_val);
uint16_t solar_read_data(uint16_t base_val);

#endif /* SOLAR_H */
