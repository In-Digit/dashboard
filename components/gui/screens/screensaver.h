#ifndef SCREENSAVER_H
#define SCREENSAVER_H

#include "lvgl.h"

#ifdef __cplusplus
extern "C" {
#endif

/**
 * @brief Создать экран-заставку с логотипом и статусной строкой.
 *        Вызывается один раз при старте, до подключения к шлюзу.
 */
void screensaver_create(void);

/**
 * @brief Установить текст статуса на заставке.
 *        Потокобезопасна, можно вызывать из любого потока.
 * @param text Строка для отображения.
 */
void screensaver_set_status(const char *text);

/**
 * @brief Получить указатель на экран заставки.
 */
lv_obj_t * screensaver_get_screen(void);

#ifdef __cplusplus
}
#endif

#endif