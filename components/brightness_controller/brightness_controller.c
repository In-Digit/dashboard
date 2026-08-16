#include "brightness_controller.h"
#include "CarData.h"
#include "bsp/display.h"
#include "esp_adc/adc_oneshot.h"
#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include <math.h>

static const char *TAG = "BRIGHTNESS";
static adc_oneshot_unit_handle_t adc_handle = NULL;
static float smooth_light = 0.0f;
static uint8_t last_set_brightness = 255;
static bool paused = false;

void brightness_controller_pause(void) {
    paused = true;
    ESP_LOGI(TAG, "Brightness paused");
}

void brightness_controller_resume(void) {
    paused = false;
    ESP_LOGI(TAG, "Brightness resumed");
}

static void brightness_task(void *arg) {
    while (1) {
        if (paused) {
            vTaskDelay(pdMS_TO_TICKS(200));
            continue;
        }

        // Чтение ADC
        int raw = 0;
        if (adc_oneshot_read(adc_handle, ADC_CHANNEL_4, &raw) != ESP_OK) {
            vTaskDelay(pdMS_TO_TICKS(200));
            continue;
        }

        // Сглаживание
        smooth_light = smooth_light + 0.2f * ((float)raw - smooth_light);

        // Загрузка порогов из CarData
        CarData *data = CarData_Get();
        if (!data) {
            vTaskDelay(pdMS_TO_TICKS(200));
            continue;
        }
        if (!CarData_Lock(10)) {
            vTaskDelay(pdMS_TO_TICKS(200));
            continue;
        }

        uint8_t max_brightness = data->backlight_brightness;
        uint8_t min_brightness = data->backlight_min_brightness;
        int dark_thr = data->light_threshold_dark;
        int bright_thr = data->light_threshold_bright;
        CarData_Unlock();

        // Вычисление яркости
        uint8_t new_duty;
        if (dark_thr < bright_thr) {
            if (smooth_light <= (float)dark_thr) {
                new_duty = min_brightness;
            } else if (smooth_light >= (float)bright_thr) {
                new_duty = max_brightness;
            } else {
                float norm = (smooth_light - (float)dark_thr) / (float)(bright_thr - dark_thr);
                new_duty = min_brightness + (uint8_t)((max_brightness - min_brightness) * powf(norm, 0.5f));
            }
        } else {
            float norm = smooth_light / 4095.0f;
            new_duty = min_brightness + (uint8_t)((max_brightness - min_brightness) * powf(norm, 0.5f));
        }

        if (new_duty > 100) new_duty = 100;
        if (new_duty < min_brightness) new_duty = min_brightness;

        if (new_duty != last_set_brightness) {
            bsp_display_brightness_set(new_duty);
            last_set_brightness = new_duty;
        }

        vTaskDelay(pdMS_TO_TICKS(200));
    }
}

void brightness_controller_init(void) {
    adc_oneshot_unit_init_cfg_t init_cfg = {
        .unit_id = ADC_UNIT_1,
        .clk_src = ADC_DIGI_CLK_SRC_DEFAULT,
        .ulp_mode = ADC_ULP_MODE_DISABLE
    };
    ESP_ERROR_CHECK(adc_oneshot_new_unit(&init_cfg, &adc_handle));

    adc_oneshot_chan_cfg_t chan_cfg = {
        .bitwidth = ADC_BITWIDTH_DEFAULT,
        .atten = ADC_ATTEN_DB_12
    };
    ESP_ERROR_CHECK(adc_oneshot_config_channel(adc_handle, ADC_CHANNEL_4, &chan_cfg));

    int initial_raw = 0;
    adc_oneshot_read(adc_handle, ADC_CHANNEL_4, &initial_raw);
    smooth_light = (float)initial_raw;

    xTaskCreatePinnedToCore(brightness_task, "brightness", 4096, NULL, 1, NULL, 1);
    ESP_LOGI(TAG, "Brightness controller started on CPU1 (stack 4096)");
}