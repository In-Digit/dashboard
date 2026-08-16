#ifndef DRIVE_MODE_DETECTOR_H
#define DRIVE_MODE_DETECTOR_H

#include <stdint.h>
#include <stdbool.h>

#ifdef __cplusplus
extern "C" {
#endif

/**
 * @brief Инициализировать детектор (вызывается один раз при старте).
 */
void drive_mode_detector_init(void);

/**
 * @brief Скармливаем текущую скорость (км/ч). Должна вызываться периодически,
 *        например из sync_timer_cb (50 мс).
 * @param speed Текущая скорость, 0..255 км/ч.
 */
void drive_mode_detector_update(uint8_t speed);

/**
 * @brief Получить текущий вычисленный режим движения.
 * @return 1 = Normal, 2 = City (пробка), 3 = Highway (трасса).
 */
uint8_t drive_mode_detector_get_mode(void);

/**
 * @brief Проверить, активен ли сейчас агрессивный стиль вождения.
 * @return true, если за последние 15 секунд был резкий разгон.
 */
bool drive_mode_detector_is_aggressive(void);

/**
 * @brief Проверить, нужно ли показывать дополнительную «магистральную» подложку скорости.
 * @return true, если скорость > 100 км/ч держится более 2 минут.
 */
bool drive_mode_detector_is_highway_speed(void);

#ifdef __cplusplus
}
#endif

#endif