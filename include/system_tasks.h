#ifndef SYSTEM_TASKS_H
#define SYSTEM_TASKS_H

#include "esp_err.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "freertos/queue.h"
#include "freertos/semphr.h"
#include "sensors.h"

// Configuración de núcleos
#define CONTROL_CORE       1
#define NETWORK_CORE       0

// Prioridades de las tareas
#define SENSOR_TASK_PRIO   4
#define FSM_TASK_PRIO      5
#define NETWORK_TASK_PRIO  3

// Configuración de memoria y cola
#define TASK_STACK_SIZE    4096
#define SENSOR_QUEUE_SIZE  10

// Tiempo máximo para enviar comandos
#define COMMAND_TIMEOUT_MS 100

// Comandos de control remoto
typedef enum
{
    CMD_MANUAL_ANGLE,
    CMD_AUTO_MODE,
    CMD_RESET
} system_command_t;

// Recursos de sincronización
extern QueueHandle_t xSensorQueue;
extern SemaphoreHandle_t xStateMutex;

// Inicialización del sistema
esp_err_t system_tasks_init(void);

// Envío de comandos hacia la FSM
esp_err_t system_send_command(
    system_command_t command,
    int angle
);

#endif