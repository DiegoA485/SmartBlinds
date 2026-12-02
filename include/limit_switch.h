#ifndef LIMIT_SWITCH_H
#define LIMIT_SWITCH_H

#include <stdbool.h>
#include "esp_err.h"
#include "freertos/FreeRTOS.h"
#include "freertos/semphr.h"

// Configuración del micro switch
#define LIMIT_GPIO         18
#define LIMIT_DEBOUNCE_MS  25
#define LIMIT_TASK_CORE    1
#define LIMIT_TASK_PRIO    7

// Semáforo binario
extern SemaphoreHandle_t xLimitSemaphore;

// Funciones públicas
esp_err_t limit_switch_init(void);
bool limit_switch_is_pressed(void);

#endif