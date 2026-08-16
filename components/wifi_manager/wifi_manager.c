#include "wifi_manager.h"
#include <string.h>
#include <stdio.h>
#include "freertos/FreeRTOS.h"
#include "freertos/event_groups.h"
#include "esp_wifi.h"
#include "esp_event.h"
#include "esp_log.h"
#include "esp_netif.h"

static const char *TAG = "WIFI_MANAGER";

#define WIFI_CONNECTED_BIT   BIT0
#define WIFI_FAIL_BIT        BIT1
#define WIFI_STARTED_BIT     BIT2

EventGroupHandle_t wifi_event_group = NULL;   // <-- публичная
static EventGroupHandle_t s_wifi_event_group;
static char s_ip_address[16] = "0.0.0.0";
static bool s_connected = false;
static bool s_initialized = false;
static bool s_wifi_started = false;

static void event_handler(void* arg, esp_event_base_t event_base,
                          int32_t event_id, void* event_data)
{
    if (event_base == WIFI_EVENT) {
        if (event_id == WIFI_EVENT_STA_START) {
            xEventGroupSetBits(s_wifi_event_group, WIFI_STARTED_BIT);
        } else if (event_id == WIFI_EVENT_STA_DISCONNECTED) {
            ESP_LOGW(TAG, "Wi‑Fi disconnected");
            s_connected = false;
            strcpy(s_ip_address, "0.0.0.0");
            xEventGroupClearBits(s_wifi_event_group, WIFI_CONNECTED_BIT);
        }
    } else if (event_base == IP_EVENT && event_id == IP_EVENT_STA_GOT_IP) {
        ip_event_got_ip_t* event = (ip_event_got_ip_t*) event_data;
        snprintf(s_ip_address, sizeof(s_ip_address), IPSTR, IP2STR(&event->ip_info.ip));
        ESP_LOGI(TAG, "Got IP: %s", s_ip_address);
        s_connected = true;
        xEventGroupSetBits(s_wifi_event_group, WIFI_CONNECTED_BIT);
    }
}

const char* wifi_manager_get_ip(void) {
    return s_ip_address;
}

bool wifi_manager_is_connected(void) {
    return s_connected;
}

esp_err_t wifi_manager_disconnect(void) {
    if (!s_connected) {
        return ESP_OK;
    }
    esp_err_t err = esp_wifi_disconnect();
    if (err == ESP_OK) {
        EventBits_t bits = xEventGroupWaitBits(s_wifi_event_group,
                WIFI_CONNECTED_BIT,
                pdFALSE,
                pdTRUE,
                pdMS_TO_TICKS(5000));
        if (!(bits & WIFI_CONNECTED_BIT)) {
            ESP_LOGI(TAG, "Disconnected successfully");
            s_connected = false;
        }
    }
    return err;
}

esp_err_t wifi_manager_wait_disconnected(uint32_t timeout_ms) {
    EventBits_t bits = xEventGroupWaitBits(s_wifi_event_group,
            WIFI_CONNECTED_BIT,
            pdTRUE,
            pdFALSE,
            pdMS_TO_TICKS(timeout_ms));
    if (bits & WIFI_CONNECTED_BIT) {
        return ESP_ERR_TIMEOUT;
    }
    return ESP_OK;
}

esp_err_t wifi_manager_init(void)
{
    if (s_initialized) {
        return ESP_OK;
    }
    ESP_ERROR_CHECK(esp_netif_init());
    ESP_ERROR_CHECK(esp_event_loop_create_default());
    esp_netif_create_default_wifi_sta();

    wifi_init_config_t cfg = WIFI_INIT_CONFIG_DEFAULT();
    ESP_ERROR_CHECK(esp_wifi_init(&cfg));

    s_wifi_event_group = xEventGroupCreate();
    wifi_event_group = s_wifi_event_group;     // делаем публичной

    ESP_ERROR_CHECK(esp_event_handler_register(WIFI_EVENT, ESP_EVENT_ANY_ID, &event_handler, NULL));
    ESP_ERROR_CHECK(esp_event_handler_register(IP_EVENT, IP_EVENT_STA_GOT_IP, &event_handler, NULL));

    s_initialized = true;
    return ESP_OK;
}

static esp_err_t _connect_internal(const char *ssid, const char *password)
{
    if (!ssid || !password) return ESP_ERR_INVALID_ARG;

    wifi_config_t wifi_config = {
        .sta = {
            .threshold.authmode = WIFI_AUTH_WPA2_PSK,
        },
    };
    snprintf((char*)wifi_config.sta.ssid, sizeof(wifi_config.sta.ssid), "%s", ssid);
    snprintf((char*)wifi_config.sta.password, sizeof(wifi_config.sta.password), "%s", password);

    ESP_ERROR_CHECK(esp_wifi_set_mode(WIFI_MODE_STA));
    ESP_ERROR_CHECK(esp_wifi_set_config(WIFI_IF_STA, &wifi_config));
    ESP_ERROR_CHECK(esp_wifi_connect());

    ESP_LOGI(TAG, "Connecting to %s...", ssid);

    EventBits_t bits = xEventGroupWaitBits(s_wifi_event_group,
            WIFI_CONNECTED_BIT | WIFI_FAIL_BIT,
            pdFALSE,
            pdFALSE,
            pdMS_TO_TICKS(15000));

    if (bits & WIFI_CONNECTED_BIT) {
        ESP_LOGI(TAG, "Connected to %s", ssid);
        return ESP_OK;
    }
    ESP_LOGW(TAG, "Failed to connect to %s", ssid);
    return ESP_FAIL;
}

esp_err_t wifi_manager_connect(const char *ssid, const char *password)
{
    if (!s_wifi_started) {
        esp_err_t err = esp_wifi_start();
        if (err != ESP_OK) {
            ESP_LOGE(TAG, "esp_wifi_start failed: 0x%x", err);
            return err;
        }
        EventBits_t bits = xEventGroupWaitBits(s_wifi_event_group,
                WIFI_STARTED_BIT,
                pdTRUE,
                pdFALSE,
                pdMS_TO_TICKS(5000));
        if (!(bits & WIFI_STARTED_BIT)) {
            ESP_LOGE(TAG, "Wi‑Fi start timeout");
            return ESP_ERR_TIMEOUT;
        }
        s_wifi_started = true;
        vTaskDelay(pdMS_TO_TICKS(100));
    }

    wifi_manager_disconnect();
    vTaskDelay(pdMS_TO_TICKS(500));
    wifi_manager_wait_disconnected(3000);
    return _connect_internal(ssid, password);
}

esp_err_t wifi_manager_connect_direct(const char *ssid, const char *password)
{
    return _connect_internal(ssid, password);
}