#include <stdbool.h>
#include <stddef.h>
#include "botones.h"
#include "eventos.h"
#include "configuracion.h"
#include "finales_carrera.h"
#include "driver/gpio.h"
#include "esp_timer.h"
#include "esp_log.h"
#include "freertos/task.h"

static const char *TAG = "ENTRADAS";

typedef struct {
    gpio_num_t pin;
    evento_tipo_t evento;
    bool muestreada;
    bool estable;
    TickType_t cambio_tick;
} entrada_t;

esp_err_t botones_iniciar(void)
{
    gpio_config_t cfg = {
        .pin_bit_mask = (1ULL << PIN_BOTON_SILENCIO) | (1ULL << PIN_BOTON_APERTURA),
        .mode = GPIO_MODE_INPUT,
        .pull_up_en = GPIO_PULLUP_ENABLE,
        .pull_down_en = GPIO_PULLDOWN_DISABLE,
        .intr_type = GPIO_INTR_DISABLE
    };
    return gpio_config(&cfg);
}

void entradas_tarea(void *arg)
{
    app_ctx_t *ctx = (app_ctx_t *)arg;
    entrada_t e[] = {
        {PIN_BOTON_SILENCIO, EV_SILENCIAR, false, false, 0},
        {PIN_BOTON_APERTURA, EV_ABRIR, false, false, 0},
        {PIN_CIERRE, EV_LIM_CIERRE, false, false, 0},
        {PIN_APERTURA, EV_LIM_APERTURA, false, false, 0}
    };
    const size_t n = sizeof(e) / sizeof(e[0]);
    TickType_t tiempo = xTaskGetTickCount();
    for (size_t i = 0; i < n; ++i) {
        e[i].muestreada = (gpio_get_level(e[i].pin) == 0);
        e[i].estable = e[i].muestreada;
        e[i].cambio_tick = tiempo;
    }

    TickType_t proxima = tiempo;
    for (;;) {
        tiempo = xTaskGetTickCount();
        for (size_t i = 0; i < n; ++i) {
            bool lectura = (gpio_get_level(e[i].pin) == 0);
            if (lectura != e[i].muestreada) {
                e[i].muestreada = lectura;
                e[i].cambio_tick = tiempo;
            }
            if (e[i].muestreada != e[i].estable &&
                (tiempo - e[i].cambio_tick) >= pdMS_TO_TICKS(ENTRADAS_REBOTE_MS)) {
                e[i].estable = e[i].muestreada;
                if (e[i].estable) {
                    if (app_publicar(ctx, e[i].evento, 0) != pdPASS) {
                        ESP_LOGE(TAG, "No se pudo enviar evento %d", (int)e[i].evento);
                        xEventGroupSetBits(ctx->bits, BIT_FALLO);
                    }
                }
            }
        }
        vTaskDelayUntil(&proxima, pdMS_TO_TICKS(ENTRADAS_PERIODO_MS));
    }
}
