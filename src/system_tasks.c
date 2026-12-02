#include <stdio.h>
#include "system_tasks.h"
#include "limit_switch.h"
#include "fsm.h"

// Recursos de sincronización
QueueHandle_t xSensorQueue = NULL;
SemaphoreHandle_t xStateMutex = NULL;

// Tipos de mensajes
typedef enum
{
    MSG_SENSOR,
    MSG_TICK,
    MSG_LIMIT,
    MSG_COMMAND
} message_type_t;

// Estructura de mensajes de la cola
typedef struct
{
    message_type_t type;
    sensor_data_t data;
    system_command_t command;
    int angle;
} system_message_t;

// Enviar comandos hacia la FSM
esp_err_t system_send_command(
    system_command_t command,
    int angle)
{
    if (xSensorQueue == NULL)
        return ESP_ERR_INVALID_STATE;

    switch (command)
    {
        case CMD_MANUAL_ANGLE:
        case CMD_AUTO_MODE:
        case CMD_RESET:
            break;

        default:
            return ESP_ERR_INVALID_ARG;
    }

    system_message_t message = {
        .type = MSG_COMMAND,
        .command = command,
        .angle = angle
    };

    if (xQueueSend(
            xSensorQueue,
            &message,
            pdMS_TO_TICKS(COMMAND_TIMEOUT_MS)
        ) != pdTRUE)
    {
        return ESP_ERR_TIMEOUT;
    }

    return ESP_OK;
}

// Procesar comandos de control remoto
static void process_command(
    const system_message_t *message)
{
    switch (message->command)
    {
        case CMD_MANUAL_ANGLE:

            fsm_set_manual_angle(message->angle);
            break;

        case CMD_AUTO_MODE:

            fsm_process_event(EVENT_AUTO_MODE);
            break;

        case CMD_RESET:

            fsm_process_event(EVENT_RESET);
            break;

        default:
            break;
    }
}

// Tarea productora de sensores
static void vSensorTask(void *arg)
{
    system_message_t message = {
        .type = MSG_SENSOR
    };

    while (1)
    {
        if (sensors_read(&message.data) == ESP_OK)
        {
            if (xQueueSend(
                    xSensorQueue,
                    &message,
                    0
                ) != pdTRUE)
            {
                printf("Advertencia: Cola llena\n");
            }
        }

        vTaskDelay(
            pdMS_TO_TICKS(SENSOR_PERIOD_MS)
        );
    }
}

// Tarea periódica de temporización
static void vTickTask(void *arg)
{
    system_message_t message = {
        .type = MSG_TICK
    };

    TickType_t last_wake = xTaskGetTickCount();

    while (1)
    {
        xQueueSend(xSensorQueue, &message, 0);

        vTaskDelayUntil(
            &last_wake,
            pdMS_TO_TICKS(CAL_STEP_MS)
        );
    }
}

// Tarea de la máquina de estados
static void vFsmTask(void *arg)
{
    system_message_t message;
    fsm_data_t snapshot;

    while (1)
    {
        if (xQueueReceive(
                xSensorQueue,
                &message,
                portMAX_DELAY
            ) == pdTRUE)
        {
            xSemaphoreTake(
                xStateMutex,
                portMAX_DELAY
            );

            switch (message.type)
            {
                case MSG_SENSOR:

                    fsm_update_sensors(
                        &message.data
                    );

                    break;

                case MSG_TICK:

                    fsm_tick();
                    break;

                case MSG_LIMIT:

                    fsm_process_event(
                        EVENT_LIMIT_TRIGGERED
                    );

                    break;

                case MSG_COMMAND:

                    process_command(&message);
                    break;

                default:
                    break;
            }

            snapshot = fsm_get_data();

            xSemaphoreGive(xStateMutex);

            if (message.type == MSG_SENSOR)
            {
                printf(
                    "Estado: %d | Temp: %.2f C | "
                    "Luz: %.2f %% | Servo: %d grados\n",
                    snapshot.state,
                    snapshot.temperature,
                    snapshot.light,
                    snapshot.servo_angle
                );
            }
        }
    }
}

// Tarea de seguridad
static void vLimitTask(void *arg)
{
    system_message_t message = {
        .type = MSG_LIMIT
    };

    // Detectar límite presionado al arrancar
    if (limit_switch_is_pressed())
    {
        xSemaphoreGive(xLimitSemaphore);
    }

    while (1)
    {
        if (xSemaphoreTake(
                xLimitSemaphore,
                portMAX_DELAY
            ) == pdTRUE)
        {
            // Antirrebote
            vTaskDelay(
                pdMS_TO_TICKS(LIMIT_DEBOUNCE_MS)
            );

            if (limit_switch_is_pressed())
            {
                // Priorizar evento de seguridad
                xQueueSendToFront(
                    xSensorQueue,
                    &message,
                    portMAX_DELAY
                );
            }

            xSemaphoreTake(xLimitSemaphore, 0);
        }
    }
}

// Inicialización de recursos y tareas
esp_err_t system_tasks_init(void)
{
    // Crear cola de mensajes
    xSensorQueue = xQueueCreate(
        SENSOR_QUEUE_SIZE,
        sizeof(system_message_t)
    );

    // Crear mutex
    xStateMutex = xSemaphoreCreateMutex();

    if (xSensorQueue == NULL ||
        xStateMutex == NULL)
    {
        return ESP_ERR_NO_MEM;
    }

    // Inicializar FSM
    esp_err_t err = fsm_init();

    if (err != ESP_OK)
        return err;

    // Crear tarea FSM
    if (xTaskCreatePinnedToCore(
            vFsmTask,
            "FsmTask",
            TASK_STACK_SIZE,
            NULL,
            FSM_TASK_PRIO,
            NULL,
            CONTROL_CORE
        ) != pdPASS)
    {
        return ESP_ERR_NO_MEM;
    }

    // Crear tarea de seguridad
    if (xTaskCreatePinnedToCore(
            vLimitTask,
            "LimitTask",
            TASK_STACK_SIZE,
            NULL,
            LIMIT_TASK_PRIO,
            NULL,
            LIMIT_TASK_CORE
        ) != pdPASS)
    {
        return ESP_ERR_NO_MEM;
    }

    // Crear tarea productora
    if (xTaskCreatePinnedToCore(
            vSensorTask,
            "SensorTask",
            TASK_STACK_SIZE,
            NULL,
            SENSOR_TASK_PRIO,
            NULL,
            CONTROL_CORE
        ) != pdPASS)
    {
        return ESP_ERR_NO_MEM;
    }

    // Crear tarea de temporización
    if (xTaskCreatePinnedToCore(
            vTickTask,
            "TickTask",
            2048,
            NULL,
            4,
            NULL,
            CONTROL_CORE
        ) != pdPASS)
    {
        return ESP_ERR_NO_MEM;
    }

    return ESP_OK;
}