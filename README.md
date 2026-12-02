# SmartBlinds

Sistema inteligente de automatización de persianas basado en ESP32, 
desarrollado mediante ESP-IDF, FreeRTOS y comunicación IoT.

## 1. Descripción del proyecto

SmartBlinds es un sistema embebido diseñado para controlar la posición 
de una persiana de manera automática y manual, considerando las 
condiciones de temperatura y luminosidad del ambiente.

El sistema integra sensores analógicos, un servomotor, un interruptor 
de límite, una máquina de estados finitos y protocolos de comunicación 
inalámbrica para el monitoreo y control remoto.

## 2. Objetivo general

Desarrollar un sistema inteligente de automatización de persianas 
mediante un ESP32, aplicando programación concurrente, adquisición 
de datos, control de actuadores y comunicación IoT.

## 3. Características principales

- Control automático según temperatura y luminosidad.
- Control manual de la posición de la persiana.
- Generación de señales PWM.
- Adquisición de señales analógicas mediante ADC.
- Detección de límite mediante interrupciones.
- Calibración automática.
- Máquina de estados finitos (FSM).
- Programación concurrente mediante FreeRTOS.
- Comunicación inalámbrica Wi-Fi.
- Servidor web integrado.
- Comunicación mediante MQTT.
- Dashboard de monitoreo y control en Node-RED.
- Gestión de fallas del sistema.

## 4. Componentes electrónicos

| Componente | Función | GPIO |
|---|---|---|
| ESP32 | Unidad principal de procesamiento | - |
| Servomotor | Movimiento de la persiana | GPIO 4 |
| LDR | Medición relativa de luminosidad | GPIO 34 |
| TMP36 | Medición de temperatura | GPIO 35 |
| Microswitch | Detección de límite mecánico | GPIO 18 |
| Fuente externa | Alimentación del servomotor | - |

El servomotor requiere una alimentación adecuada a sus 
especificaciones y una referencia GND común con el ESP32.

## 5. Tecnologías utilizadas

- Lenguaje C.
- ESP-IDF.
- FreeRTOS.
- PlatformIO.
- Visual Studio Code.
- MQTT.
- Mosquitto.
- Node-RED Dashboard 2.0.
- HTML, CSS y JavaScript.
- Git y GitHub.

## 6. Arquitectura del sistema

```mermaid
flowchart TD
    A[LDR] --> C[ESP32]
    B[TMP36] --> C
    D[Microswitch] --> C
    C --> E[FreeRTOS]
    E --> F[Máquina de estados FSM]
    F --> G[Control PWM]
    G --> H[Servomotor]
    C <--> I[Servidor web]
    C <--> J[Broker MQTT]
    J <--> K[Node-RED Dashboard]
```

## 7. Arquitectura del firmware

| Módulo | Responsabilidad |
|---|---|
| main.c | Inicialización general del sistema |
| servo.c | Control PWM del servomotor |
| sensors.c | Adquisición de temperatura y luminosidad |
| limit_switch.c | Gestión del interruptor de límite |
| system_tasks.c | Tareas y sincronización FreeRTOS |
| fsm.c | Máquina de estados y lógica de control |
| wifi_manager.c | Gestión de conectividad Wi-Fi |
| web_server.c | Interfaz web de monitoreo y control |
| mqtt_manager.c | Comunicación MQTT |

## 8. Máquina de estados finitos

| Estado | Descripción |
|---|---|
| CALIBRATING | Calibración inicial del sistema |
| IDLE | Sistema en espera |
| AUTO_ADJUST | Ajuste automático de la persiana |
| MANUAL_OVERRIDE | Control manual |
| FAULT_LIMIT | Estado de falla |

## 9. Funcionamiento automático

El sistema utiliza los siguientes umbrales ambientales:

| Variable | Umbral inferior | Umbral superior |
|---|---:|---:|
| Temperatura | 25 °C | 28 °C |
| Luminosidad relativa | 40 % | 75 % |

Cuando la temperatura o luminosidad alcanza el umbral superior, 
el sistema ordena cerrar la persiana.

Cuando ambas variables alcanzan sus respectivos umbrales inferiores, 
el sistema ordena abrir la persiana.

El control utiliza histéresis para reducir movimientos innecesarios 
ante pequeñas variaciones ambientales.

## 10. Control manual

El usuario puede seleccionar un ángulo comprendido entre 
15 y 90 grados mediante la interfaz web o Node-RED.

| Ángulo | Posición prevista |
|---|---|
| 15° | Persiana cerrada |
| 90° | Persiana abierta |

El ángulo mostrado corresponde a la posición ordenada al servomotor,
no a una medición independiente de su posición física.

## 11. Comunicación MQTT

### Tópicos

| Tópico | Función |
|---|---|
| smartblinds/status | Publicación de telemetría |
| smartblinds/command | Recepción de comandos |

### Comandos

| Comando | Función |
|---|---|
| auto | Activar modo automático |
| manual=45 | Establecer un ángulo manual de 45° |
| reset | Reiniciar la calibración |

### Ejemplo de telemetría

```json
{
    "temperature": 27.5,
    "light": 65,
    "angle": 45,
    "state": "IDLE",
    "calibrated": true,
    "fault": false
}
```

## 12. Dashboard Node-RED

El dashboard permite:

- Visualizar la temperatura ambiental.
- Visualizar la luminosidad ambiental.
- Consultar el ángulo ordenado al servomotor.
- Consultar el estado del sistema.
- Consultar el estado de calibración.
- Visualizar diagnósticos de fallas.
- Activar el modo automático.
- Controlar manualmente la persiana.
- Reiniciar la calibración.

El flujo exportado se encuentra en:

`node-red/smartblinds_flow.json`

## 13. Estructura del repositorio

```text
SmartBlinds/
├── include/
├── src/
├── node-red/
│   └── smartblinds_flow.json
├── lib/
├── test/
├── .gitignore
├── CMakeLists.txt
├── dependencies.lock
├── partitions.csv
├── platformio.ini
└── README.md
```

## 14. Instalación y configuración

### Clonar el repositorio

```bash
git clone https://github.com/DiegoA485/SmartBlinds.git
cd SmartBlinds
```

### Configurar las credenciales

Crear una copia del archivo:

`include/secrets.example.h`

Renombrar la copia como:

`include/secrets.h`

Configurar las credenciales correspondientes a la red Wi-Fi 
y al servidor MQTT.

El archivo secrets.h está excluido del control de versiones 
para evitar la publicación de información confidencial.

### Compilar el firmware

```bash
pio run
```

### Cargar el firmware

Una vez realizadas las verificaciones eléctricas y mecánicas:

```bash
pio run --target upload
```

### Monitor serial

```bash
pio device monitor
```

### Configurar Node-RED

1. Instalar Node-RED.
2. Instalar Dashboard 2.0 (@flowfuse/node-red-dashboard).
3. Configurar el broker MQTT.
4. Importar el archivo smartblinds_flow.json.
5. Configurar la conexión MQTT.
6. Implementar el flujo mediante Deploy.
7. Abrir el dashboard.

## 15. Estado del desarrollo

- [x] Configuración del entorno de desarrollo.
- [x] Implementación del control PWM.
- [x] Implementación de adquisición ADC.
- [x] Implementación de interrupciones.
- [x] Implementación de tareas FreeRTOS.
- [x] Implementación de máquina de estados.
- [x] Implementación de conectividad Wi-Fi.
- [x] Implementación del servidor web.
- [x] Implementación de comunicación MQTT.
- [x] Desarrollo del dashboard Node-RED.
- [x] Compilación del firmware.
- [x] Pruebas simuladas del dashboard.
- [ ] Integración física del hardware.
- [ ] Validación de sensores y actuadores.
- [ ] Validación de seguridad mecánica.
- [ ] Validación integral del sistema.

## 16. Consideraciones de seguridad

El sistema se encuentra en etapa de desarrollo académico.

Antes de operar la persiana físicamente, se deben verificar los 
límites mecánicos, la alimentación del servomotor, la calibración 
y la respuesta ante fallas.

También se debe validar la seguridad de las comunicaciones y 
restringir el acceso no autorizado a las interfaces de control.

## 17. Autores

- Diego Alvarado.
- Valeria Solano.

Universidad Técnica Nacional (UTN).

Ingeniería Electrónica.

Programación II — Proyecto 2.

2026.