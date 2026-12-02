#include "mqtt_manager.h"
#include "system_tasks.h"
#include "fsm.h"

#include "mqtt_client.h"
#include "esp_log.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdatomic.h>
#include <math.h>

static const char *TAG = "MQTT_MANAGER";

// Cliente MQTT
static esp_mqtt_client_handle_t client = NULL;

// Estado de conexión
static atomic_bool mqtt_connected = false;

// Convertir estado FSM a texto
static const char *state_to_string(fsm_state_t state)
{
    switch (state)
    {
        case STATE_CALIBRATING:
            return "CALIBRATING";

        case STATE_IDLE:
            return "IDLE";

        case STATE_AUTO_ADJUST:
            return "AUTO_ADJUST";

        case STATE_MANUAL_OVERRIDE:
            return "MANUAL_OVERRIDE";

        case STATE_FAULT_LIMIT:
            return "FAULT_LIMIT";

        default:
            return "UNKNOWN";
    }
}

// Procesar comandos recibidos
static void process_mqtt_command(const char *message)
{
    system_command_t command;
    int angle = 0;

    if (strcmp(message, "auto") == 0)
    {
        command = CMD_AUTO_MODE;
    }
    else if (strcmp(message, "reset") == 0)
    {
        command = CMD_RESET;
    }
    else if (strncmp(message, "manual=", 7) == 0)
    {
        char *end;

        long value = strtol(
            message + 7,
            &end,
            10
        );

        if (end == message + 7 ||
            *end != '\0' ||
            value < 15 ||
            value > 90)
        {
            ESP_LOGW(TAG, "Angulo invalido");
            return;
        }

        command = CMD_MANUAL_ANGLE;
        angle = (int)value;
    }
    else
    {
        ESP_LOGW(TAG, "Comando desconocido");
        return;
    }

    // Consultar estado actual
    if (xSemaphoreTake(
            xStateMutex,
            pdMS_TO_TICKS(100)
        ) != pdTRUE)
    {
        ESP_LOGW(TAG, "Sistema ocupado");
        return;
    }

    fsm_data_t snapshot = fsm_get_data();

    xSemaphoreGive(xStateMutex);

    // Validar condiciones del sistema
    if (command != CMD_RESET &&
        (!snapshot.calibrated || snapshot.fault))
    {
        ESP_LOGW(TAG, "Control no disponible");
        return;
    }

    if (command == CMD_RESET &&
        snapshot.state == STATE_CALIBRATING)
    {
        ESP_LOGW(TAG, "Calibracion en progreso");
        return;
    }

    // Enviar comando hacia la FSM
    esp_err_t err = system_send_command(
        command,
        angle
    );

    if (err == ESP_OK)
    {
        ESP_LOGI(
            TAG,
            "Comando enviado a FSM: %s",
            message
        );
    }
    else
    {
        ESP_LOGW(TAG, "Error al enviar comando");
    }
}

// Manejador de eventos MQTT
static void mqtt_event_handler(
    void *handler_args,
    esp_event_base_t base,
    int32_t event_id,
    void *event_data)
{
    esp_mqtt_event_handle_t event =
        (esp_mqtt_event_handle_t)event_data;

    switch ((esp_mqtt_event_id_t)event_id)
    {
        case MQTT_EVENT_CONNECTED:

            atomic_store(&mqtt_connected, true);

            ESP_LOGI(TAG, "Broker MQTT conectado");

            esp_mqtt_client_subscribe(
                event->client,
                MQTT_TOPIC_COMMAND,
                0
            );

            break;

        case MQTT_EVENT_DISCONNECTED:

            atomic_store(&mqtt_connected, false);

            ESP_LOGW(TAG, "Broker MQTT desconectado");

            break;

        case MQTT_EVENT_DATA:
        {
            // Verificar topic
            if (event->topic_len !=
                strlen(MQTT_TOPIC_COMMAND))
            {
                break;
            }

            if (strncmp(
                    event->topic,
                    MQTT_TOPIC_COMMAND,
                    event->topic_len
                ) != 0)
            {
                break;
            }

            // Ignorar comandos retenidos
            if (event->retain)
            {
                ESP_LOGW(TAG, "Comando retenido ignorado");
                break;
            }

            char message[64];

            // Validar tamaño y mensaje completo
            if (event->data_len <= 0 ||
                event->data_len >= sizeof(message) ||
                event->current_data_offset != 0 ||
                event->data_len != event->total_data_len)
            {
                ESP_LOGW(TAG, "Mensaje invalido");
                break;
            }

            if (memchr(event->data, '\0',
                       event->data_len) != NULL)
            {
                break;
            }

            memcpy(
                message,
                event->data,
                event->data_len
            );

            message[event->data_len] = '\0';

            process_mqtt_command(message);

            break;
        }

        case MQTT_EVENT_ERROR:

            ESP_LOGE(TAG, "Error de comunicacion MQTT");

            break;

        default:
            break;
    }
}

// Inicializar cliente MQTT
esp_err_t mqtt_manager_start(void)
{
    esp_mqtt_client_config_t config = {
    .broker.address.uri = MQTT_BROKER_URI,
    .credentials.client_id = MQTT_CLIENT_ID,
    .credentials.username = MQTT_USERNAME,
    .credentials.authentication.password = MQTT_PASSWORD
};

    client = esp_mqtt_client_init(&config);

    if (client == NULL)
        return ESP_FAIL;

    esp_err_t err = esp_mqtt_client_register_event(
        client,
        ESP_EVENT_ANY_ID,
        mqtt_event_handler,
        NULL
    );

    if (err != ESP_OK)
    {
        esp_mqtt_client_destroy(client);
        client = NULL;
        return err;
    }

    err = esp_mqtt_client_start(client);

    if (err != ESP_OK)
    {
        esp_mqtt_client_destroy(client);
        client = NULL;
        return err;
    }

    ESP_LOGI(TAG, "Cliente MQTT iniciado");

    return ESP_OK;
}

// Detener cliente MQTT
esp_err_t mqtt_manager_stop(void)
{
    if (client == NULL)
        return ESP_OK;

    esp_err_t err = esp_mqtt_client_stop(client);

    if (err != ESP_OK)
        return err;

    atomic_store(&mqtt_connected, false);

    err = esp_mqtt_client_destroy(client);

    if (err != ESP_OK)
        return err;

    client = NULL;

    ESP_LOGI(TAG, "Cliente MQTT detenido");

    return ESP_OK;
}

// Consultar estado de conexión
bool mqtt_manager_is_connected(void)
{
    return atomic_load(&mqtt_connected);
}

// Publicar información del sistema
esp_err_t mqtt_manager_publish_telemetry(void)
{
    if (client == NULL ||
        !mqtt_manager_is_connected())
    {
        return ESP_ERR_INVALID_STATE;
    }

    fsm_data_t snapshot;

    // Proteger datos compartidos
    if (xSemaphoreTake(
            xStateMutex,
            pdMS_TO_TICKS(100)
        ) != pdTRUE)
    {
        return ESP_ERR_TIMEOUT;
    }

    snapshot = fsm_get_data();

    xSemaphoreGive(xStateMutex);

    char temperature[32];
    char light[32];

    if (isfinite(snapshot.temperature))
        snprintf(temperature, sizeof(temperature),
                 "%.2f", snapshot.temperature);
    else
        strcpy(temperature, "null");

    if (isfinite(snapshot.light))
        snprintf(light, sizeof(light),
                 "%.2f", snapshot.light);
    else
        strcpy(light, "null");

    // Construir telemetría JSON
    char telemetry[256];

    snprintf(
        telemetry,
        sizeof(telemetry),
        "{"
        "\"temperature\":%s,"
        "\"light\":%s,"
        "\"angle\":%d"
        "}",
        temperature,
        light,
        snapshot.servo_angle
    );

    // Construir estado JSON
    char status[256];

    snprintf(
        status,
        sizeof(status),
        "{"
        "\"state\":\"%s\","
        "\"calibrated\":%s,"
        "\"fault\":%s"
        "}",
        state_to_string(snapshot.state),
        snapshot.calibrated ? "true" : "false",
        snapshot.fault ? "true" : "false"
    );

    // Publicar telemetría
    int telemetry_id = esp_mqtt_client_publish(
        client,
        MQTT_TOPIC_TELEMETRY,
        telemetry,
        0,
        0,
        0
    );

    // Publicar estado
    int status_id = esp_mqtt_client_publish(
        client,
        MQTT_TOPIC_STATUS,
        status,
        0,
        0,
        0
    );

    if (telemetry_id < 0 || status_id < 0)
        return ESP_FAIL;

    return ESP_OK;
}