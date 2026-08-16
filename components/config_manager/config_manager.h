#ifndef CONFIG_MANAGER_H
#define CONFIG_MANAGER_H

#include "CarData.h"
#include <stddef.h>

#ifdef __cplusplus
extern "C" {
#endif

bool config_load_from_sd(CarData *data);
bool config_save_to_sd(const CarData *data);

#ifdef __cplusplus
}
#endif

#endif