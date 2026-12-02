#include "servo.h"
#include "driver/ledc.h"

#define SERVO_MODE       LEDC_LOW_SPEED_MODE
#define SERVO_TIMER      LEDC_TIMER_1
#define SERVO_CHANNEL    LEDC_CHANNEL_4
#define SERVO_RESOLUTION LEDC_TIMER_16_BIT
#define SERVO_MAX_DUTY   65535U

// Inicialización del PWM
esp_err_t servo_init(void)
{
    ledc_timer_config_t timer = {
        .speed_mode = SERVO_MODE,
        .timer_num = SERVO_TIMER,
        .duty_resolution = SERVO_RESOLUTION,
        .freq_hz = SERVO_FREQ,
        .clk_cfg = LEDC_AUTO_CLK
    };

    esp_err_t err = ledc_timer_config(&timer);

    if (err != ESP_OK)
        return err;

    ledc_channel_config_t channel = {
        .gpio_num = SERVO_GPIO,
        .speed_mode = SERVO_MODE,
        .channel = SERVO_CHANNEL,
        .timer_sel = SERVO_TIMER,
        .intr_type = LEDC_INTR_DISABLE,
        .duty = 0,
        .hpoint = 0
    };

    return ledc_channel_config(&channel);
}

// Control de posición angular
esp_err_t servo_set_angle(float angle)
{
    if (!(angle >= SERVO_MIN_ANGLE &&
          angle <= SERVO_MAX_ANGLE))
    {
        return ESP_ERR_INVALID_ARG;
    }

    float pulse_us = SERVO_MIN_US +
        (angle / 180.0f) *
        (SERVO_MAX_US - SERVO_MIN_US);

    uint32_t duty = (uint32_t)(
        pulse_us * SERVO_FREQ *
        SERVO_MAX_DUTY / 1000000.0f
    );

    esp_err_t err = ledc_set_duty(
        SERVO_MODE,
        SERVO_CHANNEL,
        duty
    );

    if (err != ESP_OK)
        return err;

    return ledc_update_duty(
        SERVO_MODE,
        SERVO_CHANNEL
    );
}

// Desactivación de la señal PWM
esp_err_t servo_stop(void)
{
    return ledc_stop(
        SERVO_MODE,
        SERVO_CHANNEL,
        0
    );
}