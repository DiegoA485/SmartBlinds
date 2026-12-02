#ifndef WIFI_MANAGER_H
#define WIFI_MANAGER_H

#include <stdbool.h>
#include "esp_err.h"

// Configuración Wi-Fi
#include "secrets.h"
#define WIFI_MAX_RETRY      10

// Funciones públicas
esp_err_t wifi_manager_init(void);
bool wifi_manager_is_connected(void);

#endif