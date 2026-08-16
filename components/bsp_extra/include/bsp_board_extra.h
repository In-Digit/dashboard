#pragma once

#include <sys/cdefs.h>
#include <stdbool.h>
#include "esp_codec_dev.h"
#include "esp_err.h"
#include "driver/gpio.h"
#include "driver/i2s_std.h"
#include "audio_player.h"
#include "file_iterator.h"

#ifdef __cplusplus
extern "C" {
#endif

/* Определения дефолтных параметров аудио (из демо-проекта) */
#define CODEC_DEFAULT_SAMPLE_RATE           (44100)
#define CODEC_DEFAULT_BIT_WIDTH             (16)
#define CODEC_DEFAULT_ADC_VOLUME            (12.0f)
#define CODEC_DEFAULT_CHANNEL               (2)
#define CODEC_DEFAULT_VOLUME                (60)

/**
 * @brief Initialize codec play and record handle.
 */
esp_err_t bsp_extra_codec_init(void);

/**
 * @brief Initialize audio player task.
 */
esp_err_t bsp_extra_player_init(void);

/**
 * @brief Delete audio player task.
 */
esp_err_t bsp_extra_player_del(void);

/**
 * @brief Set player volume.
 */
esp_err_t bsp_extra_codec_volume_set(int volume, int *volume_set);

/**
 * @brief Get player volume.
 */
int bsp_extra_codec_volume_get(void);

/**
 * @brief Player set mute.
 */
esp_err_t bsp_extra_codec_mute_set(bool enable);

/**
 * @brief Stop I2S function.
 */
esp_err_t bsp_extra_codec_dev_stop(void);

/**
 * @brief Resume I2S function.
 */
esp_err_t bsp_extra_codec_dev_resume(void);

/**
 * @brief Set I2S format to codec.
 */
esp_err_t bsp_extra_codec_set_fs(uint32_t rate, uint32_t bits_cfg, i2s_slot_mode_t ch);
esp_err_t bsp_extra_codec_set_fs_play(uint32_t rate, uint32_t bits_cfg, i2s_slot_mode_t ch);

/**
 * @brief Read data from recorder.
 */
esp_err_t bsp_extra_i2s_read(void *audio_buffer, size_t len, size_t *bytes_read, uint32_t timeout_ms);

/**
 * @brief Write data to player.
 */
esp_err_t bsp_extra_i2s_write(void *audio_buffer, size_t len, size_t *bytes_written, uint32_t timeout_ms);

/**
 * @brief Initialize a file iterator instance.
 */
esp_err_t bsp_extra_file_instance_init(const char *path, file_iterator_instance_t **ret_instance);

/**
 * @brief Play audio file by index in iterator.
 */
esp_err_t bsp_extra_player_play_index(file_iterator_instance_t *instance, int index);

/**
 * @brief Play audio file by path.
 */
esp_err_t bsp_extra_player_play_file(const char *file_path);

/**
 * @brief Register callback for audio player.
 */
void bsp_extra_player_register_callback(audio_player_cb_t cb, void *user_data);

/**
 * @brief Check if file is playing.
 */
bool bsp_extra_player_is_playing_by_path(const char *file_path);
bool bsp_extra_player_is_playing_by_index(file_iterator_instance_t *instance, int index);

#ifdef __cplusplus
}
#endif