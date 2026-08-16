#ifndef FUEL_PULLUP_PANEL_H
#define FUEL_PULLUP_PANEL_H

#include "lvgl.h"

#ifdef __cplusplus
extern "C" {
#endif

/**
 * @brief Создать панель заправки (один раз при старте).
 */
void fuel_pullup_panel_create(void);

/**
 * @brief Показать панель с анимацией выезда снизу.
 */
void fuel_pullup_panel_show(void);

/**
 * @brief Скрыть панель (с анимацией или без).
 */
void fuel_pullup_panel_hide(void);

#ifdef __cplusplus
}
#endif

#endif