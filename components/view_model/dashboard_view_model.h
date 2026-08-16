#ifndef DASHBOARD_VIEW_MODEL_H
#define DASHBOARD_VIEW_MODEL_H

#include "lvgl.h"
#include "CarData.h"

#ifdef __cplusplus
extern "C" {
#endif

void dashboard_view_model_init(void);

lv_subject_t * dashboard_view_model_get_subject_speed(void);
lv_subject_t * dashboard_view_model_get_subject_rpm(void);
lv_subject_t * dashboard_view_model_get_subject_temp(void);
lv_subject_t * dashboard_view_model_get_subject_battery(void);
lv_subject_t * dashboard_view_model_get_subject_fuel(void);
lv_subject_t * dashboard_view_model_get_subject_lph(void);
lv_subject_t * dashboard_view_model_get_subject_odo(void);
lv_subject_t * dashboard_view_model_get_subject_range(void);
lv_subject_t * dashboard_view_model_get_subject_throttle(void);
lv_subject_t * dashboard_view_model_get_subject_accel(void);
lv_subject_t * dashboard_view_model_get_subject_trip_time(void);
lv_subject_t * dashboard_view_model_get_subject_trip_pause(void);
lv_subject_t * dashboard_view_model_get_subject_trip_dist(void);
lv_subject_t * dashboard_view_model_get_subject_trip_fuel(void);

lv_subject_t * dashboard_view_model_get_subject_fan1_pwm(void);
lv_subject_t * dashboard_view_model_get_subject_fan_mode(void);
lv_subject_t * dashboard_view_model_get_subject_flags(void);
lv_subject_t * dashboard_view_model_get_subject_connected(void);
lv_subject_t * dashboard_view_model_get_subject_cat_image(void);

void dashboard_view_model_pause_sync(void);
void dashboard_view_model_resume_sync(void);

void set_status_text(const char *msg);

#ifdef __cplusplus
}
#endif

#endif