#include "event_sound.h"
#include "sound_player.h"

void event_sound_play(uint8_t event_id) {
    sound_player_play(event_id, false);
}

void event_sound_play_important(uint8_t event_id) {
    sound_player_play(event_id, true);
}