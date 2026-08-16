#ifndef CLOCK_VIEW_MODEL_H
#define CLOCK_VIEW_MODEL_H

#include "lvgl.h"

#ifdef __cplusplus
extern "C" {
#endif

void clock_view_model_init(void);
void clock_view_model_init_subject(void);
lv_subject_t * clock_view_model_get_subject(void);

#ifdef __cplusplus
}
#endif

#endif // CLOCK_VIEW_MODEL_H