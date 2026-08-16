#include "trip_manager.h"
#include "CarData.h"
#include "esp_timer.h"
#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "drive_mode_detector.h"
#include <string.h>

static const char *TAG = "TRIP";

static uint32_t engine_off_time = 0;
static bool engine_was_off = false;
static uint32_t drive_cycle_off_time = 0;
static bool drive_cycle_was_off = false;
static bool engine_just_started = false;

static TaskHandle_t trip_task_handle = NULL;

// Локальные счётчики для статистики цикла двигателя
static uint8_t  cycle_max_speed = 0;
static float    cycle_total_speed_sum = 0.0f;
static uint32_t cycle_speed_count = 0;
static uint32_t cycle_distance_m = 0;
static uint32_t cycle_moving_sec = 0;
static uint8_t  cycle_avg_speed = 0;
static uint16_t cycle_avg_consumption_x10 = 0;

static void trip_task(void *arg) {
    TickType_t last_wake = xTaskGetTickCount();
    while (1) {
        CarData *data = CarData_Get();
        if (data) {
            CarData_Lock(10);
            uint8_t speed = (uint8_t)data->speedValue;
            uint16_t rpm = (uint16_t)data->rpmValue;
            float fuel = data->fuelValue;
            uint32_t odo = data->odoKm;
            CarData_Unlock();
            trip_manager_update(speed, rpm, fuel, odo);
        }
        vTaskDelayUntil(&last_wake, pdMS_TO_TICKS(1000));
    }
}

void trip_manager_init(void) {
    engine_off_time = 0;
    drive_cycle_off_time = 0;
    engine_just_started = false;
    xTaskCreatePinnedToCore(trip_task, "trip_task", 4096, NULL, tskIDLE_PRIORITY + 1, &trip_task_handle, 1);
    ESP_LOGI(TAG, "Trip manager initialized (task on core 1)");
}

void trip_manager_update(uint8_t speed, uint16_t rpm, float fuel, uint32_t odo) {
    CarData *data = CarData_Get();
    if (!data) return;
    CarData_Lock(10);

    // Обновляем детектор режимов движения (для котиков)
    drive_mode_detector_update(speed);

    bool engine_running = (rpm > 600);
    bool moving = (speed > 0);

    // ----- 1. Детект запуска / глушения двигателя (для цикла двигателя) -----
    if (engine_running && data->engine_last_rpm <= 600) {
        // Запуск двигателя: запоминаем стартовые значения для цикла
        data->cycle_start_fuel = fuel;
        data->cycle_start_odo = odo;
        // Сброс локальной статистики цикла
        cycle_max_speed = 0;
        cycle_total_speed_sum = 0.0f;
        cycle_speed_count = 0;
        cycle_distance_m = 0;
        cycle_moving_sec = 0;
        cycle_avg_speed = 0;
        cycle_avg_consumption_x10 = 0;
        engine_just_started = true;
        ESP_LOGI(TAG, "Engine started, cycle start fuel: %.1f, odo: %lu", fuel, odo);
    }
    if (!engine_running && data->engine_last_rpm > 600) {
        // Глушение двигателя: фиксируем итоговые средние
        if (cycle_speed_count > 0) {
            cycle_avg_speed = (uint8_t)(cycle_total_speed_sum / cycle_speed_count);
        }
        if (cycle_distance_m > 1000) {
            float fuel_used = data->cycle_start_fuel - fuel;
            if (fuel_used < 0) fuel_used = 0;
            float avg_l100km = (fuel_used / (cycle_distance_m / 1000.0f)) * 100.0f;
            cycle_avg_consumption_x10 = (uint16_t)(avg_l100km * 10.0f);
        } else {
            cycle_avg_consumption_x10 = 0;
        }
        engine_just_started = false;
        ESP_LOGI(TAG, "Engine stopped");
    }
    data->engine_last_rpm = rpm;

    // ----- 2. Обновление статистики цикла двигателя (на лету) -----
    if (engine_running) {
        // Расход топлива
        float fuel_used = data->cycle_start_fuel - fuel;
        if (fuel_used < 0) fuel_used = 0;
        data->engine_cycle_fuel_used = fuel_used;

        // Расстояние через одометр (для информации, но не для средней скорости)
        uint32_t dist_m = (odo - data->cycle_start_odo) * 1000;
        data->engine_cycle_distance_m = dist_m;

        // Время движения и накопление скорости
        if (moving) {
            cycle_moving_sec++;
            cycle_total_speed_sum += speed;
            cycle_speed_count++;
        }
        data->engine_cycle_moving_sec = cycle_moving_sec;

        // Максимальная скорость
        if (speed > cycle_max_speed) cycle_max_speed = speed;
        data->engine_cycle_max_speed = cycle_max_speed;

        // Средняя скорость (из суммы скоростей)
        if (cycle_speed_count > 0) {
            cycle_avg_speed = (uint8_t)(cycle_total_speed_sum / cycle_speed_count);
        } else {
            cycle_avg_speed = 0;
        }
        data->engine_cycle_avg_speed = cycle_avg_speed;

        // Средний расход (на лету, используем расстояние по одометру)
        if (dist_m > 1000 && fuel_used > 0.01f) {
            float avg_l100km = (fuel_used / (dist_m / 1000.0f)) * 100.0f;
            cycle_avg_consumption_x10 = (uint16_t)(avg_l100km * 10.0f);
        } else {
            cycle_avg_consumption_x10 = 0;
        }
        data->engine_cycle_avg_consumption_x10 = cycle_avg_consumption_x10;
    }

    // ----- 3. Логика автоматической поездки -----
    if (!data->force_trip_active) {
        if (engine_running && !data->trip_active) {
            data->trip_active = true;
            data->trip_start_time = esp_timer_get_time() / 1000000;
            data->trip_elapsed_sec = 0;
            data->trip_pause_sec = 0;
            data->trip_distance_m = 0;
            data->trip_fuel_liters = 0.0f;
            data->trip_max_speed = 0;
            data->trip_max_lph_x10 = 0;
            data->trip_aggressive_count = 0;
            data->trip_full_throttle_count = 0;
            data->trip_moving_sec = 0;
            data->trip_auto_stop_enabled = true;
            data->trip_start_fuel = fuel;
            data->trip_start_odo = odo;
            ESP_LOGI(TAG, "Auto trip started, fuel: %.1f, odo: %lu", fuel, odo);
        }

        if (data->trip_active) {
            data->trip_elapsed_sec++;
            if (engine_running || moving) {
                data->trip_moving_sec++;
                engine_off_time = 0;
                engine_was_off = false;
            } else {
                data->trip_pause_sec++;
                if (!engine_was_off) {
                    engine_off_time = data->trip_elapsed_sec;
                    engine_was_off = true;
                }
            }

            float fuel_used = data->trip_start_fuel - fuel;
            if (fuel_used < 0) fuel_used = 0;
            data->trip_fuel_liters = fuel_used;

            uint32_t dist_m = (odo - data->trip_start_odo) * 1000;
            data->trip_distance_m = dist_m;

            if (speed > data->trip_max_speed) data->trip_max_speed = speed;

            if (data->trip_auto_stop_enabled && engine_was_off &&
                (data->trip_elapsed_sec - engine_off_time) >= 3600) {
                data->lastTripStats.start_time = data->trip_start_time;
                data->lastTripStats.duration_sec = data->trip_elapsed_sec;
                data->lastTripStats.pause_sec = data->trip_pause_sec;
                data->lastTripStats.distance_m = data->trip_distance_m;
                data->lastTripStats.fuel_x100 = (uint16_t)(data->trip_fuel_liters * 100.0f);
                data->lastTripStats.max_speed = data->trip_max_speed;
                data->lastTripStats.moving_time_sec = data->trip_moving_sec;
                data->lastTripStats.valid = true;
                data->trip_stats_pending = true;
                data->trip_active = false;
                ESP_LOGI(TAG, "Auto trip finished (1h timeout)");
            }
        }
    }

    // ----- 4. Логика принудительной поездки -----
    if (data->force_trip_active) {
        data->trip_elapsed_sec++;
        if (engine_running || moving) {
            data->trip_moving_sec++;
            drive_cycle_off_time = 0;
            drive_cycle_was_off = false;
        } else {
            data->trip_pause_sec++;
            if (!drive_cycle_was_off) {
                drive_cycle_off_time = data->trip_elapsed_sec;
                drive_cycle_was_off = true;
            }
        }

        float fuel_used = data->trip_start_fuel - fuel;
        if (fuel_used < 0) fuel_used = 0;
        data->trip_fuel_liters = fuel_used;

        uint32_t dist_m = (odo - data->trip_start_odo) * 1000;
        data->trip_distance_m = dist_m;

        if (speed > data->trip_max_speed) data->trip_max_speed = speed;

        if (drive_cycle_was_off && (data->trip_elapsed_sec - drive_cycle_off_time) >= 36000) {
            data->lastTripStats.start_time = data->trip_start_time;
            data->lastTripStats.duration_sec = data->trip_elapsed_sec;
            data->lastTripStats.pause_sec = data->trip_pause_sec;
            data->lastTripStats.distance_m = data->trip_distance_m;
            data->lastTripStats.fuel_x100 = (uint16_t)(data->trip_fuel_liters * 100.0f);
            data->lastTripStats.max_speed = data->trip_max_speed;
            data->lastTripStats.moving_time_sec = data->trip_moving_sec;
            data->lastTripStats.valid = true;
            data->trip_stats_pending = true;
            data->force_trip_active = false;
            data->trip_active = false;
            ESP_LOGI(TAG, "Force trip finished (10h timeout)");
        }
    }

    // ----- 5. Заезды (Drive Cycles) -----
    if (engine_running && moving) {
        if (data->drive_cycle_count == 0 ||
            !data->drive_cycles[data->drive_cycle_count - 1].valid) {
            if (data->drive_cycle_count < MAX_DRIVE_CYCLES) {
                DriveCycle *dc = &data->drive_cycles[data->drive_cycle_count];
                dc->start_time = esp_timer_get_time() / 1000000;
                dc->duration_sec = 0;
                dc->distance_m = 0;
                dc->fuel_x100 = 0;
                dc->max_speed = 0;
                dc->max_lph_x100 = 0;
                dc->aggressive_count = 0;
                dc->full_throttle_count = 0;
                dc->moving_time_sec = 0;
                dc->valid = true;
                data->drive_cycle_count++;
                ESP_LOGI(TAG, "Drive cycle %d started", data->drive_cycle_count);
            }
        }
        if (data->drive_cycle_count > 0) {
            DriveCycle *dc = &data->drive_cycles[data->drive_cycle_count - 1];
            dc->duration_sec++;
            dc->moving_time_sec++;
            if (speed > 0) dc->distance_m += (uint32_t)(speed / 3.6f);
            if (data->lphValue > 0) dc->fuel_x100 += (uint16_t)(data->lphValue / 36.0f);
            if (speed > dc->max_speed) dc->max_speed = speed;
        }
        drive_cycle_off_time = 0;
        drive_cycle_was_off = false;
    } else if (!engine_running && !moving) {
        if (data->drive_cycle_count > 0 &&
            data->drive_cycles[data->drive_cycle_count - 1].valid) {
            if (!drive_cycle_was_off) {
                drive_cycle_off_time = esp_timer_get_time() / 1000000;
                drive_cycle_was_off = true;
            }
            if ((esp_timer_get_time() / 1000000 - drive_cycle_off_time) > 600) {
                DriveCycle *dc = &data->drive_cycles[data->drive_cycle_count - 1];
                dc->end_time = esp_timer_get_time() / 1000000;
                dc->valid = false;
                ESP_LOGI(TAG, "Drive cycle finished");
            }
        }
    }

    CarData_Unlock();
}

void trip_manager_manual_stop(void) {
    CarData *data = CarData_Get();
    if (!data) return;
    CarData_Lock(10);
    if (data->trip_active && !data->force_trip_active) {
        data->lastTripStats.start_time = data->trip_start_time;
        data->lastTripStats.duration_sec = data->trip_elapsed_sec;
        data->lastTripStats.pause_sec = data->trip_pause_sec;
        data->lastTripStats.distance_m = data->trip_distance_m;
        data->lastTripStats.fuel_x100 = (uint16_t)(data->trip_fuel_liters * 100.0f);
        data->lastTripStats.max_speed = data->trip_max_speed;
        data->lastTripStats.moving_time_sec = data->trip_moving_sec;
        data->lastTripStats.valid = true;
        data->trip_stats_pending = true;
        data->trip_active = false;
        data->trip_auto_stop_enabled = false;
        ESP_LOGI(TAG, "Manual trip stop");
    }
    CarData_Unlock();
}

void trip_manager_force_start(void) {
    CarData *data = CarData_Get();
    if (!data) return;
    CarData_Lock(10);
    if (!data->force_trip_active) {
        data->force_trip_active = true;
        data->trip_active = false;
        data->trip_start_time = esp_timer_get_time() / 1000000;
        data->trip_elapsed_sec = 0;
        data->trip_pause_sec = 0;
        data->trip_distance_m = 0;
        data->trip_fuel_liters = 0.0f;
        data->trip_max_speed = 0;
        data->trip_moving_sec = 0;
        data->trip_start_fuel = data->fuelValue;
        data->trip_start_odo = data->odoKm;
        ESP_LOGI(TAG, "Force trip started, fuel: %.1f, odo: %lu", data->trip_start_fuel, data->trip_start_odo);
    }
    CarData_Unlock();
}

void trip_manager_force_stop(void) {
    CarData *data = CarData_Get();
    if (!data) return;
    CarData_Lock(10);
    if (data->force_trip_active) {
        data->lastTripStats.start_time = data->trip_start_time;
        data->lastTripStats.duration_sec = data->trip_elapsed_sec;
        data->lastTripStats.pause_sec = data->trip_pause_sec;
        data->lastTripStats.distance_m = data->trip_distance_m;
        data->lastTripStats.fuel_x100 = (uint16_t)(data->trip_fuel_liters * 100.0f);
        data->lastTripStats.max_speed = data->trip_max_speed;
        data->lastTripStats.moving_time_sec = data->trip_moving_sec;
        data->lastTripStats.valid = true;
        data->trip_stats_pending = true;
        data->force_trip_active = false;
        ESP_LOGI(TAG, "Force trip stopped");
    }
    CarData_Unlock();
}

const TripStats* trip_manager_get_last_stats(void) {
    CarData *data = CarData_Get();
    if (data && data->lastTripStats.valid) return &data->lastTripStats;
    return NULL;
}
uint8_t trip_manager_get_drive_cycle_count(void) {
    CarData *data = CarData_Get();
    return data ? data->drive_cycle_count : 0;
}
const DriveCycle* trip_manager_get_drive_cycles(void) {
    CarData *data = CarData_Get();
    return data ? data->drive_cycles : NULL;
}
uint8_t trip_manager_get_engine_max_speed(void) {
    CarData *data = CarData_Get();
    return data ? data->engine_cycle_max_speed : 0;
}
uint8_t trip_manager_get_engine_avg_speed(void) {
    CarData *data = CarData_Get();
    return data ? data->engine_cycle_avg_speed : 0;
}
uint16_t trip_manager_get_engine_avg_consumption_x10(void) {
    CarData *data = CarData_Get();
    return data ? data->engine_cycle_avg_consumption_x10 : 0;
}
bool trip_manager_is_engine_cycle_valid(void) {
    CarData *data = CarData_Get();
    return data ? data->engine_cycle_valid : false;
}