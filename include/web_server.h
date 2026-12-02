#ifndef WEB_SERVER_H
#define WEB_SERVER_H

#include <stdbool.h>
#include "esp_err.h"

// Configuración del servidor HTTP
#define WEB_SERVER_PORT 80

// Funciones públicas
esp_err_t web_server_start(void);
esp_err_t web_server_stop(void);
bool web_server_is_running(void);

#endif