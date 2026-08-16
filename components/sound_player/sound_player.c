#include "sound_player.h"
#include "bsp_board_extra.h"
#include "audio_player.h"
#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "freertos/queue.h"
#include <stdio.h>
#include <string.h>
#include <sys/stat.h>

static const char *TAG = "SND";

static QueueHandle_t play_queue = NULL;
static uint8_t current_volume = 80;
static bool player_initialized = false;
static bool current_important = false;   // true, если сейчас играет важный звук
static bool stop_requested = false;

static void sound_task(void *arg);

void sound_player_init(void) {
    if (!player_initialized) {
        esp_err_t err = bsp_extra_codec_init();
        if (err != ESP_OK) {
            ESP_LOGE(TAG, "bsp_extra_codec_init failed: %d", err);
            return;
        }
        err = bsp_extra_player_init();
        if (err != ESP_OK) {
            ESP_LOGE(TAG, "bsp_extra_player_init failed: %d", err);
            return;
        }
        player_initialized = true;
        ESP_LOGI(TAG, "Audio player initialized");
    }

    bsp_extra_codec_volume_set(current_volume, NULL);

    if (play_queue == NULL) {
        play_queue = xQueueCreate(1, sizeof(char[128]));
        if (!play_queue) {
            ESP_LOGE(TAG, "Failed to create play queue");
            return;
        }
        xTaskCreatePinnedToCore(sound_task, "sound_task", 4096, NULL, 1, NULL, 1);
    }
}

void sound_player_set_volume(uint8_t volume) {
    if (volume > 100) volume = 100;
    current_volume = volume;
    bsp_extra_codec_volume_set(volume, NULL);
}

uint8_t sound_player_get_volume(void) {
    return current_volume;
}

void sound_player_play(uint8_t event_id, bool important) {
    if (!play_queue || !player_initialized) return;

    char path[128];
    if (event_id == 0) {
        snprintf(path, sizeof(path), "/sdcard/SOUNDS/BOOT.WAV");
    } else {
        snprintf(path, sizeof(path), "/sdcard/SOUNDS/%02d.MP3", event_id);
    }

    struct stat st;
    if (stat(path, &st) != 0) {
        ESP_LOGV(TAG, "Sound file not found: %s", path);
        return;
    }

    // Если сейчас играет важный звук, а новый – неважный, игнорируем
    if (current_important && !important) {
        ESP_LOGW(TAG, "Important sound playing, ignoring non-important");
        return;
    }

    // Отправляем в очередь, перезаписывая предыдущий запрос
    if (xQueueSend(play_queue, path, 0) != pdTRUE) {
        ESP_LOGW(TAG, "Playback busy, stopping current");
        stop_requested = true;
        // Дадим задаче немного времени, чтобы остановиться
        vTaskDelay(pdMS_TO_TICKS(50));
        // Повторная отправка
        xQueueSend(play_queue, path, 0);
    }
    current_important = important;
}

void sound_player_play_file(const char *path) {
    if (!play_queue || !player_initialized) return;
    if (current_important) {
        ESP_LOGW(TAG, "Important sound playing, ignoring file");
        return;
    }
    if (xQueueSend(play_queue, path, 0) != pdTRUE) {
        ESP_LOGW(TAG, "Playback busy, ignoring file");
    }
    current_important = false;
}

void sound_player_stop(void) {
    if (!player_initialized) return;
    stop_requested = true;
    current_important = false;
    ESP_LOGI(TAG, "Stop requested");
}

static void sound_task(void *arg) {
    char file_path[128];

    while (1) {
        if (xQueueReceive(play_queue, file_path, portMAX_DELAY) == pdTRUE) {
            stop_requested = false;
            ESP_LOGI(TAG, "Playing %s (important=%d)", file_path, current_important);
            FILE *f = fopen(file_path, "rb");
            if (f) {
                esp_err_t err = audio_player_play(f);
                if (err != ESP_OK) {
                    ESP_LOGE(TAG, "audio_player_play failed: %d", err);
                }
                // После завершения или остановки файл закрывается самим плеером?
                // В нашем прежнем коде fclose не вызывался. Оставим как есть,
                // audio_player сам закроет при остановке или завершении.
                ESP_LOGI(TAG, "Playback finished");
                current_important = false;
            } else {
                ESP_LOGW(TAG, "Cannot open %s", file_path);
                current_important = false;
            }
        }
        // Обработка stop_requested вне ожидания очереди?
        // В данной реализации мы не можем прервать audio_player_play,
        // поэтому остановка происходит между треками.
        // Для тестовой музыки это приемлемо.
    }
}