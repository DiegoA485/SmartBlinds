#include "sensors.h"
#include "esp_timer.h"
#include "esp_adc/adc_cali.h"
#include "esp_adc/adc_cali_scheme.h"

static adc_oneshot_unit_handle_t adc_handle;
static adc_cali_handle_t cali_handle;

// Inicialización de los sensores
esp_err_t sensors_init(void)
{
    adc_oneshot_unit_init_cfg_t adc_config = {
        .unit_id = ADC_UNIT_1
    };

    esp_err_t err = adc_oneshot_new_unit(
        &adc_config, &adc_handle
    );

    if (err != ESP_OK)
        return err;

    adc_oneshot_chan_cfg_t channel_config = {
        .bitwidth = ADC_BITWIDTH_12,
        .atten = ADC_ATTEN_DB_12
    };

    err = adc_oneshot_config_channel(
        adc_handle, LIGHT_CHANNEL, &channel_config
    );

    if (err != ESP_OK)
        return err;

    err = adc_oneshot_config_channel(
        adc_handle, TEMP_CHANNEL, &channel_config
    );

    if (err != ESP_OK)
        return err;

    // Calibración del ADC
    adc_cali_line_fitting_config_t cali_config = {
        .unit_id = ADC_UNIT_1,
        .atten = ADC_ATTEN_DB_12,
        .bitwidth = ADC_BITWIDTH_12,
        .default_vref = 1100
    };

    return adc_cali_create_scheme_line_fitting(
        &cali_config, &cali_handle
    );
}

// Lectura de los sensores
esp_err_t sensors_read(sensor_data_t *data)
{
    if (data == NULL)
        return ESP_ERR_INVALID_ARG;

    int light_raw;
    int temp_raw;
    int temp_mv;

    esp_err_t err = adc_oneshot_read(
        adc_handle, LIGHT_CHANNEL, &light_raw
    );

    if (err != ESP_OK)
        return err;

    err = adc_oneshot_read(
        adc_handle, TEMP_CHANNEL, &temp_raw
    );

    if (err != ESP_OK)
        return err;

    err = adc_cali_raw_to_voltage(
        cali_handle, temp_raw, &temp_mv
    );

    if (err != ESP_OK)
        return err;

    // Intensidad lumínica relativa
    data->light_pct = (light_raw / 4095.0f) * 100.0f;

    // Conversión de temperatura TMP36
    data->temp_c = (temp_mv - 500.0f) / 10.0f;

    // Tiempo transcurrido desde el arranque
    data->timestamp_ms = esp_timer_get_time() / 1000;

    return ESP_OK;
}