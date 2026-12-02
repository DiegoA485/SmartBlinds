#ifndef SERVO_H
#define SERVO_H

#include "esp_err.h"

// Configuración del servomotor
#define SERVO_GPIO       4
#define SERVO_FREQ       50
#define SERVO_MIN_US     500
#define SERVO_MAX_US     2500
#define SERVO_MIN_ANGLE  0
#define SERVO_MAX_ANGLE  180

// Funciones públicas
esp_err_t servo_init(void);
esp_err_t servo_set_angle(float angle);
esp_err_t servo_stop(void);

#endif