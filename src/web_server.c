#include "web_server.h"
#include "system_tasks.h"
#include "fsm.h"

#include "esp_http_server.h"
#include "esp_log.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>

static const char *TAG = "WEB_SERVER";

static httpd_handle_t server = NULL;

// Interfaz HTML5
static const char index_html[] =
    "<!DOCTYPE html>"
    "<html lang='es'>"
    "<head>"
    "<meta charset='UTF-8'>"
    "<meta name='viewport' content='width=device-width, initial-scale=1'>"
    "<title>SmartBlinds</title>"

    "<style>"
    "*{box-sizing:border-box;}"
    "body{font-family:Arial;background:#eef2f5;"
    "margin:0;padding:20px;text-align:center;}"
    "h1{color:#17365d;}"
    ".card{background:white;padding:20px;"
    "margin:15px auto;max-width:450px;"
    "border-radius:12px;box-shadow:0 2px 8px #0002;}"
    ".value{font-size:28px;font-weight:bold;"
    "color:#2563eb;}"
    "button{background:#2563eb;color:white;"
    "border:none;padding:12px;margin:5px;"
    "border-radius:8px;cursor:pointer;}"
    "button:disabled{opacity:.5;cursor:not-allowed;}"
    ".reset{background:#dc2626;}"
    "input[type=range]{width:90%;}"
    "</style>"

    "</head>"
    "<body>"

    "<h1>SmartBlinds</h1>"
    "<p>Sistema inteligente de persianas</p>"

    "<div class='card'>"
    "<h2>Temperatura</h2>"
    "<div class='value' id='temp'>--</div>"
    "</div>"

    "<div class='card'>"
    "<h2>Luminosidad</h2>"
    "<div class='value' id='light'>--</div>"
    "</div>"

    "<div class='card'>"
    "<h2>Posicion solicitada</h2>"
    "<div class='value' id='angle'>--</div>"
    "</div>"

    "<div class='card'>"
    "<h2>Estado del sistema</h2>"
    "<div class='value' id='state'>--</div>"
    "<p id='calibration'>--</p>"
    "<p id='fault'>--</p>"
    "</div>"

    "<div class='card'>"
    "<h2>Modo de funcionamiento</h2>"

    "<button id='auto' disabled "
    "onclick=\"sendCommand('auto')\">"
    "Automatico</button>"

    "<h3>Control manual</h3>"

    "<input type='range' id='slider' "
    "min='15' max='90' value='45' "
    "oninput=\"document.getElementById('selected')."
    "textContent=this.value+'°'\">"

    "<p id='selected'>45°</p>"

    "<button id='manual' disabled "
    "onclick='applyAngle()'>"
    "Aplicar posicion manual</button>"

    "</div>"

    "<div class='card'>"
    "<h2>Calibracion</h2>"

    "<button id='reset' class='reset' disabled "
    "onclick=\"if(confirm('Iniciar recalibracion?'))"
    "sendCommand('reset')\">"
    "Recalibrar sistema</button>"

    "</div>"

    "<p id='connection'>Esperando datos...</p>"
    "<p id='message'></p>"

    "<script>"

    "function enableControls(data){"
    "const ready=data.calibrated&&!data.fault;"
    "document.getElementById('manual').disabled=!ready;"
    "document.getElementById('auto').disabled=!ready;"
    "document.getElementById('reset').disabled="
    "data.state==='CALIBRATING';"
    "}"

    "async function updateData(){"
    "try{"

    "const response=await fetch('/api/status',"
    "{cache:'no-store'});"

    "if(!response.ok)throw new Error('HTTP');"

    "const data=await response.json();"

    "document.getElementById('temp').textContent="
    "data.temperature===null?'--':"
    "data.temperature.toFixed(1)+' °C';"

    "document.getElementById('light').textContent="
    "data.light===null?'--':"
    "data.light.toFixed(1)+' %';"

    "document.getElementById('angle').textContent="
    "data.angle+'°';"

    "document.getElementById('state').textContent="
    "data.state;"

    "document.getElementById('calibration').textContent="
    "data.calibrated?'Sistema calibrado':'Sin calibrar';"

    "document.getElementById('fault').textContent="
    "data.fault?'FALLA DETECTADA':'Sin fallas';"

    "document.getElementById('fault').style.color="
    "data.fault?'red':'green';"

    "document.getElementById('connection').textContent="
    "'Sistema conectado';"

    "enableControls(data);"

    "}catch(error){"

    "document.getElementById('connection').textContent="
    "'Sin comunicacion';"

    "document.getElementById('manual').disabled=true;"
    "document.getElementById('auto').disabled=true;"
    "document.getElementById('reset').disabled=true;"

    "}finally{setTimeout(updateData,1000);}"
    "}"

    "async function sendCommand(command,angle=0){"
    "try{"

    "const body=command==='manual'?"
    "'manual='+angle:command;"

    "const response=await fetch('/api/command',{"
    "method:'POST',"
    "headers:{'Content-Type':'text/plain'},"
    "body:body"
    "});"

    "const result=await response.text();"

    "document.getElementById('message').textContent="
    "result;"

    "}catch(error){"

    "document.getElementById('message').textContent="
    "'Error de comunicacion';"

    "}"
    "}"

    "function applyAngle(){"
    "const angle=Number("
    "document.getElementById('slider').value);"
    "sendCommand('manual',angle);"
    "}"

    "updateData();"

    "</script>"
    "</body>"
    "</html>";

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

// Página principal
static esp_err_t index_handler(httpd_req_t *req)
{
    httpd_resp_set_type(
        req,
        "text/html; charset=UTF-8"
    );

    return httpd_resp_send(
        req,
        index_html,
        HTTPD_RESP_USE_STRLEN
    );
}

// API de monitoreo
static esp_err_t status_handler(httpd_req_t *req)
{
    fsm_data_t snapshot;

    if (xSemaphoreTake(
            xStateMutex,
            pdMS_TO_TICKS(100)
        ) != pdTRUE)
    {
        httpd_resp_set_status(
            req,
            "503 Service Unavailable"
        );

        return httpd_resp_sendstr(
            req,
            "Sistema ocupado"
        );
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

    char response[256];

    snprintf(
        response,
        sizeof(response),
        "{"
        "\"temperature\":%s,"
        "\"light\":%s,"
        "\"angle\":%d,"
        "\"state\":\"%s\","
        "\"calibrated\":%s,"
        "\"fault\":%s"
        "}",
        temperature,
        light,
        snapshot.servo_angle,
        state_to_string(snapshot.state),
        snapshot.calibrated ? "true" : "false",
        snapshot.fault ? "true" : "false"
    );

    httpd_resp_set_type(
        req,
        "application/json"
    );

    httpd_resp_set_hdr(
        req,
        "Cache-Control",
        "no-store"
    );

    return httpd_resp_send(
        req,
        response,
        HTTPD_RESP_USE_STRLEN
    );
}

// API de comandos
static esp_err_t command_handler(httpd_req_t *req)
{
    char body[64];

    httpd_resp_set_type(
        req,
        "text/plain; charset=UTF-8"
    );

    // Validar tamaño del mensaje
    if (req->content_len == 0 ||
        req->content_len >= sizeof(body))
    {
        return httpd_resp_send_err(
            req,
            HTTPD_400_BAD_REQUEST,
            "Comando invalido"
        );
    }

    // Recibir mensaje completo
    int received = 0;

    while (received < req->content_len)
    {
        int ret = httpd_req_recv(
            req,
            body + received,
            req->content_len - received
        );

        if (ret <= 0)
            return ESP_FAIL;

        received += ret;
    }

    body[received] = '\0';

    system_command_t command;
    int angle = 0;

    // Interpretar comando
    if (strcmp(body, "auto") == 0)
    {
        command = CMD_AUTO_MODE;
    }
    else if (strcmp(body, "reset") == 0)
    {
        command = CMD_RESET;
    }
    else if (strncmp(body, "manual=", 7) == 0)
    {
        char *end;

        long value = strtol(
            body + 7,
            &end,
            10
        );

        // Validar recorrido permitido
        if (end == body + 7 ||
            *end != '\0' ||
            value < 15 ||
            value > 90)
        {
            return httpd_resp_send_err(
                req,
                HTTPD_400_BAD_REQUEST,
                "Angulo fuera de rango"
            );
        }

        command = CMD_MANUAL_ANGLE;
        angle = (int)value;
    }
    else
    {
        return httpd_resp_send_err(
            req,
            HTTPD_400_BAD_REQUEST,
            "Comando desconocido"
        );
    }

    // Consultar estado antes de enviar
    if (xSemaphoreTake(
            xStateMutex,
            pdMS_TO_TICKS(100)
        ) != pdTRUE)
    {
        httpd_resp_set_status(
            req,
            "503 Service Unavailable"
        );

        return httpd_resp_sendstr(
            req,
            "Sistema ocupado"
        );
    }

    fsm_data_t snapshot = fsm_get_data();

    xSemaphoreGive(xStateMutex);

    // Bloquear comandos durante fallas o calibración
    if (command != CMD_RESET &&
        (!snapshot.calibrated || snapshot.fault))
    {
        httpd_resp_set_status(
            req,
            "409 Conflict"
        );

        return httpd_resp_sendstr(
            req,
            "Sistema no disponible para control"
        );
    }

    if (command == CMD_RESET &&
        snapshot.state == STATE_CALIBRATING)
    {
        httpd_resp_set_status(
            req,
            "409 Conflict"
        );

        return httpd_resp_sendstr(
            req,
            "Calibracion en progreso"
        );
    }

    // Enviar comando a la cola FreeRTOS
    esp_err_t err = system_send_command(
        command,
        angle
    );

    if (err != ESP_OK)
    {
        httpd_resp_set_status(
            req,
            "503 Service Unavailable"
        );

        return httpd_resp_sendstr(
            req,
            "No fue posible enviar el comando"
        );
    }

    ESP_LOGI(TAG, "Comando recibido: %s", body);

    httpd_resp_set_status(
        req,
        "202 Accepted"
    );

    return httpd_resp_sendstr(
        req,
        "Comando enviado a la FSM"
    );
}

// Rutas HTTP
static const httpd_uri_t index_uri = {
    .uri = "/",
    .method = HTTP_GET,
    .handler = index_handler,
    .user_ctx = NULL
};

static const httpd_uri_t status_uri = {
    .uri = "/api/status",
    .method = HTTP_GET,
    .handler = status_handler,
    .user_ctx = NULL
};

static const httpd_uri_t command_uri = {
    .uri = "/api/command",
    .method = HTTP_POST,
    .handler = command_handler,
    .user_ctx = NULL
};

// Iniciar servidor HTTP
esp_err_t web_server_start(void)
{
    if (server != NULL)
        return ESP_OK;

    httpd_config_t config =
        HTTPD_DEFAULT_CONFIG();

    config.server_port = WEB_SERVER_PORT;

    esp_err_t err = httpd_start(
        &server,
        &config
    );

    if (err != ESP_OK)
        return err;

    err = httpd_register_uri_handler(
        server,
        &index_uri
    );

    if (err != ESP_OK)
    {
        web_server_stop();
        return err;
    }

    err = httpd_register_uri_handler(
        server,
        &status_uri
    );

    if (err != ESP_OK)
    {
        web_server_stop();
        return err;
    }

    err = httpd_register_uri_handler(
        server,
        &command_uri
    );

    if (err != ESP_OK)
    {
        web_server_stop();
        return err;
    }

    ESP_LOGI(TAG, "Servidor HTTP iniciado");

    return ESP_OK;
}

// Detener servidor HTTP
esp_err_t web_server_stop(void)
{
    if (server == NULL)
        return ESP_OK;

    esp_err_t err = httpd_stop(server);

    if (err == ESP_OK)
    {
        server = NULL;

        ESP_LOGI(TAG, "Servidor HTTP detenido");
    }

    return err;
}

// Consultar estado del servidor
bool web_server_is_running(void)
{
    return server != NULL;
}