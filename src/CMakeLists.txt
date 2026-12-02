idf_component_register(
    SRCS
        "main.c"
        "servo.c"
        "sensors.c"
        "limit_switch.c"
        "system_tasks.c"
        "fsm.c"
        "wifi_manager.c"
        "web_server.c"
        "mqtt_manager.c"

    INCLUDE_DIRS
        "../include"

    REQUIRES
        driver
        esp_adc
        esp_timer
        esp_wifi
        esp_event
        esp_netif
        nvs_flash
        esp_http_server
        mqtt
)