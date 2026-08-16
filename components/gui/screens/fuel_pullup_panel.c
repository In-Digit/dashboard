#include "fuel_pullup_panel.h"
#include "../ui.h"
#include "ui_mainScreen.h"
#include "stream_receiver.h"
#include "CarData.h"
#include "config_manager.h"
#include "dashboard_view_model.h"
#include "esp_timer.h"
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <math.h>

static lv_obj_t * panel = NULL;
static lv_obj_t * roller = NULL;
static lv_obj_t * left_arrow = NULL;
static lv_obj_t * right_arrow = NULL;

static lv_obj_t * fuel_digits[3];
static lv_obj_t * price_digits[4];
static lv_obj_t * odo_digits[6];

static lv_obj_t * label_full_tank = NULL;
static lv_obj_t * label_start_init = NULL;
static lv_obj_t * label_save_ok = NULL;
static lv_obj_t * label_cancel = NULL;

static enum {
    DIGIT_FUEL_TENS,
    DIGIT_FUEL_UNITS,
    DIGIT_FUEL_TENTHS,
    DIGIT_PRICE_TENS,
    DIGIT_PRICE_UNITS,
    DIGIT_PRICE_KOP_TENS,
    DIGIT_PRICE_KOP_UNITS,
    DIGIT_ODO_100000,
    DIGIT_ODO_10000,
    DIGIT_ODO_1000,
    DIGIT_ODO_100,
    DIGIT_ODO_10,
    DIGIT_ODO_1,
    DIGIT_COUNT
} current_digit_index = DIGIT_FUEL_TENS;

static bool fuel_changed = false;
static bool price_changed = false;
static bool odo_changed = false;
static bool is_full_tank = false;

static int fuel_liters    = 0;
static int fuel_tenths    = 0;
static int price_rub      = 0;
static int price_kop      = 0;
static int odo_miles      = 0;

static lv_obj_t ** current_label_ptr = NULL;

static void set_digit_label(lv_obj_t * label, int value) {
    if (!label) return;
    char buf[2];
    snprintf(buf, sizeof(buf), "%d", value);
    lv_label_set_text(label, buf);
}

static void highlight_active_digit(void) {
    lv_color_t cyan = lv_color_hex(0x00FFFF);
    lv_color_t green = lv_color_hex(0x00FF00);

    for (int i = 0; i < 3; i++) if (fuel_digits[i]) lv_obj_set_style_text_color(fuel_digits[i], cyan, LV_PART_MAIN);
    for (int i = 0; i < 4; i++) if (price_digits[i]) lv_obj_set_style_text_color(price_digits[i], cyan, LV_PART_MAIN);
    for (int i = 0; i < 6; i++) if (odo_digits[i]) lv_obj_set_style_text_color(odo_digits[i], cyan, LV_PART_MAIN);

    if (current_digit_index <= DIGIT_FUEL_TENTHS)       current_label_ptr = &fuel_digits[current_digit_index];
    else if (current_digit_index <= DIGIT_PRICE_KOP_UNITS) current_label_ptr = &price_digits[current_digit_index - DIGIT_PRICE_TENS];
    else                                                 current_label_ptr = &odo_digits[current_digit_index - DIGIT_ODO_100000];

    if (*current_label_ptr) {
        lv_obj_set_style_text_color(*current_label_ptr, green, LV_PART_MAIN);
    }
}

static void update_roller_to_current(void) {
    if (!roller) return;
    int value = 0;

    if (current_digit_index <= DIGIT_FUEL_TENTHS) {
        if (current_digit_index == DIGIT_FUEL_TENS)   value = fuel_liters / 10;
        else if (current_digit_index == DIGIT_FUEL_UNITS) value = fuel_liters % 10;
        else                                            value = fuel_tenths;
    } else if (current_digit_index <= DIGIT_PRICE_KOP_UNITS) {
        int idx = current_digit_index - DIGIT_PRICE_TENS;
        if (idx == 0)      value = price_rub / 10;
        else if (idx == 1) value = price_rub % 10;
        else if (idx == 2) value = price_kop / 10;
        else               value = price_kop % 10;
    } else {
        int idx = current_digit_index - DIGIT_ODO_100000;
        int divisor = 100000;
        for (int i = 0; i < idx; i++) divisor /= 10;
        value = (odo_miles / divisor) % 10;
    }

    lv_roller_set_selected(roller, value, LV_ANIM_OFF);
}

static void apply_roller_to_digit(void) {
    if (!roller) return;
    int new_val = lv_roller_get_selected(roller);

    if (current_digit_index <= DIGIT_FUEL_TENTHS) {
        if (current_digit_index == DIGIT_FUEL_TENS) {
            fuel_liters = (fuel_liters % 10) + new_val * 10;
            set_digit_label(fuel_digits[0], new_val);
        } else if (current_digit_index == DIGIT_FUEL_UNITS) {
            fuel_liters = (fuel_liters / 10) * 10 + new_val;
            set_digit_label(fuel_digits[1], new_val);
        } else {
            fuel_tenths = new_val;
            set_digit_label(fuel_digits[2], new_val);
        }
        fuel_changed = true;
    } else if (current_digit_index <= DIGIT_PRICE_KOP_UNITS) {
        int idx = current_digit_index - DIGIT_PRICE_TENS;
        if (idx == 0) {
            price_rub = (price_rub % 10) + new_val * 10;
            set_digit_label(price_digits[0], new_val);
        } else if (idx == 1) {
            price_rub = (price_rub / 10) * 10 + new_val;
            set_digit_label(price_digits[1], new_val);
        } else if (idx == 2) {
            price_kop = (price_kop % 10) + new_val * 10;
            set_digit_label(price_digits[2], new_val);
        } else {
            price_kop = (price_kop / 10) * 10 + new_val;
            set_digit_label(price_digits[3], new_val);
        }
        price_changed = true;
    } else {
        int idx = current_digit_index - DIGIT_ODO_100000;
        int divisor = 100000;
        for (int i = 0; i < idx; i++) divisor /= 10;
        int higher = odo_miles / (divisor * 10) * (divisor * 10);
        int lower  = odo_miles % divisor;
        odo_miles = higher + new_val * divisor + lower;
        set_digit_label(odo_digits[idx], new_val);
        odo_changed = true;
    }
}

static void move_cursor_left(void) {
    if (current_digit_index == 0) current_digit_index = DIGIT_COUNT - 1;
    else current_digit_index--;
    highlight_active_digit();
    update_roller_to_current();
}

static void move_cursor_right(void) {
    if (current_digit_index == DIGIT_COUNT - 1) current_digit_index = 0;
    else current_digit_index++;
    highlight_active_digit();
    update_roller_to_current();
}

static void roller_event_cb(lv_event_t * e) {
    if (lv_event_get_code(e) == LV_EVENT_VALUE_CHANGED) {
        apply_roller_to_digit();
    }
}

static void left_arrow_cb(lv_event_t * e) {
    if (lv_event_get_code(e) == LV_EVENT_CLICKED) move_cursor_left();
}

static void right_arrow_cb(lv_event_t * e) {
    if (lv_event_get_code(e) == LV_EVENT_CLICKED) move_cursor_right();
}

static void full_tank_cb(lv_event_t * e) {
    if (lv_event_get_code(e) == LV_EVENT_CLICKED) {
        is_full_tank = !is_full_tank;
        if (label_full_tank) {
            lv_obj_set_style_bg_color(label_full_tank,
                is_full_tank ? lv_color_hex(0x00FF00) : lv_color_hex(0x808080),
                LV_PART_MAIN);
        }
    }
}

static void start_init_cb(lv_event_t * e) {
    if (lv_event_get_code(e) != LV_EVENT_CLICKED) return;

    float fuel_level = fuel_liters + fuel_tenths * 0.1f;
    uint16_t level_x10 = (uint16_t)(fuel_level * 10.0f + 0.5f);
    uint8_t pl[2] = {level_x10 & 0xFF, (level_x10 >> 8) & 0xFF};
    stream_send_command(0x53, pl, 2);

    uint32_t odo_km = (uint32_t)round((double)odo_miles * 1.609344);
    uint8_t odo_pl[4] = {
        (uint8_t)(odo_km & 0xFF),
        (uint8_t)((odo_km >> 8) & 0xFF),
        (uint8_t)((odo_km >> 16) & 0xFF),
        (uint8_t)((odo_km >> 24) & 0xFF)
    };
    stream_send_command(0x54, odo_pl, 4);

    CarData *data = CarData_Get();
    if (data) {
        CarData_Lock(10);
        data->fuelValue = fuel_level;
        data->fuelManualSetTimeMs = esp_timer_get_time();
        data->odoKm = odo_km;
        data->odoManualSetTimeMs = esp_timer_get_time();
        CarData_Unlock();
        config_save_to_sd(data);
    }

    fuel_pullup_panel_hide();
    set_status_text("Инициализация выполнена");
}

static void save_ok_cb(lv_event_t * e) {
    if (lv_event_get_code(e) != LV_EVENT_CLICKED) return;

    CarData *data = CarData_Get();
    if (!data) return;

    if (fuel_changed) {
        float fuel_level = fuel_liters + fuel_tenths * 0.1f;
        uint16_t liters_x10 = (uint16_t)(fuel_level * 10.0f + 0.5f);
        uint16_t price_x100 = (uint16_t)(price_rub * 100 + price_kop);
        uint8_t pl[5] = {
            liters_x10 & 0xFF,
            (liters_x10 >> 8) & 0xFF,
            price_x100 & 0xFF,
            (price_x100 >> 8) & 0xFF,
            is_full_tank ? 1 : 0
        };
        stream_send_command(0x50, pl, 5);
    }

    if (odo_changed) {
        uint32_t odo_km = (uint32_t)round((double)odo_miles * 1.609344);
        uint8_t odo_pl[4] = {
            (uint8_t)(odo_km & 0xFF),
            (uint8_t)((odo_km >> 8) & 0xFF),
            (uint8_t)((odo_km >> 16) & 0xFF),
            (uint8_t)((odo_km >> 24) & 0xFF)
        };
        stream_send_command(0x54, odo_pl, 4);
    }

    CarData_Lock(10);
    float added_fuel = fuel_liters + fuel_tenths * 0.1f;
    if (data->trip_active || data->force_trip_active) {
        data->trip_start_fuel += added_fuel;
    }
    if (data->engine_last_rpm > 0) {
        data->cycle_start_fuel += added_fuel;
    }
    if (odo_changed) {
        uint32_t new_odo = (uint32_t)round((double)odo_miles * 1.609344);
        if (data->trip_active || data->force_trip_active) {
            data->trip_start_odo = new_odo;
        }
        data->cycle_start_odo = new_odo;
    }
    config_save_to_sd(data);
    CarData_Unlock();

    fuel_pullup_panel_hide();
    set_status_text("Заправка сохранена");
}

static void cancel_cb(lv_event_t * e) {
    if (lv_event_get_code(e) == LV_EVENT_CLICKED) {
        fuel_pullup_panel_hide();
    }
}

static void panel_show_anim(void) {
    if (!panel) return;
    lv_obj_remove_flag(panel, LV_OBJ_FLAG_HIDDEN);

    lv_anim_t a;
    lv_anim_init(&a);
    lv_anim_set_var(&a, panel);
    lv_anim_set_values(&a, 600, 200);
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
    lv_anim_set_values(&a, 200, 600);
    lv_anim_set_exec_cb(&a, (lv_anim_exec_xcb_t)lv_obj_set_y);
    lv_anim_set_time(&a, 300);
    lv_anim_set_ready_cb(&a, panel_hide_ready_cb);
    lv_anim_start(&a);
}

void fuel_pullup_panel_create(void) {
    if (panel) return;

    panel = lv_obj_create(lv_layer_top());
    lv_obj_set_size(panel, 1024, 400);
    lv_obj_set_pos(panel, 0, 600);
    lv_obj_remove_flag(panel, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_bg_color(panel, lv_color_hex(0x000000), LV_PART_MAIN);
    lv_obj_set_style_bg_opa(panel, 255, LV_PART_MAIN);
    lv_obj_add_flag(panel, LV_OBJ_FLAG_HIDDEN);

    roller = lv_roller_create(panel);
    lv_roller_set_options(roller, "0\n1\n2\n3\n4\n5\n6\n7\n8\n9", LV_ROLLER_MODE_NORMAL);
    lv_obj_set_size(roller, 100, 380);
    lv_obj_set_pos(roller, 70, 10);
    lv_obj_set_style_text_font(roller, &ui_font_SSaverFont, LV_PART_MAIN);
    lv_obj_set_style_radius(roller, 50, LV_PART_MAIN);
    lv_obj_set_style_bg_opa(roller, 0, LV_PART_MAIN);
    lv_obj_set_style_text_color(roller, lv_color_hex(0x00FFFF), LV_PART_SELECTED);
    lv_obj_add_event_cb(roller, roller_event_cb, LV_EVENT_VALUE_CHANGED, NULL);

    left_arrow = lv_label_create(panel);
    lv_label_set_text(left_arrow, "<");
    lv_obj_set_pos(left_arrow, 5, 200);
    lv_obj_add_flag(left_arrow, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_set_style_text_font(left_arrow, &ui_font_Digital, LV_PART_MAIN);
    lv_obj_set_style_text_color(left_arrow, lv_color_hex(0x9EEFFC), LV_PART_MAIN);
    lv_obj_add_event_cb(left_arrow, left_arrow_cb, LV_EVENT_CLICKED, NULL);

    right_arrow = lv_label_create(panel);
    lv_label_set_text(right_arrow, ">");
    lv_obj_set_pos(right_arrow, 175, 200);
    lv_obj_add_flag(right_arrow, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_set_style_text_font(right_arrow, &ui_font_Digital, LV_PART_MAIN);
    lv_obj_set_style_text_color(right_arrow, lv_color_hex(0x9EEFFC), LV_PART_MAIN);
    lv_obj_add_event_cb(right_arrow, right_arrow_cb, LV_EVENT_CLICKED, NULL);

    fuel_digits[0] = lv_label_create(panel); lv_obj_set_pos(fuel_digits[0], 270, 10); lv_label_set_text(fuel_digits[0], "0");
    fuel_digits[1] = lv_label_create(panel); lv_obj_set_pos(fuel_digits[1], 330, 10); lv_label_set_text(fuel_digits[1], "0");
    lv_obj_t * dot_fuel = lv_label_create(panel); lv_obj_set_pos(dot_fuel, 390, 10); lv_label_set_text(dot_fuel, ".");
    fuel_digits[2] = lv_label_create(panel); lv_obj_set_pos(fuel_digits[2], 420, 10); lv_label_set_text(fuel_digits[2], "0");
    lv_obj_t * l = lv_label_create(panel); lv_obj_set_pos(l, 480, 10); lv_label_set_text(l, "л");

    for (int i = 0; i < 3; i++) {
        lv_obj_set_style_text_font(fuel_digits[i], &ui_font_SSaverFont, LV_PART_MAIN);
        lv_obj_set_style_text_color(fuel_digits[i], lv_color_hex(0x00FFFF), LV_PART_MAIN);
    }

    price_digits[0] = lv_label_create(panel); lv_obj_set_pos(price_digits[0], 600, 10); lv_label_set_text(price_digits[0], "0");
    price_digits[1] = lv_label_create(panel); lv_obj_set_pos(price_digits[1], 660, 10); lv_label_set_text(price_digits[1], "0");
    lv_obj_t * dot_price = lv_label_create(panel); lv_obj_set_pos(dot_price, 720, 10); lv_label_set_text(dot_price, ".");
    price_digits[2] = lv_label_create(panel); lv_obj_set_pos(price_digits[2], 750, 10); lv_label_set_text(price_digits[2], "0");
    price_digits[3] = lv_label_create(panel); lv_obj_set_pos(price_digits[3], 810, 10); lv_label_set_text(price_digits[3], "0");
    lv_obj_t * r = lv_label_create(panel); lv_obj_set_pos(r, 870, 10); lv_label_set_text(r, "р.");

    for (int i = 0; i < 4; i++) {
        lv_obj_set_style_text_font(price_digits[i], &ui_font_SSaverFont, LV_PART_MAIN);
        lv_obj_set_style_text_color(price_digits[i], lv_color_hex(0x00FFFF), LV_PART_MAIN);
    }

    int odo_start_x = 270;
    for (int i = 0; i < 6; i++) {
        odo_digits[i] = lv_label_create(panel);
        lv_obj_set_pos(odo_digits[i], odo_start_x + i * 60, 130);
        lv_label_set_text(odo_digits[i], "0");
        lv_obj_set_style_text_font(odo_digits[i], &ui_font_SSaverFont, LV_PART_MAIN);
        lv_obj_set_style_text_color(odo_digits[i], lv_color_hex(0x00FFFF), LV_PART_MAIN);
    }

    label_full_tank = lv_label_create(panel);
    lv_label_set_text(label_full_tank, "Полный бак");
    lv_obj_set_size(label_full_tank, 350, 35);
    lv_obj_set_pos(label_full_tank, 635, 155);
    lv_obj_add_flag(label_full_tank, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_set_style_text_color(label_full_tank, lv_color_hex(0x18187B), LV_PART_MAIN);
    lv_obj_set_style_bg_color(label_full_tank, lv_color_hex(0x808080), LV_PART_MAIN);
    lv_obj_set_style_radius(label_full_tank, 15, LV_PART_MAIN);
    lv_obj_set_style_text_font(label_full_tank, &ui_font_BaseFont, LV_PART_MAIN);
    lv_obj_add_event_cb(label_full_tank, full_tank_cb, LV_EVENT_CLICKED, NULL);

    label_start_init = lv_label_create(panel);
    lv_label_set_text(label_start_init, "Инициализация");
    lv_obj_set_size(label_start_init, 350, 35);
    lv_obj_set_pos(label_start_init, 635, 195);
    lv_obj_add_flag(label_start_init, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_set_style_text_color(label_start_init, lv_color_hex(0x18187B), LV_PART_MAIN);
    lv_obj_set_style_bg_color(label_start_init, lv_color_hex(0x00FF00), LV_PART_MAIN);
    lv_obj_set_style_radius(label_start_init, 15, LV_PART_MAIN);
    lv_obj_set_style_text_font(label_start_init, &ui_font_BaseFont, LV_PART_MAIN);
    lv_obj_add_event_cb(label_start_init, start_init_cb, LV_EVENT_CLICKED, NULL);

    label_save_ok = lv_label_create(panel);
    lv_label_set_text(label_save_ok, "готово");
    lv_obj_set_pos(label_save_ok, 270, 250);
    lv_obj_add_flag(label_save_ok, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_set_style_text_color(label_save_ok, lv_color_hex(0x00FF00), LV_PART_MAIN);
    lv_obj_set_style_text_font(label_save_ok, &ui_font_SSaverFont, LV_PART_MAIN);
    lv_obj_add_event_cb(label_save_ok, save_ok_cb, LV_EVENT_CLICKED, NULL);

    label_cancel = lv_label_create(panel);
    lv_label_set_text(label_cancel, "отмена");
    lv_obj_set_pos(label_cancel, 647, 247);
    lv_obj_add_flag(label_cancel, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_set_style_text_color(label_cancel, lv_color_hex(0xFF0000), LV_PART_MAIN);
    lv_obj_set_style_text_font(label_cancel, &ui_font_SSaverFont, LV_PART_MAIN);
    lv_obj_add_event_cb(label_cancel, cancel_cb, LV_EVENT_CLICKED, NULL);
}

void fuel_pullup_panel_show(void) {
    if (!panel) return;
    stream_freeze();

    CarData *data = CarData_Get();
    if (data) {
        CarData_Lock(10);
        float fuel = data->fuelValue;
        fuel_liters = (int)fuel;
        fuel_tenths = (int)((fuel - fuel_liters) * 10.0f + 0.5f);

        float price = data->fuelPrice;
        price_rub = (int)price;
        price_kop = (int)((price - price_rub) * 100.0f + 0.5f);

        odo_miles = (uint32_t)round(data->odoKm / 1.609344);
        CarData_Unlock();
    }

    set_digit_label(fuel_digits[0], fuel_liters / 10);
    set_digit_label(fuel_digits[1], fuel_liters % 10);
    set_digit_label(fuel_digits[2], fuel_tenths);
    set_digit_label(price_digits[0], price_rub / 10);
    set_digit_label(price_digits[1], price_rub % 10);
    set_digit_label(price_digits[2], price_kop / 10);
    set_digit_label(price_digits[3], price_kop % 10);

    int temp_odo = odo_miles;
    for (int i = 5; i >= 0; i--) {
        set_digit_label(odo_digits[i], temp_odo % 10);
        temp_odo /= 10;
    }

    fuel_changed = price_changed = odo_changed = false;
    is_full_tank = false;
    if (label_full_tank) lv_obj_set_style_bg_color(label_full_tank, lv_color_hex(0x808080), LV_PART_MAIN);

    current_digit_index = DIGIT_FUEL_TENS;
    highlight_active_digit();
    update_roller_to_current();

    panel_show_anim();
}

void fuel_pullup_panel_hide(void) {
    if (!panel) return;
    panel_hide_anim();
    stream_unfreeze();
}