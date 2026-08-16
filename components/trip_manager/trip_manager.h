// trip_manager.h

#ifndef TRIP_MANAGER_H
#define TRIP_MANAGER_H

#include <stdint.h>
#include <stdbool.h>
#include "CarData.h"

#ifdef __cplusplus
extern "C" {
#endif

/**
 * @brief Инициализировать менеджер поездок (запускает задачу).
 */
void trip_manager_init(void);

/**
 * @brief Основное обновление (вызывается из задачи trip_task каждую секунду).
 * @param speed Текущая скорость, км/ч.
 * @param rpm   Текущие обороты двигателя.
 * @param fuel  Текущий остаток топлива (из стрима), литры.
 * @param odo   Текущий полный одометр, км.
 */
void trip_manager_update(uint8_t speed, uint16_t rpm, float fuel, uint32_t odo);

/**
 * @brief Ручное завершение автоматической поездки.
 */
void trip_manager_manual_stop(void);

/**
 * @brief Запустить принудительную поездку.
 */
void trip_manager_force_start(void);

/**
 * @brief Остановить принудительную поездку.
 */
void trip_manager_force_stop(void);

/* Геттеры статистики */
const TripStats* trip_manager_get_last_stats(void);
uint8_t trip_manager_get_drive_cycle_count(void);
const DriveCycle* trip_manager_get_drive_cycles(void);
uint8_t  trip_manager_get_engine_max_speed(void);
uint8_t  trip_manager_get_engine_avg_speed(void);
uint16_t trip_manager_get_engine_avg_consumption_x10(void);
bool     trip_manager_is_engine_cycle_valid(void);

#ifdef __cplusplus
}
#endif

#endif