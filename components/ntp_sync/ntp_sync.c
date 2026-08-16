#include "ntp_sync.h"
#include "rx8025_rtc.h"
#include "esp_log.h"
#include "esp_sntp.h"
#include <time.h>
#include <sys/time.h>
#include <stdbool.h>
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

static const char *TAG = "NTP_SYNC";
static bool sntp_initialized = false;
static volatile bool s_time_synced = false;

static void time_sync_notification_cb(struct timeval *tv) {
    ESP_LOGI(TAG, "Time synchronized via NTP");
    s_time_synced = true;
    time_t now = tv->tv_sec;
    struct tm *lt = localtime(&now);
    if (lt) {
        rtc_time_t rtc_time;
        rtc_time.year = lt->tm_year + 1900;
        rtc_time.mon  = lt->tm_mon + 1;
        rtc_time.day  = lt->tm_mday;
        rtc_time.hour = lt->tm_hour;
        rtc_time.min  = lt->tm_min;
        rtc_time.sec  = lt->tm_sec;
        rtc_set_time(&rtc_time);
    }
}

esp_err_t ntp_sync_request(void) {
    if (!sntp_initialized) {
        sntp_initialized = true;
        esp_sntp_setoperatingmode(SNTP_OPMODE_POLL);
        esp_sntp_setservername(0, "pool.ntp.org");
        sntp_set_time_sync_notification_cb(time_sync_notification_cb);
        esp_sntp_init();
    } else {
        // Если NTP уже был инициализирован, сбрасываем флаг для нового ожидания
        s_time_synced = false;
        // Принудительный запрос синхронизации
        sntp_restart();
    }

    // Ждём установки флага синхронизации, но не более 15 секунд
    int retry = 0;
    while (!s_time_synced && retry < 150) {
        vTaskDelay(pdMS_TO_TICKS(100));
        retry++;
    }

    if (s_time_synced) {
        ESP_LOGI(TAG, "NTP sync completed successfully");
        return ESP_OK;
    }

    ESP_LOGW(TAG, "NTP sync failed or timed out");
    return ESP_FAIL;
}