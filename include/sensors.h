#ifndef SENSORS_H
#define SENSORS_H

#include <stdint.h>
#include "esp_err.h"
#include "esp_adc/adc_oneshot.h"

// Configuración de los sensores
#define LIGHT_GPIO       34
#define TEMP_GPIO        35

#define LIGHT_CHANNEL    ADC_CHANNEL_6
#define TEMP_CHANNEL     ADC_CHANNEL_7

#define SENSOR_PERIOD_MS 500

// Estructura de datos de los sensores
typedef struct
{
    float temp_c;
    float light_pct;
    int64_t timestamp_ms;

} sensor_data_t;

// Funciones públicas
esp_err_t sensors_init(void);
esp_err_t sensors_read(sensor_data_t *data);

#endif