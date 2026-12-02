#ifndef FSM_H
#define FSM_H

#include <stdbool.h>
#include <stdint.h>
#include "esp_err.h"
#include "sensors.h"

// Parámetros de calibración
#define CAL_START_ANGLE       90
#define CAL_MIN_ANGLE         0
#define CAL_STEP_ANGLE        1
#define CAL_STEP_MS           50
#define CAL_TIMEOUT_MS        10000
#define FAULT_BACKOFF_ANGLE   15

// Estados del sistema
typedef enum
{
    STATE_CALIBRATING,
    STATE_IDLE,
    STATE_AUTO_ADJUST,
    STATE_MANUAL_OVERRIDE,
    STATE_FAULT_LIMIT
} fsm_state_t;

// Eventos del sistema
typedef enum
{
    EVENT_NONE,
    EVENT_SENSOR_UPDATE,
    EVENT_LIMIT_TRIGGERED,
    EVENT_CALIBRATION_DONE,
    EVENT_MANUAL_COMMAND,
    EVENT_AUTO_MODE,
    EVENT_RESET
} fsm_event_t;

// Información compartida del sistema
typedef struct
{
    fsm_state_t state;
    float temperature;
    float light;
    int servo_angle;
    bool calibrated;
    bool fault;
} fsm_data_t;

// Funciones públicas
esp_err_t fsm_init(void);
void fsm_process_event(fsm_event_t event);
void fsm_update_sensors(const sensor_data_t *data);
void fsm_set_manual_angle(int angle);
fsm_data_t fsm_get_data(void);
void fsm_tick(void);

#endif