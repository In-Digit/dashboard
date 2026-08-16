#ifndef BRIGHTNESS_CONTROLLER_H
#define BRIGHTNESS_CONTROLLER_H

#ifdef __cplusplus
extern "C" {
#endif

void brightness_controller_init(void);
void brightness_controller_pause(void);
void brightness_controller_resume(void);

#ifdef __cplusplus
}
#endif

#endif