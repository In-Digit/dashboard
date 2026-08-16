#include "clock_view_model.h"
#include "rx8025_rtc.h"
#include "screens/ui_mainScreen.h"
#include <stdio.h>
#include <string.h>
#include <time.h>
#include <sys/time.h>

static lv_timer_t * clock_timer = NULL;
static char time_str[9] = "00:00:00";

static void clock_timer_cb(lv_timer_t * timer) {
    struct timeval tv;
    gettimeofday(&tv, NULL);
    struct tm * tm_info = localtime(&tv.tv_sec);

    snprintf(time_str, sizeof(time_str), "%02d:%02d:%02d",
             tm_info->tm_hour, tm_info->tm_min, tm_info->tm_sec);

    fiona_set_time_digit(time_str);
}

void clock_view_model_init(void) {
    clock_timer = lv_timer_create(clock_timer_cb, 1000, NULL);
    clock_timer_cb(NULL);
}