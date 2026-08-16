#ifndef STREAM_RECEIVER_H
#define STREAM_RECEIVER_H

#include <stdint.h>
#include <stdbool.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef void (*stream_on_connected_cb_t)(void);

void stream_receiver_init(void);

/** Остановить стрим‑менеджер (закрыть сокеты, завершить задачу) */
void stream_receiver_stop(void);

/** Перезапустить стрим‑менеджер после остановки */
void stream_receiver_start(void);

bool stream_send_command(uint8_t msg_id, const uint8_t *payload, uint8_t len);
bool stream_is_connected(void);
void stream_set_on_connected_callback(stream_on_connected_cb_t cb);
void stream_freeze(void);
void stream_unfreeze(void);
uint32_t stream_get_last_packet_time(void);
void stream_request_day_stats(void);

#ifdef __cplusplus
}
#endif

#endif