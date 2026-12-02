#include <stdio.h>
#include "esp_err.h"

#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

#include "servo.h"
#include "sensors.h"
#include "limit_switch.h"
#include "system_tasks.h"
#include "wifi_manager.h"
#include "web_server.h"
#include "mqtt_manager.h"

// Tarea de comunicación
static void vNetworkTask(void *arg)
{
    bool mqtt_started = false;

    TickType_t last_publish = xTaskGetTickCount();

    while (1)
    {
        if (wifi_manager_is_connected())
        {
            // Iniciar servidor HTTP
            if (!web_server_is_running())
            {
                esp_err_t err = web_server_start();

                if (err != ESP_OK)
                {
                    printf("Error servidor HTTP: %s\n",
                           esp_err_to_name(err));
                }
            }

            // Iniciar cliente MQTT
            if (!mqtt_started)
            {
                esp_err_t err = mqtt_manager_start();

                if (err == ESP_OK)
                {
                    mqtt_started = true;
                }
                else
                {
                    printf("Error MQTT: %s\n",
                           esp_err_to_name(err));
                }
            }

            // Publicación periódica MQTT
            if (mqtt_started &&
                mqtt_manager_is_connected())
            {
                TickType_t now = xTaskGetTickCount();

                if ((now - last_publish) >=
                    pdMS_TO_TICKS(MQTT_PUBLISH_PERIOD_MS))
                {
                    last_publish = now;

                    esp_err_t err =
                        mqtt_manager_publish_telemetry();

                    if (err != ESP_OK)
                    {
                        printf("Error publicando MQTT: %s\n",
                               esp_err_to_name(err));
                    }
                }
            }
        }
        else
        {
            // Detener servidor HTTP
            if (web_server_is_running())
            {
                web_server_stop();
            }

            // Detener cliente MQTT
            if (mqtt_started)
            {
                esp_err_t err = mqtt_manager_stop();

                if (err == ESP_OK)
                {
                    mqtt_started = false;
                }
                else
                {
                    printf("Error deteniendo MQTT: %s\n",
                           esp_err_to_name(err));
                }
            }
        }

        vTaskDelay(pdMS_TO_TICKS(1000));
    }
}

// Función principal
void app_main(void)
{
    printf("\n");
    printf("================================\n");
    printf("     SMARTBLINDS SYSTEM\n");
    printf("================================\n");

    // Inicializar servomotor
    ESP_ERROR_CHECK(servo_init());

    // Inicializar sensores
    ESP_ERROR_CHECK(sensors_init());

    // Inicializar microswitch
    ESP_ERROR_CHECK(limit_switch_init());

    // Inicializar tareas de control y FSM
    ESP_ERROR_CHECK(system_tasks_init());

    // Inicializar comunicación Wi-Fi
    esp_err_t wifi_err = wifi_manager_init();

    if (wifi_err == ESP_OK)
    {
        // Crear tarea de comunicación en Core 0
        if (xTaskCreatePinnedToCore(
                vNetworkTask,
                "NetworkTask",
                TASK_STACK_SIZE,
                NULL,
                NETWORK_TASK_PRIO,
                NULL,
                NETWORK_CORE) != pdPASS)
        {
            printf("Error al crear NetworkTask\n");
        }
    }
    else
    {
        printf("Error al inicializar Wi-Fi: %s\n",
               esp_err_to_name(wifi_err));
    }

    printf("Inicializacion del sistema finalizada\n");
}