#ifndef EVENT_SOUND_H
#define EVENT_SOUND_H

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

void event_sound_play(uint8_t event_id);
void event_sound_play_important(uint8_t event_id);

#ifdef __cplusplus
}
#endif

#endif