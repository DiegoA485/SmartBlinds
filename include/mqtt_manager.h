#ifndef MQTT_MANAGER_H
#define MQTT_MANAGER_H

#include <stdbool.h>
#include "esp_err.h"

// Configuración del broker MQTT
#define MQTT_BROKER_URI "mqtt://192.168.0.9:1883"
#define MQTT_CLIENT_ID  "SmartBlinds_ESP32"
#include "secrets.h"
// Topics de publicación
#define MQTT_TOPIC_TELEMETRY "smartblinds/telemetry"
#define MQTT_TOPIC_STATUS    "smartblinds/status"

// Topics de suscripción
#define MQTT_TOPIC_COMMAND   "smartblinds/command"

// Intervalo de publicación
#define MQTT_PUBLISH_PERIOD_MS 2000

// Funciones públicas
esp_err_t mqtt_manager_start(void);
esp_err_t mqtt_manager_stop(void);

bool mqtt_manager_is_connected(void);

esp_err_t mqtt_manager_publish_telemetry(void);

#endif