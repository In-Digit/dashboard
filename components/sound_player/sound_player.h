#ifndef SOUND_PLAYER_H
#define SOUND_PLAYER_H

#include <stdint.h>
#include <stdbool.h>

#ifdef __cplusplus
extern "C" {
#endif

void sound_player_init(void);
void sound_player_play(uint8_t event_id, bool important);
void sound_player_play_file(const char *path);
void sound_player_stop(void);
void sound_player_set_volume(uint8_t volume);
uint8_t sound_player_get_volume(void);

#ifdef __cplusplus
}
#endif

#endif