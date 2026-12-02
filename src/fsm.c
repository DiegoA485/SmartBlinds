#include "fsm.h"
#include "servo.h"
#include "limit_switch.h"
#include "esp_timer.h"
#include "esp_log.h"
#include <stddef.h>

// Umbrales de confort
#define TEMP_HIGH       28.0f
#define TEMP_LOW        25.0f
#define LIGHT_HIGH      75.0f
#define LIGHT_LOW       40.0f

// Posiciones operativas
#define ANGLE_CLOSED    15
#define ANGLE_OPEN      90

static const char *TAG = "FSM";

// Información interna del sistema
static fsm_data_t system_data;

// Variables de calibración
static int64_t calibration_start_ms;
static int64_t last_step_ms;
static bool calibration_started;

// Obtener tiempo en milisegundos
static int64_t get_time_ms(void)
{
    return esp_timer_get_time() / 1000;
}

// Gestionar fallas
static void enter_fault(bool backoff)
{
    servo_stop();

    system_data.state = STATE_FAULT_LIMIT;
    system_data.fault = true;
    system_data.calibrated = false;

    if (backoff)
    {
        int angle = system_data.servo_angle
                    + FAULT_BACKOFF_ANGLE;

        if (angle > ANGLE_OPEN)
            angle = ANGLE_OPEN;

        if (servo_set_angle(angle) == ESP_OK)
        {
            system_data.servo_angle = angle;
        }
    }

    ESP_LOGE(TAG, "Falla del sistema");
}

// Actualizar posición solicitada
static bool move_servo(int angle)
{
    if (angle < SERVO_MIN_ANGLE)
        angle = SERVO_MIN_ANGLE;

    if (angle > SERVO_MAX_ANGLE)
        angle = SERVO_MAX_ANGLE;

    if (servo_set_angle(angle) != ESP_OK)
    {
        enter_fault(false);
        return false;
    }

    system_data.servo_angle = angle;

    return true;
}

// Preparar calibración
static void start_calibration(void)
{
    system_data.state = STATE_CALIBRATING;
    system_data.calibrated = false;
    system_data.fault = false;

    calibration_started = false;
    calibration_start_ms = get_time_ms();
    last_step_ms = calibration_start_ms;

    ESP_LOGI(TAG, "Iniciando calibracion");
}

// Inicialización de la FSM
esp_err_t fsm_init(void)
{
    system_data = (fsm_data_t){
        .state = STATE_CALIBRATING,
        .temperature = 0.0f,
        .light = 0.0f,
        .servo_angle = CAL_START_ANGLE,
        .calibrated = false,
        .fault = false
    };

    start_calibration();

    return ESP_OK;
}

// Procesamiento de eventos
void fsm_process_event(fsm_event_t event)
{
    // Evento del micro switch
    if (event == EVENT_LIMIT_TRIGGERED)
    {
        if (system_data.state == STATE_CALIBRATING)
        {
            fsm_process_event(EVENT_CALIBRATION_DONE);
        }
        else if (system_data.state != STATE_FAULT_LIMIT)
        {
            enter_fault(true);
        }

        return;
    }

    // Solicitud de recalibración
    if (event == EVENT_RESET)
    {
        servo_stop();
        start_calibration();
        return;
    }

    switch (system_data.state)
    {
        case STATE_CALIBRATING:

            if (event == EVENT_CALIBRATION_DONE)
            {
                servo_stop();

                system_data.servo_angle = CAL_MIN_ANGLE;

                // Alejar el servo del micro switch
                if (!move_servo(ANGLE_CLOSED))
                    break;

                system_data.calibrated = true;
                system_data.state = STATE_IDLE;

                ESP_LOGI(TAG, "Calibracion completada");
            }

            break;

        case STATE_IDLE:

            if (event == EVENT_SENSOR_UPDATE)
            {
                if (system_data.temperature >= TEMP_HIGH ||
                    system_data.light >= LIGHT_HIGH)
                {
                    if (system_data.servo_angle != ANGLE_CLOSED)
                    {
                        system_data.state = STATE_AUTO_ADJUST;
                    }
                }
                else if (system_data.temperature <= TEMP_LOW &&
                         system_data.light <= LIGHT_LOW)
                {
                    if (system_data.servo_angle != ANGLE_OPEN)
                    {
                        system_data.state = STATE_AUTO_ADJUST;
                    }
                }
            }
            else if (event == EVENT_MANUAL_COMMAND)
            {
                system_data.state = STATE_MANUAL_OVERRIDE;
            }

            break;

        case STATE_AUTO_ADJUST:

            if (event == EVENT_MANUAL_COMMAND)
            {
                system_data.state = STATE_MANUAL_OVERRIDE;
            }
            else if (event == EVENT_AUTO_MODE)
            {
                system_data.state = STATE_IDLE;
            }

            break;

        case STATE_MANUAL_OVERRIDE:

            if (event == EVENT_AUTO_MODE)
            {
                system_data.state = STATE_IDLE;
            }

            break;

        case STATE_FAULT_LIMIT:

            // Esperar una solicitud de recalibración
            break;

        default:

            enter_fault(false);
            break;
    }
}

// Actualizar mediciones ambientales
void fsm_update_sensors(const sensor_data_t *data)
{
    if (data == NULL)
        return;

    system_data.temperature = data->temp_c;
    system_data.light = data->light_pct;

    fsm_process_event(EVENT_SENSOR_UPDATE);
}

// Control manual del servomotor
void fsm_set_manual_angle(int angle)
{
    if (!system_data.calibrated || system_data.fault)
        return;

    // Limitar el recorrido operativo
    if (angle < ANGLE_CLOSED)
        angle = ANGLE_CLOSED;

    if (angle > ANGLE_OPEN)
        angle = ANGLE_OPEN;

    fsm_process_event(EVENT_MANUAL_COMMAND);

    if (system_data.state == STATE_MANUAL_OVERRIDE)
    {
        move_servo(angle);
    }
}

// Ejecución periódica de la FSM
void fsm_tick(void)
{
    int64_t now = get_time_ms();

    switch (system_data.state)
    {
        case STATE_CALIBRATING:

            // Verificar tiempo máximo
            if ((now - calibration_start_ms) >= CAL_TIMEOUT_MS)
            {
                ESP_LOGE(TAG, "Tiempo de calibracion agotado");
                enter_fault(false);
                break;
            }

            // Comprobar si el límite está activado
            if (limit_switch_is_pressed())
            {
                servo_stop();

                // La tarea de seguridad confirmará el evento
                break;
            }

            // Posición inicial
            if (!calibration_started)
            {
                if (move_servo(CAL_START_ANGLE))
                {
                    calibration_started = true;
                    last_step_ms = now;
                }

                break;
            }

            // Movimiento progresivo hacia cero
            if ((now - last_step_ms) >= CAL_STEP_MS)
            {
                last_step_ms = now;

                if (system_data.servo_angle > CAL_MIN_ANGLE)
                {
                    move_servo(
                        system_data.servo_angle - CAL_STEP_ANGLE
                    );
                }
            }

            break;

        case STATE_AUTO_ADJUST:

            if (system_data.temperature >= TEMP_HIGH ||
                system_data.light >= LIGHT_HIGH)
            {
                if (!move_servo(ANGLE_CLOSED))
                    break;
            }
            else if (system_data.temperature <= TEMP_LOW &&
                     system_data.light <= LIGHT_LOW)
            {
                if (!move_servo(ANGLE_OPEN))
                    break;
            }

            system_data.state = STATE_IDLE;

            break;

        case STATE_IDLE:
        case STATE_MANUAL_OVERRIDE:
        case STATE_FAULT_LIMIT:

            break;

        default:

            enter_fault(false);
            break;
    }
}

// Obtener información del sistema
fsm_data_t fsm_get_data(void)
{
    return system_data;
}