/**
 * @file    dashboard_view_model.c
 * @brief   Центральный «мозг» нового дашборда «Soul of Fiona».
 *
 *          Обновляется каждые 50 мс (LVGL‑таймер), забирает свежие данные
 *          из общей структуры CarData и передаёт их публичным функциям
 *          нового дашборда (fiona_set_*).
 *
 *          Также управляет:
 *            - цветовой индикацией (скорость, обороты, температура, расход)
 *            - сегментами связи со шлюзом (fiona_set_event_indicators)
 *            - котом (авария / стиль вождения) через fiona_set_cat_mode
 *            - тенями спидометра и тахометра
 *            - бегущей статусной строкой внизу экрана
 *            - информационными блоками слева и справа
 *            - вызовами звуковых событий
 *
 *          Зависимости:
 *            CarData.h, stream_receiver.h, drive_mode_detector.h,
 *            clock_view_model.h, ui_mainScreen.h, event_sound.h
 */

#include "dashboard_view_model.h"
#include "CarData.h"
#include "stream_receiver.h"
#include "drive_mode_detector.h"
#include "clock_view_model.h"
#include "screens/ui_mainScreen.h"
#include <string.h>
#include <stdbool.h>
#include <stdio.h>
#include "esp_timer.h"
#include "trip_manager.h"
#include "event_sound.h"

/* ---------- Внешние изображения котиков (объявлены в ui.h) ---------- */
extern lv_image_dsc_t ui_img_green_cat_png;
extern lv_image_dsc_t ui_img_yellow_cat_png;
extern lv_image_dsc_t ui_img_cyan_cat_png;
extern lv_image_dsc_t ui_img_red_cat_png;

/* ---------- LVGL‑субъекты (оставлены для совместимости, не используются новым дашбордом) ---------- */
static lv_subject_t subj_speed, subj_rpm, subj_temp, subj_battery, subj_fuel, subj_lph, subj_odo, subj_range;
static lv_subject_t subj_throttle, subj_accel, subj_trip_time, subj_trip_pause, subj_trip_dist, subj_trip_fuel;
static lv_subject_t subj_fan1_pwm, subj_fan_mode, subj_flags;
static lv_subject_t subj_connected, subj_cat_image;

static lv_timer_t *sync_timer = NULL;
static bool sync_paused = false;

static char status_buf[256] = "";
static uint32_t status_set_time = 0;
static bool status_visible = false;

/* ---------- Флаги для однократного озвучивания ---------- */
static bool prev_bat_low = false;
static bool prev_temp_high = false;
static bool prev_speed_red = false;
static bool prev_fuel_yellow = false;
static bool prev_fuel_red = false;
static bool prev_hw_spd = false;
static uint8_t prev_mode = 1;   // 1=Normal

/* ---------- Пороги скорости с гистерезисом ---------- */
static const uint16_t speed_thresholds[] = {20, 40, 60, 80, 90, 100};
static const uint8_t speed_event_ids[] = {90, 91, 92, 93, 94, 95};
static bool speed_spoken[6] = {false};   // true = порог уже озвучен и повтор запрещён
static uint16_t last_speed = 0;          // для определения разгона/торможения

static void format_time_h_m(uint32_t totalSeconds, char *buffer, size_t bufferSize) {
    uint32_t hours   = totalSeconds / 3600;
    uint32_t minutes = (totalSeconds % 3600) / 60;
    if (hours > 0) {
        snprintf(buffer, bufferSize, "%luч %luм", hours, minutes);
    } else {
        snprintf(buffer, bufferSize, "%luм", minutes);
    }
}

static void build_info_left(CarData *d, char *buf, size_t bufSize) {
    char line1[64], line2[64], line3[64], line4[64], line5[64], line6[64];

    snprintf(line1, sizeof(line1), "Аккумулятор - %.1f V", d->batValue);

    const char *mode_str = "Норма";
    if (d->arduino_fan_mode == 2) mode_str = "Город";
    else if (d->arduino_fan_mode == 3) mode_str = "Трасса";
    else if (d->arduino_fan_mode == 1) mode_str = "Норма";
    snprintf(line2, sizeof(line2), "Режим - %s", mode_str);

    snprintf(line3, sizeof(line3), "Максимальная скорость - %u км/ч", d->engine_cycle_max_speed);
    snprintf(line4, sizeof(line4), "Средняя скорость - %u км/ч", d->engine_cycle_avg_speed);

    float avg_cons = d->engine_cycle_avg_consumption_x10 * 0.1f;
    snprintf(line5, sizeof(line5), "Средний расход - %.1f л/100км", avg_cons);

    snprintf(line6, sizeof(line6), "Потрачено топлива - %.1f л", d->engine_cycle_fuel_used);

    snprintf(buf, bufSize, "%s\n%s\n%s\n%s\n%s\n%s", line1, line2, line3, line4, line5, line6);
}

static void build_info_right(CarData *d, char *buf, size_t bufSize) {
    char line1[64], line2[64], line3[64], line4[64], line5[64], line6[64];

    if (d->trip_active || d->force_trip_active) {
        uint32_t sec = d->trip_elapsed_sec;
        uint32_t pause = d->trip_pause_sec;
        snprintf(line1, sizeof(line1), "В пути: %luч %02luм  Стоянки: %luч %02luм",
                 sec/3600, (sec%3600)/60, pause/3600, (pause%60)/60);
    } else {
        snprintf(line1, sizeof(line1), "В пути: --  Стоянки: --");
    }

    if (d->trip_active || d->force_trip_active) {
        snprintf(line2, sizeof(line2), "Путь %luкм  Топливо %.1fл",
                 (unsigned long)(d->trip_distance_m / 1000.0f), d->trip_fuel_liters);
    } else {
        snprintf(line2, sizeof(line2), "Путь --  Топливо --");
    }

    if (d->climate_data_updated) {
        snprintf(line3, sizeof(line3), "Салон %.0f°C  Ноги %.0f°C  Влаж %.0f%%",
                 d->climate_cabin_temp, d->climate_ntc_driver_feet, d->climate_humidity);
    } else {
        snprintf(line3, sizeof(line3), "Салон --  Ноги --  Влаж --");
    }

    if (d->climate_data_updated) {
        snprintf(line4, sizeof(line4), "Улица %.0f°C  Воздух %d°  Напр %d°",
                 d->climate_ntc_outside, d->climate_flow_angle, d->climate_temp_angle);
    } else {
        snprintf(line4, sizeof(line4), "Улица --  Воздух --  Напр --");
    }

    if (d->climate_data_updated) {
        const char *inlet = d->climate_inlet_relay ? "подкапот" : "улица";
        const char *preset = "?";
        switch (d->climate_preset) {
            case 0: preset = "нет"; break;
            case 1: preset = "Комфорт"; break;
            case 2: preset = "Разморозка"; break;
            case 3: preset = "Вентиляция"; break;
        }
        snprintf(line5, sizeof(line5), "Забор %s  Режим %s", inlet, preset);
    } else {
        snprintf(line5, sizeof(line5), "Забор --  Режим --");
    }

    if (d->climate_data_updated) {
        int fan_perc = (int)(d->heater_pwm * 100 / 255);
        const char *auto_str = d->climate_auto_mode ? "Авто" : "Ручн";
        snprintf(line6, sizeof(line6), "Вент %d%%  %s", fan_perc, auto_str);
    } else {
        snprintf(line6, sizeof(line6), "Вент --  --");
    }

    snprintf(buf, bufSize, "%s\n%s\n%s\n%s\n%s\n%s", line1, line2, line3, line4, line5, line6);
}

static void sync_timer_cb(lv_timer_t *t) {
    CarData *d = CarData_Get();
    if (!d) return;
    if (!CarData_Lock(10)) return;

    uint16_t speed    = (uint16_t)d->speedValue;
    uint16_t rpm      = (uint16_t)d->rpmValue;
    int16_t  temp     = (int16_t)d->tempValue;
    uint8_t  fan1     = d->fanCurrentPWM1;
    uint8_t  fan_mode = d->arduino_fan_mode;
    float    lph      = d->lphValue;
    float    l100km   = d->l100kmValue;
    float    fuel     = d->fuelValue;
    uint32_t odo      = d->odoKm;
    int      range    = d->rangeValue;
    bool     obd_ok   = d->obdConnected;
    bool     uart_arduino = d->uartArduinoAlive;

    float    bat         = d->batValue;
    bool     trip_active = d->trip_active;
    bool     force_trip_active = d->force_trip_active;
    uint32_t trip_elapsed_sec  = d->trip_elapsed_sec;
    uint32_t trip_distance_m   = d->trip_distance_m;
    float    trip_fuel_liters  = d->trip_fuel_liters;
    uint32_t trip_pause_sec    = d->trip_pause_sec;

    uint8_t  eng_max_spd   = d->engine_cycle_max_speed;
    uint8_t  eng_avg_spd   = d->engine_cycle_avg_speed;
    uint16_t eng_avg_cons  = d->engine_cycle_avg_consumption_x10;
    float    eng_fuel_used = d->engine_cycle_fuel_used;

    bool     climate_updated = d->climate_data_updated;
    float    cabin_temp = d->climate_cabin_temp;
    float    ntc_driver_feet = d->climate_ntc_driver_feet;
    float    humidity = d->climate_humidity;
    float    ntc_outside = d->climate_ntc_outside;
    uint8_t  flow_angle = d->climate_flow_angle;
    uint8_t  temp_angle = d->climate_temp_angle;
    uint8_t  preset = d->climate_preset;
    bool     auto_mode = d->climate_auto_mode;
    uint8_t  inlet_relay = d->climate_inlet_relay;
    uint8_t  heater_pwm = d->heater_pwm;

    uint32_t spd_color = CarData_getSpeedColor(d);
    uint32_t rpm_color = CarData_getRPMColor(d);
    uint32_t tmp_color = CarData_getTempColor(d);
    uint32_t lph_color = CarData_getLPHColor(d);

    CarData_Unlock();

    fiona_set_speed(speed);
    fiona_set_rpm(rpm);
    fiona_set_coolant_temp(temp);
    fiona_set_fan_speed(fan1);
    fiona_set_instant_fuel((uint8_t)lph);
    fiona_set_fuel_level((uint16_t)fuel);
    fiona_set_instant_fuel_text((uint8_t)(lph * 10.0f), (uint8_t)l100km);

    char odo_buf[16];
    snprintf(odo_buf, sizeof(odo_buf), "%lu км", odo);
    fiona_set_odo_text(odo_buf);
    fiona_set_day_odo_text("0.0 км");

    char info_left_buf[512];
    char info_right_buf[512];
    {
        CarData tmp = {0};
        tmp.batValue        = bat;
        tmp.arduino_fan_mode = fan_mode;
        tmp.rangeValue      = range;
        tmp.trip_active      = trip_active;
        tmp.force_trip_active = force_trip_active;
        tmp.trip_elapsed_sec = trip_elapsed_sec;
        tmp.trip_distance_m  = trip_distance_m;
        tmp.trip_fuel_liters = trip_fuel_liters;
        tmp.trip_pause_sec   = trip_pause_sec;
        tmp.engine_cycle_max_speed = eng_max_spd;
        tmp.engine_cycle_avg_speed = eng_avg_spd;
        tmp.engine_cycle_avg_consumption_x10 = eng_avg_cons;
        tmp.engine_cycle_fuel_used = eng_fuel_used;
        tmp.climate_data_updated = climate_updated;
        tmp.climate_cabin_temp = cabin_temp;
        tmp.climate_ntc_driver_feet = ntc_driver_feet;
        tmp.climate_humidity = humidity;
        tmp.climate_ntc_outside = ntc_outside;
        tmp.climate_flow_angle = flow_angle;
        tmp.climate_temp_angle = temp_angle;
        tmp.climate_preset = preset;
        tmp.climate_auto_mode = auto_mode;
        tmp.climate_inlet_relay = inlet_relay;
        tmp.heater_pwm = heater_pwm;

        build_info_left(&tmp, info_left_buf, sizeof(info_left_buf));
        build_info_right(&tmp, info_right_buf, sizeof(info_right_buf));
    }
    fiona_set_info_left(info_left_buf);
    fiona_set_info_right(info_right_buf);

    fiona_set_image_esp(uart_arduino);

    bool link_ok = obd_ok && (bat > 0.0f);
    fiona_set_event_indicators(link_ok);

    /* ================================================================
     *  ЗВУКОВЫЕ СОБЫТИЯ
     * ================================================================ */
    // Батарея разряжена (01)
    bool bat_low = (bat < 12.0f);
    if (bat_low && !prev_bat_low) event_sound_play_important(1);
    prev_bat_low = bat_low;

    // Перегрев мотора (20)
    bool temp_high = (temp > 110);
    if (temp_high && !prev_temp_high) event_sound_play_important(20);
    prev_temp_high = temp_high;

    // Превышение скорости – красный порог (21)
    bool speed_red = (speed > SPEED_VHIGH_HIGH);
    if (speed_red && !prev_speed_red) event_sound_play_important(21);
    prev_speed_red = speed_red;

    // Топливо жёлтый (22) и красный (23)
    int fuel_liters = (int)(fuel + 0.5f);
    bool fuel_yellow = (fuel_liters <= FUEL_YELLOW_THRESHOLD && fuel_liters > FUEL_RED_THRESHOLD);
    bool fuel_red = (fuel_liters <= FUEL_RED_THRESHOLD);
    if (fuel_yellow && !prev_fuel_yellow) event_sound_play_important(22);
    if (fuel_red && !prev_fuel_red) event_sound_play_important(23);
    prev_fuel_yellow = fuel_yellow;
    prev_fuel_red = fuel_red;

    // Картинка скорости (24)
    bool hw_spd = drive_mode_detector_is_highway_speed();
    if (hw_spd && !prev_hw_spd) event_sound_play(24);
    prev_hw_spd = hw_spd;

    // Коты (режимы движения)
    uint8_t mode = drive_mode_detector_get_mode();
    if (mode != prev_mode) {
        if (mode == 1) event_sound_play(25);       // зелёный кот (Норма)
        else if (mode == 2) event_sound_play(26);  // жёлтый (Город/пробка)
        else if (mode == 3) event_sound_play(27);  // бирюзовый (Трасса)
        prev_mode = mode;
    }

    /* ================================================================
     *  Скоростные пороги с гистерезисом (только на разгоне)
     * ================================================================ */
    /* ================================================================
     *  Скоростные пороги с гистерезисом (только на разгоне)
     * ================================================================ */
    bool accelerating = (speed > last_speed);

    for (int i = 0; i < 6; i++) {
        uint16_t thr = speed_thresholds[i];
        int16_t low = (int16_t)thr - 10;
        int16_t high = (int16_t)thr + 5;

        // Сброс флага, если скорость вышла за коридор [low, high]
        if (speed < low || speed > high) {
            speed_spoken[i] = false;
        }

        // Пересечение порога снизу вверх и разгон
        bool crossed = (last_speed < thr && speed >= thr);
        if (crossed && accelerating && !speed_spoken[i]) {
            event_sound_play(speed_event_ids[i]);
            speed_spoken[i] = true;
        }
    }
    last_speed = speed;

    /* ------------------------------------------------------------ */
    uint8_t disp_mode = drive_mode_detector_get_mode();
    static uint8_t last_mode = 1;
    static bool averted = false;

    if (link_ok && (temp > 110 || bat < 12.0f)) {
        fiona_set_cat_mode(0);
        if (!averted) {
            set_status_text("Авария! Проверьте температуру/аккумулятор");
            averted = true;
        }
    } else {
        if (disp_mode != last_mode) {
            last_mode = disp_mode;
            const char* msgs[] = {"", "Норма", "Город", "Трасса"};
            set_status_text(msgs[disp_mode]);
        }
        fiona_set_cat_mode(disp_mode);
        averted = false;
    }

    bool aggr = drive_mode_detector_is_aggressive();
    if (aggr) {
        fiona_set_speed_shadow_color(0xFF7800);
    } else if (hw_spd) {
        fiona_set_speed_shadow_color(0x00FF00);
    } else {
        fiona_set_speed_shadow_color(0x446688);
    }

    if (rpm >= 1000 && rpm <= 2000) {
        fiona_set_tach_shadow_color(0x00FFFF);
    } else if (rpm >= 3000) {
        fiona_set_tach_shadow_color(0xFF0000);
    } else {
        fiona_set_tach_shadow_color(0x446688);
    }

    fiona_set_image_speed(hw_spd);
    fiona_set_speed_digit_color(spd_color);
    fiona_set_rpm_digit_color(rpm_color);
    fiona_set_coolant_temp_digit_color(tmp_color);
    fiona_set_instant_fuel_digit_color(lph_color);

    if (status_visible) {
        if (lv_tick_get() - status_set_time > 15000) {
            status_visible = false;
            fiona_set_status_down("");
        } else {
            fiona_set_status_down(status_buf);
        }
    } else {
        fiona_set_status_down("");
    }
}

void dashboard_view_model_init(void) {
    lv_subject_init_int(&subj_speed,0);
    lv_subject_init_int(&subj_rpm,0);
    lv_subject_init_int(&subj_temp,0);
    lv_subject_init_int(&subj_battery,120);
    lv_subject_init_int(&subj_fuel,500);
    lv_subject_init_int(&subj_lph,0);
    lv_subject_init_int(&subj_odo,0);
    lv_subject_init_int(&subj_range,0);
    lv_subject_init_int(&subj_throttle,0);
    lv_subject_init_int(&subj_accel,0);
    lv_subject_init_int(&subj_trip_time,0);
    lv_subject_init_int(&subj_trip_pause,0);
    lv_subject_init_int(&subj_trip_dist,0);
    lv_subject_init_int(&subj_trip_fuel,0);
    lv_subject_init_int(&subj_fan1_pwm,0);
    lv_subject_init_int(&subj_fan_mode,0);
    lv_subject_init_int(&subj_flags,0);
    lv_subject_init_int(&subj_connected,0);
    lv_subject_init_pointer(&subj_cat_image, NULL);

    sync_timer_cb(NULL);
    sync_timer = lv_timer_create(sync_timer_cb, 50, NULL);
}

lv_subject_t * dashboard_view_model_get_subject_speed(void) { return &subj_speed; }
lv_subject_t * dashboard_view_model_get_subject_rpm(void) { return &subj_rpm; }
lv_subject_t * dashboard_view_model_get_subject_temp(void) { return &subj_temp; }
lv_subject_t * dashboard_view_model_get_subject_battery(void) { return &subj_battery; }
lv_subject_t * dashboard_view_model_get_subject_fuel(void) { return &subj_fuel; }
lv_subject_t * dashboard_view_model_get_subject_lph(void) { return &subj_lph; }
lv_subject_t * dashboard_view_model_get_subject_odo(void) { return &subj_odo; }
lv_subject_t * dashboard_view_model_get_subject_range(void) { return &subj_range; }
lv_subject_t * dashboard_view_model_get_subject_throttle(void) { return &subj_throttle; }
lv_subject_t * dashboard_view_model_get_subject_accel(void) { return &subj_accel; }
lv_subject_t * dashboard_view_model_get_subject_trip_time(void) { return &subj_trip_time; }
lv_subject_t * dashboard_view_model_get_subject_trip_pause(void) { return &subj_trip_pause; }
lv_subject_t * dashboard_view_model_get_subject_trip_dist(void) { return &subj_trip_dist; }
lv_subject_t * dashboard_view_model_get_subject_trip_fuel(void) { return &subj_trip_fuel; }
lv_subject_t * dashboard_view_model_get_subject_fan1_pwm(void) { return &subj_fan1_pwm; }
lv_subject_t * dashboard_view_model_get_subject_fan_mode(void) { return &subj_fan_mode; }
lv_subject_t * dashboard_view_model_get_subject_flags(void) { return &subj_flags; }
lv_subject_t * dashboard_view_model_get_subject_connected(void) { return &subj_connected; }
lv_subject_t * dashboard_view_model_get_subject_cat_image(void) { return &subj_cat_image; }

void dashboard_view_model_pause_sync(void) {
    if (sync_timer && !sync_paused) {
        lv_timer_pause(sync_timer);
        sync_paused = true;
    }
}
void dashboard_view_model_resume_sync(void) {
    if (sync_timer && sync_paused) {
        lv_timer_resume(sync_timer);
        sync_paused = false;
    }
}

void set_status_text(const char *msg) {
    strncpy(status_buf, msg, sizeof(status_buf)-1);
    status_buf[sizeof(status_buf)-1] = '\0';
    status_set_time = lv_tick_get();
    status_visible = true;
}