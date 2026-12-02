#include "wifi_manager.h"

#include "esp_wifi.h"
#include "esp_event.h"
#include "esp_netif.h"
#include "esp_log.h"
#include "nvs_flash.h"

#include "freertos/FreeRTOS.h"
#include "freertos/event_groups.h"

// Identificador para mensajes del sistema
static const char *TAG = "WIFI_MANAGER";

// Grupo de eventos
static EventGroupHandle_t wifi_event_group;

// Bit de conexión
#define WIFI_CONNECTED_BIT BIT0

// Contador de reintentos
static int retry_count = 0;

// Manejador de eventos Wi-Fi
static void wifi_event_handler(
    void *arg,
    esp_event_base_t event_base,
    int32_t event_id,
    void *event_data)
{
    if (event_base == WIFI_EVENT &&
        event_id == WIFI_EVENT_STA_START)
    {
        esp_wifi_connect();
    }

    else if (event_base == WIFI_EVENT &&
             event_id == WIFI_EVENT_STA_DISCONNECTED)
    {
        xEventGroupClearBits(
            wifi_event_group,
            WIFI_CONNECTED_BIT
        );

        if (retry_count < WIFI_MAX_RETRY)
        {
            retry_count++;

            ESP_LOGW(
                TAG,
                "Reintentando conexion: %d/%d",
                retry_count,
                WIFI_MAX_RETRY
            );

            esp_wifi_connect();
        }
        else
        {
            ESP_LOGE(TAG, "Conexion Wi-Fi fallida");
        }
    }

    else if (event_base == IP_EVENT &&
             event_id == IP_EVENT_STA_GOT_IP)
    {
        ip_event_got_ip_t *event =
            (ip_event_got_ip_t *)event_data;

        ESP_LOGI(
            TAG,
            "Direccion IP: " IPSTR,
            IP2STR(&event->ip_info.ip)
        );

        retry_count = 0;

        xEventGroupSetBits(
            wifi_event_group,
            WIFI_CONNECTED_BIT
        );
    }
}

// Inicialización de Wi-Fi
esp_err_t wifi_manager_init(void)
{
    // Inicializar memoria no volátil
    esp_err_t err = nvs_flash_init();

    if (err == ESP_ERR_NVS_NO_FREE_PAGES ||
        err == ESP_ERR_NVS_NEW_VERSION_FOUND)
    {
        err = nvs_flash_erase();

        if (err != ESP_OK)
            return err;

        err = nvs_flash_init();
    }

    if (err != ESP_OK)
        return err;

    // Crear grupo de eventos
    wifi_event_group = xEventGroupCreate();

    if (wifi_event_group == NULL)
        return ESP_ERR_NO_MEM;

    // Inicializar interfaz de red
    ESP_ERROR_CHECK(esp_netif_init());

    // Crear bucle de eventos
    ESP_ERROR_CHECK(
        esp_event_loop_create_default()
    );

    // Crear interfaz Wi-Fi Station
    esp_netif_create_default_wifi_sta();

    // Configuración inicial
    wifi_init_config_t cfg =
        WIFI_INIT_CONFIG_DEFAULT();

    ESP_ERROR_CHECK(esp_wifi_init(&cfg));

    // Registrar eventos Wi-Fi
    ESP_ERROR_CHECK(
        esp_event_handler_register(
            WIFI_EVENT,
            ESP_EVENT_ANY_ID,
            wifi_event_handler,
            NULL
        )
    );

    // Registrar evento de dirección IP
    ESP_ERROR_CHECK(
        esp_event_handler_register(
            IP_EVENT,
            IP_EVENT_STA_GOT_IP,
            wifi_event_handler,
            NULL
        )
    );

    // Configurar credenciales
    wifi_config_t wifi_config = {
        .sta = {
            .ssid = WIFI_SSID,
            .password = WIFI_PASSWORD,
            .threshold.authmode = WIFI_AUTH_WPA2_PSK
        }
    };

    // Seleccionar modo Station
    ESP_ERROR_CHECK(
        esp_wifi_set_mode(WIFI_MODE_STA)
    );

    // Aplicar configuración
    ESP_ERROR_CHECK(
        esp_wifi_set_config(
            WIFI_IF_STA,
            &wifi_config
        )
    );

    // Iniciar Wi-Fi
    ESP_ERROR_CHECK(esp_wifi_start());

    ESP_LOGI(TAG, "Wi-Fi inicializado");

    return ESP_OK;
}

// Consultar estado de conexión
bool wifi_manager_is_connected(void)
{
    if (wifi_event_group == NULL)
        return false;

    EventBits_t bits = xEventGroupGetBits(
        wifi_event_group
    );

    return (bits & WIFI_CONNECTED_BIT) != 0;
}