#include <stdlib.h>
#include <stdio.h>
#include "configuracion.h"
#include "eventos.h"
#include "motor.h"
#include "alertas.h"
#include "botones.h"
#include "finales_carrera.h"
#include "sensor_ir.h"
#include "ui.h"
#include "control.h"
#include "esp_log.h"
#include "esp_timer.h"
#include "driver/gpio.h"
#include "freertos/task.h"

static const char *TAG = "MAIN";
static app_ctx_t app;

BaseType_t app_publicar(
    app_ctx_t *ctx,
    evento_tipo_t tipo,
    int32_t dato)
{
    evento_t ev = {
        .tipo = tipo,
        .dato = dato,
        .instante_us = esp_timer_get_time()
    };

    return xQueueSend(ctx->cola_control, &ev, 0);
}

static void bloqueo_inicio(const char *causa)
{
    (void)motor_detener();
    (void)buzzer_apagar();
    (void)led_encender(true);

    ESP_LOGE(TAG,
             "FALLO EN INICIALIZACION: %s. No se crean tareas.",
             causa);

    for (;;) {
        vTaskDelay(pdMS_TO_TICKS(1000));
    }
}

/* Diagnostico independiente del buzzer */

static void prueba_buzzer_arranque(void)
{
    if (gpio_get_level(PIN_BOTON_SILENCIO) != 0)
        return;

    vTaskDelay(pdMS_TO_TICKS(250));

    if (gpio_get_level(PIN_BOTON_SILENCIO) != 0)
        return;

    ESP_LOGW(TAG,
             "DIAGNOSTICO BUZZER: modo separado, motor OFF, NO inicia sistema");

    ESP_ERROR_CHECK(motor_detener());
    ESP_ERROR_CHECK(buzzer_apagar());
    ESP_ERROR_CHECK(led_encender(false));

    ESP_LOGI(TAG,
             "Diagnostico independiente de sensor y pantalla");

    vTaskDelay(pdMS_TO_TICKS(400));

    ESP_ERROR_CHECK(buzzer_encender());
    ESP_ERROR_CHECK(led_encender(true));

    ESP_LOGW(TAG,
             "BUZZER TEST: orden GPIO17=HIGH por 2 s");

    vTaskDelay(pdMS_TO_TICKS(2000));

    ESP_ERROR_CHECK(buzzer_apagar());
    ESP_ERROR_CHECK(led_encender(false));

    ESP_LOGW(TAG,
             "BUZZER TEST: orden GPIO17=LOW; diagnostico finalizado");

    ESP_LOGW(TAG,
             "RESET para volver al monitoreo normal. Motor permanece OFF");

    for (;;) {
        vTaskDelay(pdMS_TO_TICKS(1000));
    }
}

/* Creacion de tareas FreeRTOS */

static void lanzar(
    TaskFunction_t fn,
    const char *nombre,
    uint32_t pila,
    UBaseType_t prioridad)
{
    if (xTaskCreate(
            fn,
            nombre,
            pila,
            &app,
            prioridad,
            NULL) != pdPASS) {

        (void)motor_detener();
        (void)buzzer_apagar();

        ESP_LOGE(TAG,
                 "ERROR al crear tarea %s; abortando",
                 nombre);

        abort();
    }
}

/* Eventos manuales para prueba de banco */

#if BENCH_SENSOR_SIMULADO

static void sensor_simulado_tarea(void *arg)
{
    app_ctx_t *ctx = (app_ctx_t *)arg;
    bool referencia = false;

    ESP_LOGW(TAG,
             "SIMULACION BANCO: A=referencia/agua, B=burbuja, F=fallo");

    for (;;) {

        int c = getchar();

        if (c == EOF) {

            clearerr(stdin);

        } else {

            evento_tipo_t ev;
            bool valido = true;

            switch (c) {

                case 'a':
                case 'A':

                    ev = referencia
                        ? EV_SENSOR_AGUA
                        : EV_SENSOR_REFERENCIA;

                    referencia = true;
                    break;

                case 'b':
                case 'B':

                    ev = EV_SENSOR_BURBUJA;
                    break;

                case 'f':
                case 'F':

                    ev = EV_SENSOR_FALLO;
                    break;

                default:

                    valido = false;
                    break;
            }

            if (valido) {

                ESP_LOGW(TAG,
                         "EVENTO SIMULADO MANUAL: %c (sin ADC)",
                         c);

                if (app_publicar(ctx, ev, 0) != pdPASS) {

                    xEventGroupSetBits(
                        ctx->bits,
                        BIT_FALLO
                    );
                }
            }
        }

        vTaskDelay(pdMS_TO_TICKS(20));
    }
}

#endif

/* PROGRAMA PRINCIPAL */

void app_main(void)
{
    ESP_ERROR_CHECK(motor_iniciar());
    ESP_ERROR_CHECK(alertas_iniciar());
    ESP_ERROR_CHECK(finales_iniciar());
    ESP_ERROR_CHECK(botones_iniciar());

    prueba_buzzer_arranque();

    esp_err_t e;

#if BENCH_SENSOR_SIMULADO

    gpio_config_t ir = {

        .pin_bit_mask = 1ULL << PIN_IR,
        .mode = GPIO_MODE_INPUT,
        .pull_up_en = GPIO_PULLUP_DISABLE,
        .pull_down_en = GPIO_PULLDOWN_DISABLE,
        .intr_type = GPIO_INTR_DISABLE
    };

    ESP_ERROR_CHECK(gpio_config(&ir));

    ESP_LOGW(TAG,
             "SOLO BANCO: sensor D6 sin ADC; eventos manuales por USB");

#else

    e = sensor_ir_iniciar();

    if (e != ESP_OK)
        bloqueo_inicio("ADC/calibracion");

#endif

    e = ui_iniciar();

    if (e != ESP_OK)
        bloqueo_inicio("OLED/I2C");

    app.cola_control = xQueueCreate(
        COLA_EVENTOS_TAMANO,
        sizeof(evento_t)
    );

    app.cola_ui = xQueueCreate(
        1,
        sizeof(vista_t)
    );

    app.bits = xEventGroupCreate();

    if (!app.cola_control ||
        !app.cola_ui ||
        !app.bits) {

        bloqueo_inicio("Memoria FreeRTOS");
    }

#if BENCH_ENABLE_MOTOR

    ESP_LOGW(TAG,
             "SALIDAS REALES HABILITADAS: SOLO MOTOR LIBRE EN BANCO, SIN TUBO");

#else

    ESP_LOGW(TAG,
             "MOTOR INHIBIDO: pruebas de logica y pines sin accionamiento");

#endif

    lanzar(
        control_tarea,
        "control",
        4096,
        9
    );

    lanzar(
        entradas_tarea,
        "entradas",
        3072,
        8
    );

#if BENCH_SENSOR_SIMULADO

    lanzar(
        sensor_simulado_tarea,
        "sensor_sim",
        3584,
        7
    );

#else

    lanzar(
        sensor_ir_tarea,
        "sensor",
        3584,
        7
    );

#endif

    lanzar(
        ui_tarea,
        "oled",
        4096,
        3
    );

    ESP_LOGI(TAG,
             "Prototipo de banco iniciado; ESP-IDF 6.1 / ESP32-C6");
}
