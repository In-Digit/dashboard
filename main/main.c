#include <stdio.h>
#include <string.h>
#include <math.h>
#include <time.h>
#include <sys/time.h>

#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "freertos/semphr.h"
#include "esp_log.h"
#include "nvs_flash.h"
#include "nvs.h"
#include "esp_timer.h"
#include "esp_wifi.h"
#include "esp_netif.h"
#include "esp_event.h"

#include "lvgl.h"
#include "bsp/esp-bsp.h"
#include "bsp/display.h"
#include "bsp_board_extra.h"

#include "CarData.h"
#include "config_manager.h"
#include "rx8025_rtc.h"
#include "brightness_controller.h"
#include "stream_receiver.h"
#include "dashboard_view_model.h"
#include "clock_view_model.h"
#include "screensaver.h"
#include "ui_mainScreen.h"
#include "fuel_pullup_panel.h"
#include "sound_player.h"
#include "drive_mode_detector.h"
#include "trip_manager.h"
#include "wifi_manager.h"
#include "ntp_sync.h"
#include "ftp_server.h"
#include "ui.h"
#include "climate_pullup_panel.h"
#include "event_sound.h"


static const char *TAG = "FIONA";

static TaskHandle_t internet_search_task_handle = NULL;
static volatile bool internet_search_cancel = false;

void save_volume_to_nvs(uint8_t vol) {
    nvs_handle_t handle;
    if (nvs_open("storage", NVS_READWRITE, &handle) == ESP_OK) {
        nvs_set_u8(handle, "volume", vol);
        nvs_commit(handle);
        nvs_close(handle);
    }
}

static void on_refuel_screen_loaded(lv_event_t *e)
{
    stream_freeze();
    extern void refuel_reset_state(void);
    refuel_reset_state();
}

static void on_refuel_screen_unloaded(lv_event_t *e)
{
    stream_unfreeze();
}

static void gui_init_task(void *arg)
{
    SemaphoreHandle_t saver_ready = (SemaphoreHandle_t)arg;

    screensaver_create();
    lv_screen_load(screensaver_get_screen());
    screensaver_set_status("Запуск системы...");

    if (ui_Screen_ScreenReFuel) {
        lv_obj_add_event_cb(ui_Screen_ScreenReFuel, on_refuel_screen_loaded,
                            LV_EVENT_SCREEN_LOADED, NULL);
        lv_obj_add_event_cb(ui_Screen_ScreenReFuel, on_refuel_screen_unloaded,
                            LV_EVENT_SCREEN_UNLOADED, NULL);
        extern lv_obj_t * ui_ScreenReFuel_Keyboard_Keyboard1;
        if (ui_ScreenReFuel_Keyboard_Keyboard1) {
            lv_obj_add_event_cb(ui_ScreenReFuel_Keyboard_Keyboard1,
                                ui_event_keyboard_ready, LV_EVENT_READY, NULL);
        }
    }

    fuel_pullup_panel_create();
    clock_view_model_init();
    climate_pullup_panel_create();

    if (saver_ready) {
        xSemaphoreGive(saver_ready);
    }
}

static void on_gateway_connected(void *arg)
{
    screensaver_set_status("Шлюз подключён");

    if (ui_mainScreen == NULL) {
        ui_mainScreen_screen_init();
    }

    if (ui_mainScreen) {
        lv_screen_load_anim(ui_mainScreen, LV_SCR_LOAD_ANIM_FADE_ON, 300, 0, false);
    }

    brightness_controller_init();
    dashboard_view_model_init();
    stream_request_day_stats();

    event_sound_play_important(0);

    fiona_set_image_wifi(false);
    fiona_set_image_server(false);

    set_status_text("Связь установлена");
}

void stream_on_connected_cb(void)
{
    lv_async_call(on_gateway_connected, NULL);
}

/* ================================================================
 *  Задача циклического поиска интернет‑сетей (ядро 1)
 * ================================================================ */
static void internet_search_task(void *arg)
{
    const char *networks[][2] = {
        {"Tri-Al(m)", "Ford-Fiona"},
        {"Tri-AL", "Aq1Sw2De3Fr4"}
    };
    const int num_networks = 2;
    const int max_attempts_per_network = 3;

    for (int net = 0; net < num_networks && !internet_search_cancel; net++) {
        for (int attempt = 1; attempt <= max_attempts_per_network && !internet_search_cancel; attempt++) {
            char msg[64];
            snprintf(msg, sizeof(msg), "Поиск %s %d/%d...", networks[net][0], attempt, max_attempts_per_network);
            set_status_text(msg);

            // Жёсткий перезапуск Wi‑Fi
            esp_wifi_stop();
            vTaskDelay(pdMS_TO_TICKS(500));

            extern EventGroupHandle_t wifi_event_group;
            xEventGroupClearBits(wifi_event_group, BIT2);  // WIFI_STARTED_BIT
            esp_wifi_start();
            EventBits_t bits = xEventGroupWaitBits(wifi_event_group,
                    BIT2,    // WIFI_STARTED_BIT
                    pdTRUE,  // очистить после выхода
                    pdFALSE,
                    pdMS_TO_TICKS(5000));
            if (!(bits & BIT2)) {
                set_status_text("Ошибка запуска Wi‑Fi");
                continue;
            }

            vTaskDelay(pdMS_TO_TICKS(1000));

            esp_wifi_disconnect();
            vTaskDelay(pdMS_TO_TICKS(500));

            esp_err_t ret = wifi_manager_connect_direct(networks[net][0], networks[net][1]);
            if (ret == ESP_OK && wifi_manager_is_connected()) {
                snprintf(msg, sizeof(msg), "%s: %s", networks[net][0], wifi_manager_get_ip());
                set_status_text(msg);
                if (ntp_sync_request() == ESP_OK) {
                    set_status_text("Время синхронизировано");
                }
                break;
            } else {
                snprintf(msg, sizeof(msg), "%s не найдена", networks[net][0]);
                set_status_text(msg);
            }

            if (attempt < max_attempts_per_network) {
                for (int i = 0; i < 100 && !internet_search_cancel; i++) {
                    vTaskDelay(pdMS_TO_TICKS(100));
                }
            }
        }
        if (wifi_manager_is_connected()) break;
    }

    if (!wifi_manager_is_connected() && !internet_search_cancel) {
        set_status_text("Нет интернета");
    }

    internet_search_task_handle = NULL;
    vTaskDelete(NULL);
}

/* ================================================================
 *  Переключение интернет-режима (вызывается из UI)
 * ================================================================ */
void toggle_internet_mode(void)
{
    CarData *data = CarData_Get();
    if (!data) return;

    if (!data->internet_mode_active) {
        /* ---------- Вход в интернет ---------- */
        data->internet_mode_active = true;
        fiona_set_image_wifi(true);

        stream_receiver_stop();

        wifi_manager_disconnect();
        wifi_manager_wait_disconnected(5000);

        internet_search_cancel = false;
        xTaskCreatePinnedToCore(internet_search_task, "inet_search", 4096, NULL, 1,
                                &internet_search_task_handle, 1);
        event_sound_play(30);
    } else {
        /* ---------- Возврат к шлюзу ---------- */
        data->internet_mode_active = false;
        fiona_set_image_wifi(false);

        if (internet_search_task_handle) {
            internet_search_cancel = true;
            while (internet_search_task_handle) {
                vTaskDelay(pdMS_TO_TICKS(100));
            }
        }
        event_sound_play(31);
        wifi_manager_disconnect();
        wifi_manager_wait_disconnected(5000);

        if (wifi_manager_connect("Gateway", "Ford-Fiona") == ESP_OK) {
            char msg[64];
            snprintf(msg, sizeof(msg), "Gateway: %s", wifi_manager_get_ip());
            set_status_text(msg);
        } else {
            esp_wifi_stop();
            vTaskDelay(pdMS_TO_TICKS(500));
            esp_wifi_start();
            vTaskDelay(pdMS_TO_TICKS(5000));
            wifi_manager_connect("Gateway", "Ford-Fiona");
            set_status_text("Gateway переподключён");
        }

        stream_receiver_start();
    }
}

/* ================================================================
 *  Управление FTP-сервером (независимо от интернета)
 * ================================================================ */
void toggle_ftp_server(void)
{
    CarData *data = CarData_Get();
    if (!data) return;

    if (!data->ftp_server_active) {
        ftp_server_start();
        data->ftp_server_active = true;
        fiona_set_image_server(true);
        event_sound_play(32);
    } else {
        ftp_server_stop();
        data->ftp_server_active = false;
        fiona_set_image_server(false);
        event_sound_play(33);
    }
}

/* ================================================================
 *  Подключение к Gateway при старте
 * ================================================================ */
static void wifi_connect_to_gateway(void)
{
    ESP_LOGI(TAG, "Подключаюсь к Gateway...");
    wifi_manager_connect("Gateway", "Ford-Fiona");
    ESP_LOGI(TAG, "Wi‑Fi готов");
}

/* ================================================================
 *  Задача инициализации периферии (ядро 1)
 * ================================================================ */
static void task_init_periphery(void *arg)
{
    SemaphoreHandle_t saver_ready = (SemaphoreHandle_t)arg;

    if (xSemaphoreTake(saver_ready, pdMS_TO_TICKS(10000)) != pdTRUE) {
        ESP_LOGE(TAG, "Заставка не готова, продолжаем без неё");
    }

    /* --- Аудиокодек --- */
    screensaver_set_status("Запуск аудиокодека...");
    esp_err_t ret = bsp_extra_codec_init();
    if (ret != ESP_OK) {
        ESP_LOGW(TAG, "Аудиокодек не инициализирован");
    }

    sound_player_init();
        // Загрузка сохранённой громкости
    nvs_handle_t handle;
    if (nvs_open("storage", NVS_READONLY, &handle) == ESP_OK) {
        uint8_t saved_vol;
        if (nvs_get_u8(handle, "volume", &saved_vol) == ESP_OK) {
            sound_player_set_volume(saved_vol);
            ESP_LOGI(TAG, "Restored volume from NVS: %d", saved_vol);
        }
        nvs_close(handle);
    }
    ESP_LOGI(TAG, "Звуковой плеер инициализирован");

    drive_mode_detector_init();
    ESP_LOGI(TAG, "Детектор режимов движения инициализирован");

    /* --- CarData --- */
    screensaver_set_status("Загрузка CarData...");
    if (!CarData_Init()) {
        ESP_LOGE(TAG, "Ошибка CarData_Init");
        vTaskDelete(NULL);
        return;
    }
    CarData *data = CarData_Get();
    if (data) {
        if (!config_load_from_sd(data)) {
            ESP_LOGI(TAG, "Конфиг с SD не загружен, используются умолчания");
        }
    }

    /* --- RTC --- */
    screensaver_set_status("Инициализация RTC...");
    if (rtc_init() == ESP_OK) {
        // Установить часовой пояс ДО работы со временем
        setenv("TZ", "MSK-3", 1);   // Москва UTC+3
        tzset();
        ESP_LOGI(TAG, "Timezone set to MSK-3");

        rtc_time_t rtc_time;
        if (rtc_get_time(&rtc_time) == ESP_OK) {
            struct tm tm = {0};
            tm.tm_year = rtc_time.year - 1900;
            tm.tm_mon  = rtc_time.mon - 1;
            tm.tm_mday = rtc_time.day;
            tm.tm_hour = rtc_time.hour;
            tm.tm_min  = rtc_time.min;
            tm.tm_sec  = rtc_time.sec;
            time_t rtc_unix = mktime(&tm);  // теперь mktime знает про UTC+3
            if (rtc_unix > 0) {
                struct timeval tv;
                tv.tv_sec = rtc_unix;
                tv.tv_usec = 0;
                settimeofday(&tv, NULL);
                ESP_LOGI(TAG, "Системное время восстановлено от RTC");
            }
        }
    }
    /* --- Wi‑Fi инициализация (один раз) --- */
    screensaver_set_status("Инициализация Wi‑Fi...");
    wifi_manager_init();

    /* --- Подключение к шлюзу --- */
    screensaver_set_status("Подключение к Gateway...");
    wifi_connect_to_gateway();

    /* --- Стрим‑менеджер --- */
    screensaver_set_status("Запуск стрим‑менеджера...");
    stream_set_on_connected_callback(stream_on_connected_cb);
    stream_receiver_init();

    trip_manager_init();
    ESP_LOGI(TAG, "Менеджер поездок запущен");

    ESP_LOGI(TAG, "Инициализация периферии завершена");
    screensaver_set_status("Ожидание данных от шлюза...");

    vTaskDelete(NULL);
}

void app_main(void)
{
    esp_err_t ret = nvs_flash_init();
    if (ret == ESP_ERR_NVS_NO_FREE_PAGES || ret == ESP_ERR_NVS_NEW_VERSION_FOUND) {
        ESP_ERROR_CHECK(nvs_flash_erase());
        ret = nvs_flash_init();
    }
    ESP_ERROR_CHECK(ret);

    bsp_spiffs_mount();
    bsp_sdcard_mount();

    lvgl_port_cfg_t lvgl_cfg = ESP_LVGL_PORT_INIT_CONFIG();
    lvgl_cfg.task_stack = 10240;

    bsp_display_cfg_t cfg = {
        .lvgl_port_cfg = lvgl_cfg,
        .buffer_size = 1024 * 600,
        .double_buffer = BSP_LCD_DRAW_BUFF_DOUBLE,
        .flags = {
            .buff_dma = false,
            .buff_spiram = true,
            .sw_rotate = true
        }
    };
    bsp_display_start_with_config(&cfg);
    bsp_display_backlight_on();

    SemaphoreHandle_t saver_ready = xSemaphoreCreateBinary();
    if (saver_ready == NULL) {
        ESP_LOGE(TAG, "Не удалось создать семафор");
        return;
    }

    lv_async_call((lv_async_cb_t)gui_init_task, saver_ready);

    #define STACK_INIT_PERIPH   (8192)
    xTaskCreatePinnedToCore(
        task_init_periphery,
        "init_periph",
        STACK_INIT_PERIPH,
        saver_ready,
        tskIDLE_PRIORITY + 2,
        NULL,
        1
    );

    while (1) {
        vTaskDelay(pdMS_TO_TICKS(1000));
    }
}