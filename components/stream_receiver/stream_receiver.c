#include "stream_receiver.h"
#include "lwip/sockets.h"
#include "lwip/netdb.h"
#include "esp_log.h"
#include "esp_timer.h"
#include "esp_wifi.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "CarData.h"
#include "dashboard_view_model.h"
#include "screensaver.h"
#include "event_sound.h"
#include <string.h>
#include <sys/time.h>
#include <stdlib.h>

static const char *TAG = "STREAM";

/* ---------- CRC8 (полином 0x8C) ---------- */
static uint8_t crc8_calc(const uint8_t *data, size_t len) {
    uint8_t crc = 0;
    while (len--) {
        crc ^= *data++;
        for (uint8_t i = 0; i < 8; i++) {
            if (crc & 0x01) crc = (crc >> 1) ^ 0x8C;
            else crc >>= 1;
        }
    }
    return crc;
}

/* ---------- Состояние ---------- */
static int sock_stream = -1;          // 5555 OBD
static int sock_cmd    = -1;          // 5557 команды
static int sock_sub    = -1;          // 5558 подписная телеметрия
static bool connected = false;
static bool first_connect = true;
static stream_on_connected_cb_t on_connected_cb = NULL;
static bool frozen = false;

static uint32_t last_packet_time = 0;

static TaskHandle_t stream_task_handle = NULL;
static volatile bool stop_requested = false;

/* ---------- Указатели на динамические буферы ---------- */
#define BUF_SIZE 2048
static uint8_t *buf_obd = NULL;
static uint8_t *buf_sub = NULL;
static int len_obd = 0;
static int len_sub = 0;

void stream_set_on_connected_callback(stream_on_connected_cb_t cb) {
    on_connected_cb = cb;
}

uint32_t stream_get_last_packet_time(void) {
    return last_packet_time;
}

static uint16_t read_u16(const uint8_t *buf, int *pos) {
    uint16_t val = buf[*pos] | (buf[*pos + 1] << 8);
    *pos += 2;
    return val;
}

static uint8_t read_u8(const uint8_t *buf, int *pos) {
    uint8_t val = buf[*pos];
    *pos += 1;
    return val;
}

static uint32_t read_u32(const uint8_t *buf, int *pos) {
    uint32_t val = buf[*pos] | (buf[*pos+1]<<8) | (buf[*pos+2]<<16) | (buf[*pos+3]<<24);
    *pos += 4;
    return val;
}

/* ================================================================
 *  Парсер OBD‑стрима (только AA‑пакеты, порт 5555)
 * ================================================================ */
static void parse_stream_packet(const uint8_t *data, int len) {
    if (len < 3) return;
    last_packet_time = esp_timer_get_time() / 1000;

    uint16_t mask = data[1] | (data[2] << 8);
    int pos = 3;

    CarData *car = CarData_Get();
    if (!car) return;
    if (frozen) return;

    CarData_Lock(10);

    if (mask & (1<<0)) { if (pos+2<=len) { car->rpmValue = (int)read_u16(data, &pos); car->rpmDirty = true; } else { CarData_Unlock(); return; } }
    if (mask & (1<<1)) { if (pos<len) { car->speedValue = (int)read_u8(data, &pos); car->speedDirty = true; } else { CarData_Unlock(); return; } }
    if (mask & (1<<2)) { if (pos<len) { car->tempValue = (int)data[pos] - 40; pos++; car->tempDirty = true; } else { CarData_Unlock(); return; } }
    if (mask & (1<<3)) { if (pos<len) { car->batValue = (float)data[pos] * 0.1f; pos++; car->batDirty = true; } else { CarData_Unlock(); return; } }
    if (mask & (1<<4)) { if (pos+2<=len) { car->lphValue = (float)read_u16(data, &pos) * 0.1f; car->lphDirty = true; } else { CarData_Unlock(); return; } }
    if (mask & (1<<5)) { if (pos+2<=len) {
        if (car->fuelManualSetTimeMs != 0 && (esp_timer_get_time() - (int64_t)car->fuelManualSetTimeMs) < 2000000) { pos += 2; }
        else { car->fuelValue = (float)read_u16(data, &pos) * 0.1f; car->fuelDirty = true; }
    } else { CarData_Unlock(); return; } }
    if (mask & (1<<6)) { if (pos+2<=len) { car->l100kmValue = (float)read_u16(data, &pos) * 0.1f; car->l100kmDirty = true; } else { CarData_Unlock(); return; } }
    if (mask & (1<<10)) { if (pos<len) {
        uint8_t flags = data[pos]; pos++;
        car->obdConnected = !(flags & 0x04);
        car->uartArduinoAlive = (flags & 0x10) ? true : false;
    } else { CarData_Unlock(); return; } }
    if (mask & (1<<12)) { if (pos+4<=len) {
        if (car->odoManualSetTimeMs != 0 && (esp_timer_get_time() - (int64_t)car->odoManualSetTimeMs) < 2000000) { pos += 4; }
        else { car->odoKm = read_u32(data, &pos); car->odoDirty = true; }
    } else { CarData_Unlock(); return; } }
    if (mask & (1<<13)) { if (pos+4<=len) { car->dayOdometerMeters = read_u32(data, &pos); car->dayOdometerDirty = true; } else { CarData_Unlock(); return; } }
    if (mask & (1<<14)) { if (pos+2<=len) { car->rangeValue = (int)read_u16(data, &pos); car->rangeDirty = true; } else { CarData_Unlock(); return; } }

    CarData_Unlock();
}

/* ================================================================
 *  Парсер AD‑пакетов (порт 5558, отдельный поток)
 * ================================================================ */
static void parse_ad_packet(const uint8_t *data, int len) {
    if (len < 3) return;

    uint8_t module_id = data[1];
    uint8_t payload_len = data[2];

    ESP_LOGI(TAG, "AD pkt: ID=0x%02X, payload_len=%d", module_id, payload_len);

    if (3 + payload_len > len) return;

    const uint8_t *payload = data + 3;

    if (module_id == 0x01 && payload_len >= 6) {
        static bool mod01_announced = false;
        CarData *car = CarData_Get();
        if (!car) return;

        CarData_Lock(10);
        car->fanCurrentPWM1   = payload[0];
        car->fanCurrentPWM2   = payload[1];
        car->arduino_fan_mode = payload[2];
        car->arduino_coolant_temp = (float)payload[3];
        car->arduino_coolant_dirty = true;
        car->fan1Dirty = true;
        car->fan2Dirty = true;
        CarData_Unlock();

        if (!mod01_announced) {
            mod01_announced = true;
            event_sound_play(35);
        }
    }
    else if (module_id == 0x02 && payload_len >= 12) {
        static bool mod02_announced = false;
        CarData *car = CarData_Get();
        if (!car) return;

        char debug_buf[128];
        int pos = 0;
        pos += snprintf(debug_buf + pos, sizeof(debug_buf) - pos, "CLIMATE AD: ");
        for (int i = 0; i < 12 && i < payload_len; i++) {
            pos += snprintf(debug_buf + pos, sizeof(debug_buf) - pos, "%02X ", payload[i]);
        }
        ESP_LOGI(TAG, "%s", debug_buf);

        CarData_Lock(10);
        car->heater_pwm                 = payload[0];
        car->climate_target_temp        = (float)((int8_t)payload[1]);
        car->climate_cabin_temp         = (float)((int8_t)payload[2]);
        car->climate_humidity           = (float)payload[3];
        car->climate_ntc_driver_feet    = (float)((int8_t)payload[4]);
        car->climate_ntc_outlet         = (float)((int8_t)payload[5]);
        car->climate_ntc_outside        = (float)((int8_t)payload[6]);
        car->climate_flow_angle         = payload[7];
        car->climate_temp_angle         = payload[8];
        car->climate_auto_mode          = payload[9];
        car->climate_preset             = payload[10];
        car->climate_inlet_relay        = payload[11];
        car->climate_data_updated       = true;
        CarData_Unlock();

        if (!mod02_announced) {
            mod02_announced = true;
            event_sound_play(36);
        }
    }
}

static void process_command_response(uint8_t msg_id, const uint8_t *payload, uint8_t len) {
    CarData *data = CarData_Get();
    if (!data) return;

    switch (msg_id) {
        case 0xEA: {
            if (len == 4) {
                CarData_Lock(10);
                data->day_max_speed = payload[1];
                data->day_avg_speed = payload[0];
                data->day_avg_consumption_x10 = payload[2] | (payload[3] << 8);
                data->day_stats_valid = true;
                CarData_Unlock();
            }
            break;
        }
        default:
            break;
    }
}

bool stream_send_command(uint8_t msg_id, const uint8_t *payload, uint8_t len) {
    if (!connected || sock_cmd < 0) return false;
    uint8_t buf[256];
    buf[0] = 0xBB;
    buf[1] = msg_id;
    buf[2] = len;
    if (payload && len > 0) memcpy(&buf[3], payload, len);
    uint8_t crc = crc8_calc(buf, 3+len);
    buf[3+len] = crc;
    int sent = send(sock_cmd, buf, 3+len+1, 0);
    if (sent != 3+len+1) {
        ESP_LOGE(TAG, "Send fail 0x%02X", msg_id);
        return false;
    }
    return true;
}

bool stream_is_connected(void) { return connected; }

void stream_request_day_stats(void) {
    uint8_t type = 0;
    stream_send_command(0xE9, &type, 1);
}

static int sync_to_aa(const uint8_t *buf, int len) {
    for (int i = 0; i < len; i++) {
        if (buf[i] == 0xAA) return i;
    }
    return -1;
}

/* ================================================================
 *  Основной менеджер соединений (три сокета, динамические буферы)
 * ================================================================ */
static void stream_connection_manager(void *arg) {
    int failed_attempts = 0;
    const int max_failed_attempts = 5;

    // Выделяем буферы в куче (один раз за время жизни задачи)
    if (buf_obd == NULL) {
        buf_obd = malloc(BUF_SIZE);
        buf_sub = malloc(BUF_SIZE);
        if (!buf_obd || !buf_sub) {
            ESP_LOGE(TAG, "Failed to allocate stream buffers");
            goto cleanup;
        }
    }

    while (!stop_requested) {
        /* ---- подключение 5555 (OBD) ---- */
        sock_stream = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
        if (sock_stream < 0) { vTaskDelay(pdMS_TO_TICKS(3000)); continue; }
        int optval = 1;
        setsockopt(sock_stream, SOL_SOCKET, SO_REUSEADDR, &optval, sizeof(optval));

        struct sockaddr_in dest;
        dest.sin_family = AF_INET;
        dest.sin_port = htons(5555);
        inet_pton(AF_INET, "192.168.4.1", &dest.sin_addr);
        struct timeval timeout; timeout.tv_sec = 3; timeout.tv_usec = 0;
        setsockopt(sock_stream, SOL_SOCKET, SO_SNDTIMEO, &timeout, sizeof(timeout));
        setsockopt(sock_stream, SOL_SOCKET, SO_KEEPALIVE, &optval, sizeof(optval));

        if (connect(sock_stream, (struct sockaddr*)&dest, sizeof(dest)) != 0) {
            ESP_LOGI(TAG, "Connect to 5555 failed, retrying...");
            shutdown(sock_stream, SHUT_RDWR); close(sock_stream); sock_stream = -1;
            failed_attempts++;
            if (failed_attempts >= max_failed_attempts) {
                ESP_LOGW(TAG, "Multiple connect failures, restarting Wi‑Fi...");
                esp_wifi_stop(); vTaskDelay(pdMS_TO_TICKS(2000));
                esp_wifi_start(); vTaskDelay(pdMS_TO_TICKS(5000));
                failed_attempts = 0;
            } else {
                vTaskDelay(pdMS_TO_TICKS(3000));
            }
            continue;
        }

        /* ---- подключение 5557 (команды) ---- */
        sock_cmd = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
        if (sock_cmd < 0) {
            shutdown(sock_stream, SHUT_RDWR); close(sock_stream); sock_stream = -1;
            vTaskDelay(pdMS_TO_TICKS(3000)); continue;
        }
        dest.sin_port = htons(5557);
        setsockopt(sock_cmd, SOL_SOCKET, SO_SNDTIMEO, &timeout, sizeof(timeout));
        setsockopt(sock_cmd, SOL_SOCKET, SO_KEEPALIVE, &optval, sizeof(optval));
        if (connect(sock_cmd, (struct sockaddr*)&dest, sizeof(dest)) != 0) {
            ESP_LOGE(TAG, "Connect to 5557 failed");
            shutdown(sock_stream, SHUT_RDWR); close(sock_stream); sock_stream = -1;
            shutdown(sock_cmd, SHUT_RDWR); close(sock_cmd); sock_cmd = -1;
            vTaskDelay(pdMS_TO_TICKS(3000)); continue;
        }

        /* ---- подключение 5558 (подписки) ---- */
        sock_sub = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
        if (sock_sub < 0) {
            shutdown(sock_stream, SHUT_RDWR); close(sock_stream); sock_stream = -1;
            shutdown(sock_cmd, SHUT_RDWR); close(sock_cmd); sock_cmd = -1;
            vTaskDelay(pdMS_TO_TICKS(3000)); continue;
        }
        dest.sin_port = htons(5558);
        setsockopt(sock_sub, SOL_SOCKET, SO_SNDTIMEO, &timeout, sizeof(timeout));
        setsockopt(sock_sub, SOL_SOCKET, SO_KEEPALIVE, &optval, sizeof(optval));
        if (connect(sock_sub, (struct sockaddr*)&dest, sizeof(dest)) != 0) {
            ESP_LOGE(TAG, "Connect to 5558 failed");
            shutdown(sock_stream, SHUT_RDWR); close(sock_stream); sock_stream = -1;
            shutdown(sock_cmd, SHUT_RDWR); close(sock_cmd); sock_cmd = -1;
            shutdown(sock_sub, SHUT_RDWR); close(sock_sub); sock_sub = -1;
            vTaskDelay(pdMS_TO_TICKS(3000)); continue;
        }

        /* ---- все три соединения установлены ---- */
        failed_attempts = 0;
        connected = true;
        screensaver_set_status("Шлюз подключён");
        set_status_text("Connected to gateway");
        event_sound_play(34);

        struct timeval tv; gettimeofday(&tv, NULL);
        uint32_t now = tv.tv_sec;
        uint8_t pl[4] = {now&0xFF, (now>>8)&0xFF, (now>>16)&0xFF, (now>>24)&0xFF};
        stream_send_command(0x91, pl, 4);

        uint8_t mod_id1 = 1, mod_id2 = 2;
        stream_send_command(0xE7, &mod_id1, 1);
        stream_send_command(0xE7, &mod_id2, 1);

        ESP_LOGI(TAG, "Connected and subscribed");

        if (first_connect) {
            first_connect = false;
            if (on_connected_cb) on_connected_cb();
        }

        /* Очистка буферов при новом подключении */
        len_obd = 0;
        len_sub = 0;

        while (!stop_requested) {
            fd_set readfds;
            FD_ZERO(&readfds);
            FD_SET(sock_stream, &readfds);
            FD_SET(sock_sub, &readfds);
            int maxfd = sock_stream > sock_sub ? sock_stream : sock_sub;
            struct timeval sel_timeout = { .tv_sec = 1, .tv_usec = 0 };
            int ret = select(maxfd + 1, &readfds, NULL, NULL, &sel_timeout);

            if (ret > 0) {
                if (FD_ISSET(sock_stream, &readfds)) {
                    int n = recv(sock_stream, buf_obd + len_obd, BUF_SIZE - len_obd, 0);
                    if (n <= 0) { ESP_LOGW(TAG, "5555 recv error"); break; }
                    len_obd += n;
                    int pos = 0;
                    while (pos < len_obd) {
                        if (buf_obd[pos] != 0xAA) { pos++; continue; }
                        if (pos + 3 > len_obd) break;
                        uint16_t mask = buf_obd[pos+1] | (buf_obd[pos+2] << 8);
                        int expected = 3;
                        for (int i=0; i<=14; i++) {
                            if (mask & (1<<i)) {
                                if (i==0 || i==4 || i==5 || i==6) expected+=2;
                                else if (i==12 || i==13) expected+=4;
                                else if (i==14) expected+=2;
                                else expected+=1;
                            }
                        }
                        if (pos + expected > len_obd) break;
                        parse_stream_packet(&buf_obd[pos], expected);
                        pos += expected;
                    }
                    if (pos > 0) {
                        memmove(buf_obd, buf_obd + pos, len_obd - pos);
                        len_obd -= pos;
                    }
                    if (len_obd > BUF_SIZE * 9 / 10) len_obd = 0;
                }

                if (FD_ISSET(sock_sub, &readfds)) {
                    int n = recv(sock_sub, buf_sub + len_sub, BUF_SIZE - len_sub, 0);
                    if (n <= 0) { ESP_LOGW(TAG, "5558 recv error"); break; }
                    len_sub += n;
                    int pos = 0;
                    while (pos + 3 <= len_sub) {
                        if (buf_sub[pos] != 0xAD) { pos++; continue; }
                        uint8_t ad_len = buf_sub[pos + 2];
                        int total = 3 + ad_len;
                        if (pos + total > len_sub) break;
                        parse_ad_packet(&buf_sub[pos], total);
                        pos += total;
                    }
                    if (pos > 0) {
                        memmove(buf_sub, buf_sub + pos, len_sub - pos);
                        len_sub -= pos;
                    }
                    if (len_sub > BUF_SIZE * 9 / 10) len_sub = 0;
                }
            } else if (ret < 0) {
                ESP_LOGE(TAG, "select error");
                break;
            }
        }

        /* ---- потеря связи ---- */
        connected = false;
        shutdown(sock_stream, SHUT_RDWR); close(sock_stream); sock_stream = -1;
        shutdown(sock_cmd, SHUT_RDWR);    close(sock_cmd);    sock_cmd = -1;
        shutdown(sock_sub, SHUT_RDWR);    close(sock_sub);    sock_sub = -1;
        event_sound_play(37);
        if (!stop_requested) {
            screensaver_set_status("Связь потеряна, переподключение...");
            set_status_text("Connection lost, reconnecting...");
            ESP_LOGW(TAG, "Disconnected, reconnecting...");
            vTaskDelay(pdMS_TO_TICKS(3000));
        }
    }

cleanup:
    free(buf_obd);
    free(buf_sub);
    buf_obd = NULL;
    buf_sub = NULL;
    stream_task_handle = NULL;
    vTaskDelete(NULL);
}

/* ---------- Публичные функции ---------- */
void stream_receiver_init(void) {
    ESP_LOGI(TAG, "Starting connection manager...");
    stop_requested = false;
    xTaskCreatePinnedToCore(stream_connection_manager, "stream_mgr", 4096, NULL, 3, &stream_task_handle, 1);
}

void stream_receiver_stop(void) {
    if (stream_task_handle == NULL) return;
    stop_requested = true;
    if (sock_stream >= 0) { shutdown(sock_stream, SHUT_RDWR); close(sock_stream); sock_stream = -1; }
    if (sock_cmd >= 0)    { shutdown(sock_cmd, SHUT_RDWR); close(sock_cmd); sock_cmd = -1; }
    if (sock_sub >= 0)    { shutdown(sock_sub, SHUT_RDWR); close(sock_sub); sock_sub = -1; }
    while (stream_task_handle != NULL) vTaskDelay(pdMS_TO_TICKS(10));
    connected = false;
    ESP_LOGI(TAG, "Stream receiver stopped");
}

void stream_receiver_start(void) {
    if (stream_task_handle != NULL) return;
    stop_requested = false;
    xTaskCreatePinnedToCore(stream_connection_manager, "stream_mgr", 4096, NULL, 3, &stream_task_handle, 1);
    ESP_LOGI(TAG, "Stream receiver restarted");
}

void stream_freeze(void)  { frozen = true; }
void stream_unfreeze(void){ frozen = false; }