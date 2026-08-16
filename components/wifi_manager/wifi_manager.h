#ifndef WIFI_MANAGER_H
#define WIFI_MANAGER_H

#include "esp_err.h"
#include <stdbool.h>

#ifdef __cplusplus
extern "C" {
#endif

esp_err_t wifi_manager_init(void);

/**
 * @brief Подключиться к сети с полным циклом отключения/перезапуска Wi‑Fi.
 */
esp_err_t wifi_manager_connect(const char *ssid, const char *password);

/**
 * @brief Быстрое подключение к сети, предполагая, что Wi‑Fi уже запущен и
 *        не подключён (используется внутри цикла поиска).
 */
esp_err_t wifi_manager_connect_direct(const char *ssid, const char *password);

const char* wifi_manager_get_ip(void);
bool wifi_manager_is_connected(void);
esp_err_t wifi_manager_disconnect(void);
esp_err_t wifi_manager_wait_disconnected(uint32_t timeout_ms);

#ifdef __cplusplus
}
#endif

#endif