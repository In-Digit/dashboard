#ifndef CLIMATE_PULLUP_PANEL_H
#define CLIMATE_PULLUP_PANEL_H

#include "lvgl.h"

#ifdef __cplusplus
extern "C" {
#endif

void climate_pullup_panel_create(void);
void climate_pullup_panel_show(void);
void climate_pullup_panel_hide(void);

#ifdef __cplusplus
}
#endif

#endif