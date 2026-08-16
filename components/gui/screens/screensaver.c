#include "screensaver.h"
#include "../ui.h"
#include <string.h>
#include <stdlib.h>
#include "esp_log.h"

static lv_obj_t *saver_screen = NULL;
static lv_obj_t *logo_img = NULL;
static lv_obj_t *status_label = NULL;

/* ---------- буфер для статусной строки (потокобезопасный) ---------- */
static char status_buf[256] = "";
static bool status_pending = false;
static uint32_t status_set_time = 0;

/* ---------- внутренний LVGL-таймер для обновления метки ---------- */
static lv_timer_t *status_timer = NULL;

/* ---------- обёртка для анимации прозрачности логотипа ---------- */
static void anim_logo_cb(void *obj, int32_t v)
{
    lv_obj_set_style_opa((lv_obj_t *)obj, (lv_opa_t)v, LV_PART_MAIN);
}

/* ---------- колбэк таймера: подхватывает буфер и обновляет метку ---------- */
static void status_timer_cb(lv_timer_t *t)
{
    if (status_pending && status_label) {
        lv_label_set_text(status_label, status_buf);
        status_pending = false;
        status_set_time = lv_tick_get();
    }

    /* Автоматическая очистка через 15 секунд (как в dashboard_view_model) */
    if (!status_pending && status_label && (lv_tick_get() - status_set_time > 15000)) {
        lv_label_set_text(status_label, "");
    }
}

/* ---------- публичная функция (потокобезопасна) ---------- */
void screensaver_set_status(const char *text)
{
    if (!text) return;
    strncpy(status_buf, text, sizeof(status_buf) - 1);
    status_buf[sizeof(status_buf) - 1] = '\0';
    status_pending = true;
    status_set_time = lv_tick_get();
}

/* ---------- создание заставки ---------- */
void screensaver_create(void)
{
    // Экран
    saver_screen = lv_obj_create(NULL);
    lv_obj_remove_flag(saver_screen, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_bg_color(saver_screen, lv_color_hex(0x000000), LV_PART_MAIN);
    lv_obj_set_style_bg_opa(saver_screen, 255, LV_PART_MAIN);

    // Логотип Ford
    logo_img = lv_image_create(saver_screen);
    lv_image_set_src(logo_img, &ui_img_fordlogo_png);
    lv_obj_align(logo_img, LV_ALIGN_CENTER, 0, -30);
    lv_obj_set_style_opa(logo_img, LV_OPA_TRANSP, LV_PART_MAIN);

    // Анимация пульсации
    lv_anim_t a;
    lv_anim_init(&a);
    lv_anim_set_var(&a, logo_img);
    lv_anim_set_exec_cb(&a, anim_logo_cb);
    lv_anim_set_values(&a, LV_OPA_TRANSP, LV_OPA_COVER);
    lv_anim_set_duration(&a, 1500);
    lv_anim_set_playback_duration(&a, 1500);
    lv_anim_set_repeat_count(&a, LV_ANIM_REPEAT_INFINITE);
    lv_anim_start(&a);

    // Метка статуса
    status_label = lv_label_create(saver_screen);
    lv_obj_align(status_label, LV_ALIGN_BOTTOM_MID, 0, -30);
    lv_obj_set_style_text_color(status_label, lv_color_hex(0xFFFF00), LV_PART_MAIN);
    lv_obj_set_style_text_font(status_label, &ui_font_BaseFont, LV_PART_MAIN);
    lv_label_set_text(status_label, "Запуск системы...");

    // Запускаем таймер обновления (100 мс)
    status_timer = lv_timer_create(status_timer_cb, 100, NULL);
}

/* ---------- получение экрана заставки ---------- */
lv_obj_t *screensaver_get_screen(void)
{
    return saver_screen;
}