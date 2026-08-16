#include "climate_pullup_panel.h"
#include "../ui.h"
#include "ui_mainScreen.h"
#include "CarData.h"
#include "stream_receiver.h"
#include <stdio.h>
#include <math.h>

static lv_obj_t * panel = NULL;
static lv_obj_t * arc_flow_dir = NULL;
static lv_obj_t * arc_flow_temp = NULL;
static lv_obj_t * roller_target_temp = NULL;
static lv_obj_t * bar_fan_speed = NULL;
static lv_obj_t * label_current_temp = NULL;
static lv_obj_t * label_fan_percent = NULL;
static lv_obj_t * label_info = NULL;

static bool auto_mode = true;

static lv_color_t calc_temp_color(uint8_t angle) {
    uint8_t val = (uint8_t)((uint16_t)angle * 255 / 180);
    int r, g, b;
    if (val <= 127) {
        r = 0;
        g = val * 2;
        b = 255;
    } else {
        int v = val - 127;
        r = v * 2;
        g = 255 - v * 2;
        b = 255 - v * 2;
    }
    if (r > 255) r = 255;
    if (g > 255) g = 255;
    if (g < 0) g = 0;
    if (b < 0) b = 0;
    return lv_color_make(r, g, b);
}

static void update_temp_arc_style(uint8_t angle) {
    lv_color_t color = calc_temp_color(angle);
    lv_obj_set_style_arc_color(arc_flow_temp, color, LV_PART_INDICATOR | LV_STATE_DEFAULT);
    lv_obj_set_style_shadow_color(arc_flow_temp, color, LV_PART_KNOB | LV_STATE_DEFAULT);
}

static void update_info_panel(CarData *data) {
    if (!label_info || !data) return;
    char buf[128];
    snprintf(buf, sizeof(buf),
             "За бортом %.0f°C\nВ салоне %.0f°C\nВлажность %.0f%%",
             data->climate_ntc_outside,
             data->climate_cabin_temp,
             data->climate_humidity);
    lv_label_set_text(label_info, buf);
}

static void update_display_from_car_data(void) {
    CarData *data = CarData_Get();
    if (!data) return;
    CarData_Lock(10);

    if (label_current_temp) {
        char buf[8];
        snprintf(buf, sizeof(buf), "%.0f", data->climate_cabin_temp);
        lv_label_set_text(label_current_temp, buf);
    }
    if (bar_fan_speed) {
        lv_bar_set_value(bar_fan_speed, data->heater_pwm, LV_ANIM_OFF);
    }
    if (label_fan_percent) {
        char buf[8];
        int perc = (int)(data->heater_pwm * 100 / 255);
        snprintf(buf, sizeof(buf), "%d%%", perc);
        lv_label_set_text(label_fan_percent, buf);
        auto_mode = data->climate_auto_mode;
        lv_obj_set_style_text_color(label_fan_percent,
            auto_mode ? lv_color_hex(0x00FF00) : lv_color_hex(0x00FFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
    }
    if (arc_flow_dir) {
        lv_arc_set_value(arc_flow_dir, data->climate_flow_angle);
    }
    if (arc_flow_temp) {
        uint8_t temp_val = (uint8_t)((uint16_t)data->climate_temp_angle * 255 / 180);
        lv_arc_set_value(arc_flow_temp, temp_val);
        update_temp_arc_style(data->climate_temp_angle);
    }
    if (roller_target_temp) {
        int temp = (int)data->climate_target_temp;
        if (temp < 15) temp = 15;
        if (temp > 25) temp = 25;
        lv_roller_set_selected(roller_target_temp, temp - 15, LV_ANIM_OFF);
    }
    update_info_panel(data);
    CarData_Unlock();
}

// Обработчики событий ----------------------------------------------

static void roller_target_temp_cb(lv_event_t * e) {
    int16_t val = lv_roller_get_selected(roller_target_temp);
    int target_temp = val + 15;
    CarData *data = CarData_Get();
    if (data) {
        CarData_Lock(10);
        data->climate_target_temp = (float)target_temp;
        data->climate_target_pending = true;
        CarData_Unlock();
        uint8_t payload = (uint8_t)target_temp;
        stream_send_command(0x41, &payload, 1);
    }
}

// Обработчик клика по бару - вычисляет позицию клика и устанавливает значение
// Обработчик клика по бару - вычисляет позицию клика и устанавливает значение
static void bar_click_cb(lv_event_t * e) {
    lv_obj_t * bar = lv_event_get_target(e);
    lv_point_t point;
    lv_indev_get_point(lv_indev_get_act(), &point);
    
    // Получаем координаты бара
    lv_area_t bar_coords;
    lv_obj_get_coords(bar, &bar_coords);
    
    // Вычисляем положение клика относительно бара
    int16_t click_x = point.x - bar_coords.x1;
    int16_t bar_width = lv_obj_get_width(bar);
    
    // Ограничиваем клик пределами бара
    if (click_x < 0) click_x = 0;
    if (click_x > bar_width) click_x = bar_width;
    
    // Вычисляем новое значение (0-255)
    int16_t new_value = (click_x * 255) / bar_width;
    
    // Устанавливаем новое значение с анимацией
    lv_bar_set_value(bar, new_value, LV_ANIM_ON);
    
    // Отправляем событие изменения значения с помощью lv_obj_send_event
    lv_obj_send_event(bar, LV_EVENT_VALUE_CHANGED, NULL);
}
void bar_fan_speed_cb(lv_event_t * e) {
    int16_t val = lv_bar_get_value(bar_fan_speed);
    if (label_fan_percent) {
        char buf[8];
        int perc = (int)(val * 100 / 255);
        snprintf(buf, sizeof(buf), "%d%%", perc);
        lv_label_set_text(label_fan_percent, buf);
        lv_obj_set_style_text_color(label_fan_percent, lv_color_hex(0x00FFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
        auto_mode = false;
    }

    CarData *data = CarData_Get();
    if (data) {
        CarData_Lock(10);
        data->heater_pwm = (uint8_t)val;
        data->heater_pwm_pending = true;
        data->climate_auto_pending = true;
        data->climate_auto_value = 0;
        CarData_Unlock();
        uint8_t payload = (uint8_t)val;
        stream_send_command(0x44, &payload, 1);
        uint8_t auto_payload = 0;
        stream_send_command(0x42, &auto_payload, 1);
    }
}

static void label_fan_percent_cb(lv_event_t * e) {
    bool new_auto = !auto_mode;
    if (label_fan_percent) {
        lv_obj_set_style_text_color(label_fan_percent,
            new_auto ? lv_color_hex(0x00FF00) : lv_color_hex(0x00FFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
        auto_mode = new_auto;
    }
    CarData *data = CarData_Get();
    if (data) {
        CarData_Lock(10);
        data->climate_auto_pending = true;
        data->climate_auto_value = new_auto ? 1 : 0;
        CarData_Unlock();
        uint8_t payload = new_auto ? 1 : 0;
        stream_send_command(0x42, &payload, 1);
    }
}

static void arc_flow_dir_cb(lv_event_t * e) {
    int16_t val = lv_arc_get_value(arc_flow_dir);
    uint8_t payload = (uint8_t)val;
    stream_send_command(0x45, &payload, 1);
}

static void arc_flow_temp_cb(lv_event_t * e) {
    int16_t val = lv_arc_get_value(arc_flow_temp);
    uint8_t angle = (uint8_t)((uint16_t)val * 180 / 255);
    uint8_t payload = angle;
    stream_send_command(0x46, &payload, 1);

    // Немедленно перекрасить дугу в соответствии с новым углом
    update_temp_arc_style(angle);
}
static void close_panel_cb(lv_event_t * e) {
    climate_pullup_panel_hide();
}

// Анимации -----------------------------------------------------------

static void panel_show_anim(void) {
    if (!panel) return;
    lv_obj_remove_flag(panel, LV_OBJ_FLAG_HIDDEN);
    lv_anim_t a;
    lv_anim_init(&a);
    lv_anim_set_var(&a, panel);
    lv_anim_set_values(&a, -400, 0);
    lv_anim_set_exec_cb(&a, (lv_anim_exec_xcb_t)lv_obj_set_y);
    lv_anim_set_time(&a, 300);
    lv_anim_start(&a);
}

static void panel_hide_ready_cb(lv_anim_t * a) {
    lv_obj_t * obj = (lv_obj_t *)a->var;
    lv_obj_add_flag(obj, LV_OBJ_FLAG_HIDDEN);
}

static void panel_hide_anim(void) {
    if (!panel) return;
    lv_anim_t a;
    lv_anim_init(&a);
    lv_anim_set_var(&a, panel);
    lv_anim_set_values(&a, 0, -400);
    lv_anim_set_exec_cb(&a, (lv_anim_exec_xcb_t)lv_obj_set_y);
    lv_anim_set_time(&a, 300);
    lv_anim_set_ready_cb(&a, panel_hide_ready_cb);
    lv_anim_start(&a);
}

// Публичные функции -------------------------------------------------

void climate_pullup_panel_create(void) {
    if (panel) return;

    panel = lv_obj_create(lv_layer_top());
    lv_obj_set_size(panel, 1024, 400);
    lv_obj_set_pos(panel, 0, -400);
    lv_obj_remove_flag(panel, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_pad_all(panel, 0, LV_PART_MAIN);
    lv_obj_set_style_bg_color(panel, lv_color_hex(0x000000), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(panel, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_add_flag(panel, LV_OBJ_FLAG_HIDDEN);

    // Дуга направления (левая) – точь-в-точь из SL
    arc_flow_dir = lv_arc_create(panel);
    lv_obj_set_size(arc_flow_dir, 400, 400);
    lv_obj_set_pos(arc_flow_dir, -200, 0);
    lv_arc_set_range(arc_flow_dir, 0, 180);
    lv_arc_set_value(arc_flow_dir, 90);
    lv_arc_set_bg_angles(arc_flow_dir, 270, 450);
    lv_obj_set_style_arc_color(arc_flow_dir, lv_color_hex(0x4040FF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_arc_opa(arc_flow_dir, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_arc_width(arc_flow_dir, 7, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_arc_color(arc_flow_dir, lv_color_hex(0x4040FF), LV_PART_INDICATOR | LV_STATE_DEFAULT);
    lv_obj_set_style_arc_opa(arc_flow_dir, 255, LV_PART_INDICATOR | LV_STATE_DEFAULT);
    lv_obj_set_style_arc_width(arc_flow_dir, 0, LV_PART_INDICATOR | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(arc_flow_dir, lv_color_hex(0x00FFFF), LV_PART_KNOB | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(arc_flow_dir, 255, LV_PART_KNOB | LV_STATE_DEFAULT);
    lv_obj_set_style_outline_width(arc_flow_dir, 0, LV_PART_KNOB | LV_STATE_DEFAULT);
    lv_obj_set_style_outline_pad(arc_flow_dir, 0, LV_PART_KNOB | LV_STATE_DEFAULT);
    lv_obj_set_style_shadow_color(arc_flow_dir, lv_color_hex(0x00C8C8), LV_PART_KNOB | LV_STATE_DEFAULT);
    lv_obj_set_style_shadow_opa(arc_flow_dir, 255, LV_PART_KNOB | LV_STATE_DEFAULT);
    lv_obj_set_style_shadow_width(arc_flow_dir, 30, LV_PART_KNOB | LV_STATE_DEFAULT);
    lv_obj_set_style_shadow_spread(arc_flow_dir, 10, LV_PART_KNOB | LV_STATE_DEFAULT);
    lv_obj_add_event_cb(arc_flow_dir, arc_flow_dir_cb, LV_EVENT_VALUE_CHANGED, NULL);

    // Дуга температуры (правая) – точь-в-точь из SL
    arc_flow_temp = lv_arc_create(panel);
    lv_obj_set_size(arc_flow_temp, 400, 400);
    lv_obj_set_pos(arc_flow_temp, 824, 0);
    lv_arc_set_range(arc_flow_temp, 0, 255);
    lv_arc_set_value(arc_flow_temp, 0);
    lv_arc_set_bg_angles(arc_flow_temp, 90, 270);
    lv_obj_set_style_arc_color(arc_flow_temp, lv_color_hex(0x4040FF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_arc_opa(arc_flow_temp, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_arc_width(arc_flow_temp, 7, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_arc_color(arc_flow_temp, lv_color_hex(0x4040FF), LV_PART_INDICATOR | LV_STATE_DEFAULT);
    lv_obj_set_style_arc_opa(arc_flow_temp, 255, LV_PART_INDICATOR | LV_STATE_DEFAULT);
    lv_obj_set_style_arc_width(arc_flow_temp, 1, LV_PART_INDICATOR | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(arc_flow_temp, lv_color_hex(0x00FFFF), LV_PART_KNOB | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(arc_flow_temp, 255, LV_PART_KNOB | LV_STATE_DEFAULT);
    lv_obj_set_style_outline_width(arc_flow_temp, 0, LV_PART_KNOB | LV_STATE_DEFAULT);
    lv_obj_set_style_outline_pad(arc_flow_temp, 0, LV_PART_KNOB | LV_STATE_DEFAULT);
    lv_obj_set_style_shadow_color(arc_flow_temp, lv_color_hex(0x00C8C8), LV_PART_KNOB | LV_STATE_DEFAULT);
    lv_obj_set_style_shadow_opa(arc_flow_temp, 255, LV_PART_KNOB | LV_STATE_DEFAULT);
    lv_obj_set_style_shadow_width(arc_flow_temp, 30, LV_PART_KNOB | LV_STATE_DEFAULT);
    lv_obj_set_style_shadow_spread(arc_flow_temp, 10, LV_PART_KNOB | LV_STATE_DEFAULT);
    lv_obj_add_event_cb(arc_flow_temp, arc_flow_temp_cb, LV_EVENT_VALUE_CHANGED, NULL);

    // Метка текущей температуры – точь-в-точь из SL
    label_current_temp = lv_label_create(panel);
    lv_obj_set_pos(label_current_temp, 911, 135);
    lv_label_set_text(label_current_temp, "00");
    lv_obj_remove_flag(label_current_temp,
                       LV_OBJ_FLAG_PRESS_LOCK | LV_OBJ_FLAG_CLICK_FOCUSABLE | LV_OBJ_FLAG_GESTURE_BUBBLE |
                       LV_OBJ_FLAG_SNAPPABLE);
    lv_obj_set_style_text_color(label_current_temp, lv_color_hex(0x00FFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(label_current_temp, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_align(label_current_temp, LV_TEXT_ALIGN_CENTER, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(label_current_temp, &ui_font_SSaverFont, LV_PART_MAIN | LV_STATE_DEFAULT);

    // Роллер целевой температуры – точь-в-точь из SL
    roller_target_temp = lv_roller_create(panel);
    lv_roller_set_options(roller_target_temp, "15\n16\n17\n18\n19\n20\n21\n22\n23\n24\n25", LV_ROLLER_MODE_NORMAL);
    lv_obj_set_pos(roller_target_temp, 7, 148);
    lv_obj_set_style_text_font(roller_target_temp, &ui_font_SSaverFont, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_add_event_cb(roller_target_temp, roller_target_temp_cb, LV_EVENT_VALUE_CHANGED, NULL);

    // Метка процентов вентилятора – точь-в-точь из SL (создана ДО бара)
    label_fan_percent = lv_label_create(panel);
    lv_obj_set_pos(label_fan_percent, 410, 142);
    lv_label_set_text(label_fan_percent, "100%");
    lv_obj_add_flag(label_fan_percent, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_remove_flag(label_fan_percent,
                       LV_OBJ_FLAG_PRESS_LOCK | LV_OBJ_FLAG_CLICK_FOCUSABLE | LV_OBJ_FLAG_GESTURE_BUBBLE |
                       LV_OBJ_FLAG_SNAPPABLE);
    lv_obj_set_style_text_color(label_fan_percent, lv_color_hex(0x00FFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(label_fan_percent, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_align(label_fan_percent, LV_TEXT_ALIGN_CENTER, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(label_fan_percent, &ui_font_SSaverFont, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_add_event_cb(label_fan_percent, label_fan_percent_cb, LV_EVENT_CLICKED, NULL);

    // Бар вентилятора – ИСПРАВЛЕННЫЙ
    bar_fan_speed = lv_bar_create(panel);
    lv_bar_set_range(bar_fan_speed, 0, 255);
    lv_bar_set_value(bar_fan_speed, 25, LV_ANIM_OFF);
    lv_bar_set_start_value(bar_fan_speed, 0, LV_ANIM_OFF);
    lv_obj_set_size(bar_fan_speed, 600, 55);
    lv_obj_set_pos(bar_fan_speed, 220, 290);
    
    // Убираем LV_OBJ_FLAG_CHECKABLE, добавляем только CLICKABLE
    lv_obj_add_flag(bar_fan_speed, LV_OBJ_FLAG_CLICKABLE);
    
    // Добавляем обработчик клика для изменения значения
    lv_obj_add_event_cb(bar_fan_speed, bar_click_cb, LV_EVENT_CLICKED, NULL);
    
    // Обработчик изменения значения
    lv_obj_add_event_cb(bar_fan_speed, bar_fan_speed_cb, LV_EVENT_VALUE_CHANGED, NULL);

    // Информационная панель – точь-в-точь из SL
    label_info = lv_label_create(panel);
    lv_obj_set_size(label_info, 631, 107);
    lv_obj_set_pos(label_info, 196, 3);
    lv_label_set_long_mode(label_info, LV_LABEL_LONG_CLIP);
    lv_label_set_text(label_info, "За бортом 19\nВ салоне 22\nВлажность 70%");
    lv_obj_add_flag(label_info, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_remove_flag(label_info,
                       LV_OBJ_FLAG_PRESS_LOCK | LV_OBJ_FLAG_CLICK_FOCUSABLE | LV_OBJ_FLAG_GESTURE_BUBBLE |
                       LV_OBJ_FLAG_SNAPPABLE);
    lv_obj_set_style_text_color(label_info, lv_color_hex(0xFFFF00), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(label_info, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_align(label_info, LV_TEXT_ALIGN_CENTER, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(label_info, &ui_font_BaseFont, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(label_info, lv_color_hex(0x000000), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(label_info, 128, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_add_event_cb(label_info, close_panel_cb, LV_EVENT_CLICKED, NULL);
}

void climate_pullup_panel_show(void) {
    if (!panel) return;
    update_display_from_car_data();
    panel_show_anim();
}

void climate_pullup_panel_hide(void) {
    if (!panel) return;
    panel_hide_anim();
}