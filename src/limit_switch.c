#include "limit_switch.h"
#include "driver/gpio.h"
#include "esp_attr.h"

// Semáforo binario
SemaphoreHandle_t xLimitSemaphore = NULL;

// Rutina de interrupción (ISR)
static void IRAM_ATTR limit_switch_isr(void *arg)
{
    BaseType_t xHigherPriorityTaskWoken = pdFALSE;

    xSemaphoreGiveFromISR(
        xLimitSemaphore,
        &xHigherPriorityTaskWoken
    );

    if (xHigherPriorityTaskWoken == pdTRUE)
    {
        portYIELD_FROM_ISR();
    }
}

// Inicialización del micro switch
esp_err_t limit_switch_init(void)
{
    xLimitSemaphore = xSemaphoreCreateBinary();

    if (xLimitSemaphore == NULL)
        return ESP_ERR_NO_MEM;

    gpio_config_t config = {
        .pin_bit_mask = (1ULL << LIMIT_GPIO),
        .mode = GPIO_MODE_INPUT,
        .pull_up_en = GPIO_PULLUP_ENABLE,
        .pull_down_en = GPIO_PULLDOWN_DISABLE,
        .intr_type = GPIO_INTR_NEGEDGE
    };

    esp_err_t err = gpio_config(&config);

    if (err != ESP_OK)
        return err;

    err = gpio_install_isr_service(0);

    if (err != ESP_OK && err != ESP_ERR_INVALID_STATE)
        return err;

    return gpio_isr_handler_add(
        LIMIT_GPIO,
        limit_switch_isr,
        NULL
    );
}

// Consultar el estado del micro switch
bool limit_switch_is_pressed(void)
{
    return gpio_get_level(LIMIT_GPIO) == 0;
}