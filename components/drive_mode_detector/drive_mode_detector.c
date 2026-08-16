#include "drive_mode_detector.h"
#include "esp_timer.h"
#include <string.h>

/* ---------------------- Параметры алгоритмов ---------------------- */
#define RING_BUF_SIZE       120        // 120 записей = 2 минуты (при шаге 1 сек)
#define MICRO_DIST_THRESH   20         // метров – максимальная длина микро‑перебежки
#define MICRO_TIME_THRESH   4          // секунд – максимальное время микро‑перебежки
#define MICRO_COUNT_THRESH  3          // количество микро‑перебежек за 90 сек для срабатывания "Пробки"
#define AVG_SPEED_CITY      25         // км/ч – средняя скорость ниже этого подтверждает пробку
#define AVG_SPEED_HW_CITY   80         // км/ч – для определения трассы (средняя > этого)
#define HW_SPEED            100        // км/ч – порог "магистрали"
#define HW_DURATION         120        // секунд – минимальное удержание > HW_SPEED
#define AGGRESSIVE_DELTA    15         // км/ч – прирост за 1 секунду для агрессии
#define AGGRESSIVE_TIMEOUT  15         // секунд – время показа агрессии после последнего события
#define MODE_HYSTERESIS     10         // секунд – удержание нового режима перед фиксацией

/* ---------------------- Внутренние структуры ---------------------- */
typedef struct {
    uint32_t timestamp;   // время (мс)
    uint8_t  speed;       // км/ч
} speed_sample_t;

typedef struct {
    uint32_t timestamp;   // время (мс) события
    bool     is_micro;    // true = микро‑перебежка
} micro_event_t;

/* ---------------------- Глобальные переменные ---------------------- */
static speed_sample_t ring_buf[RING_BUF_SIZE];
static int ring_write = 0;               // индекс следующей записи
static uint32_t last_second_tick = 0;    // время последней фиксации секунды
static uint32_t speed_accumulator = 0;   // накопитель скорости за текущую секунду
static int speed_samples_in_sec = 0;

static micro_event_t micro_events[90];   // кольцо событий за 90 секунд
static int micro_write = 0;

static bool prev_moving = true;          // двигались ли на предыдущем шаге
static float segment_dist = 0.0f;        // пройденный путь текущего отрезка (в метрах)
static uint32_t segment_start_time = 0;  // время начала отрезка

static uint32_t aggressive_last_time = 0;   // время последнего резкого разгона
static uint8_t prev_speed = 0;              // скорость на предыдущем вызове (для расчёта delta)

static uint8_t current_drive_mode = 1;      // 1=Normal
static uint8_t pending_drive_mode = 1;
static uint32_t pending_mode_start = 0;

static uint32_t hw_speed_start = 0;         // время, с которого скорость > HW_SPEED
static bool hw_active = false;

/* ---------------------- Вспомогательные функции ---------------------- */

/* Кольцевой буфер скорости: добавление одного замера (вызывается раз в секунду) */
static void add_speed_sample(uint8_t speed) {
    ring_buf[ring_write].timestamp = esp_timer_get_time() / 1000;
    ring_buf[ring_write].speed = speed;
    ring_write = (ring_write + 1) % RING_BUF_SIZE;
}

/* Кольцевой буфер микро‑событий */
static void add_micro_event(bool is_micro) {
    micro_events[micro_write].timestamp = esp_timer_get_time() / 1000;
    micro_events[micro_write].is_micro = is_micro;
    micro_write = (micro_write + 1) % 90;
}

/* Средняя скорость за последние N секунд (по кольцевому буферу) */
static float get_avg_speed(uint32_t window_sec) {
    uint32_t now = esp_timer_get_time() / 1000;
    int count = 0;
    float sum = 0;
    int idx = (ring_write - 1 + RING_BUF_SIZE) % RING_BUF_SIZE;
    for (int i = 0; i < RING_BUF_SIZE; i++) {
        if (now - ring_buf[idx].timestamp > window_sec * 1000) break;
        sum += ring_buf[idx].speed;
        count++;
        idx = (idx - 1 + RING_BUF_SIZE) % RING_BUF_SIZE;
    }
    return (count > 0) ? (sum / count) : 0.0f;
}

/* Количество микро‑перебежек за последние window_sec секунд */
static int count_micro_events(uint32_t window_sec) {
    uint32_t now = esp_timer_get_time() / 1000;
    int count = 0;
    int idx = (micro_write - 1 + 90) % 90;
    for (int i = 0; i < 90; i++) {
        if (now - micro_events[idx].timestamp > window_sec * 1000) break;
        if (micro_events[idx].is_micro) count++;
        idx = (idx - 1 + 90) % 90;
    }
    return count;
}

/* Количество остановок за последние window_sec секунд */
static int count_stops(uint32_t window_sec) {
    uint32_t now = esp_timer_get_time() / 1000;
    int count = 0;
    int idx = (ring_write - 1 + RING_BUF_SIZE) % RING_BUF_SIZE;
    bool was_moving = false;
    for (int i = 0; i < RING_BUF_SIZE; i++) {
        if (now - ring_buf[idx].timestamp > window_sec * 1000) break;
        if (ring_buf[idx].speed == 0 && was_moving) {
            count++;
            was_moving = false;
        } else if (ring_buf[idx].speed > 0) {
            was_moving = true;
        }
        idx = (idx - 1 + RING_BUF_SIZE) % RING_BUF_SIZE;
    }
    return count;
}

/* Оценка ускорения: разница скорости с предыдущим вызовом */
static int calculate_accel(uint8_t cur_speed) {
    int delta = (int)cur_speed - (int)prev_speed;
    prev_speed = cur_speed;
    return delta;
}

/* ---------------------- Обновление детектора ---------------------- */
void drive_mode_detector_update(uint8_t speed) {
    uint32_t now = esp_timer_get_time() / 1000;

    // Накопление скорости для секундного сэмпла
    speed_accumulator += speed;
    speed_samples_in_sec++;

    // Фиксация секундного сэмпла
    if (now - last_second_tick >= 1000) {
        uint8_t sec_speed = (uint8_t)(speed_accumulator / speed_samples_in_sec);
        add_speed_sample(sec_speed);

        speed_accumulator = 0;
        speed_samples_in_sec = 0;
        last_second_tick = now;

        // --- Логика микро‑перебежек ---
        bool moving = (sec_speed > 0);
        if (!moving && prev_moving) {
            // Только что остановились – завершаем отрезок
            float dist = segment_dist;
            uint32_t dur = now - segment_start_time;

            bool is_micro = (dist < MICRO_DIST_THRESH) || (dur < MICRO_TIME_THRESH * 1000);
            add_micro_event(is_micro);

            // Сброс отрезка
            segment_dist = 0.0f;
        } else if (moving) {
            if (!prev_moving) {
                // Начали движение – старт нового отрезка
                segment_start_time = now;
            }
            // Накапливаем расстояние (в метрах) – за 1 секунду
            float mps = sec_speed / 3.6f;
            segment_dist += mps;
        }
        prev_moving = moving;

        // --- Агрессивность ---
        int accel = calculate_accel(sec_speed);
        if (accel > AGGRESSIVE_DELTA) {
            aggressive_last_time = now;
        }

        // --- Детекция магистрали (скорость > 100) ---
        if (sec_speed >= HW_SPEED) {
            if (hw_speed_start == 0) hw_speed_start = now;
        } else {
            hw_speed_start = 0;
        }
        hw_active = (hw_speed_start > 0) && ((now - hw_speed_start) >= HW_DURATION * 1000);
    }

    // --- Оценка режима (вызывается реже, например раз в 3 секунды) ---
    static uint32_t last_eval = 0;
    if (now - last_eval >= 3000) {
        last_eval = now;

        float avg_60 = get_avg_speed(60);
        int micro_cnt = count_micro_events(90);
        int stops_120 = count_stops(120);

        uint8_t candidate = current_drive_mode; // сохраняем текущий

        // Город / пробка ?
        if (micro_cnt >= MICRO_COUNT_THRESH && avg_60 < AVG_SPEED_CITY) {
            candidate = 2;
        }
        // Трасса ?
        else if (avg_60 > AVG_SPEED_HW_CITY && stops_120 == 0) {
            candidate = 3;
        }
        // Всё остальное – Норма
        else {
            candidate = 1;
        }

        // Гистерезис
        if (candidate != current_drive_mode) {
            if (candidate != pending_drive_mode) {
                pending_drive_mode = candidate;
                pending_mode_start = now;
            } else {
                if (now - pending_mode_start >= MODE_HYSTERESIS * 1000) {
                    current_drive_mode = candidate;
                }
            }
        }
    }
}

/* ---------------------- Геттеры ---------------------- */
uint8_t drive_mode_detector_get_mode(void) {
    return current_drive_mode;
}

bool drive_mode_detector_is_aggressive(void) {
    uint32_t now = esp_timer_get_time() / 1000;
    return (now - aggressive_last_time) < AGGRESSIVE_TIMEOUT * 1000;
}

bool drive_mode_detector_is_highway_speed(void) {
    return hw_active;
}

void drive_mode_detector_init(void) {
    memset(ring_buf, 0, sizeof(ring_buf));
    memset(micro_events, 0, sizeof(micro_events));
    ring_write = 0;
    micro_write = 0;
    last_second_tick = esp_timer_get_time() / 1000;
    current_drive_mode = 1;
    pending_drive_mode = 1;
    prev_moving = true;
}