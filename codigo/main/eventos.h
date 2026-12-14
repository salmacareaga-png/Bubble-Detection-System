
#pragma once

#include <stdint.h>

#include "freertos/FreeRTOS.h"
#include "freertos/queue.h"
#include "freertos/event_groups.h"

typedef enum {
    EV_SENSOR_REFERENCIA,
    EV_SENSOR_AGUA,
    EV_SENSOR_BURBUJA,
    EV_SENSOR_AUSENCIA,
    EV_SENSOR_FALLO,

    EV_LIM_CIERRE,
    EV_LIM_APERTURA,

    EV_SILENCIAR,
    EV_ABRIR,

    EV_OLED_FALLO
} evento_tipo_t;

typedef struct {
    evento_tipo_t tipo;
    int32_t dato;
    int64_t instante_us;
} evento_t;

typedef enum {
    ST_ESPERA_SENSOR,
    ST_APERTURA_INICIAL,
    ST_ESPERA_MANGUERA,
    ST_MONITOREO,
    ST_CERRANDO,
    ST_ALERTA,
    ST_ABRIENDO,
    ST_FALLO
} estado_t;

typedef enum {
    UI_VERIFICA_SENSOR,
    UI_MONITOREO,
    UI_COLOCA_MANGUERA,
    UI_CERRANDO,
    UI_BURBUJA,
    UI_ABRIENDO,
    UI_FALLO
} vista_t;

#define BIT_REF_VALIDA       (1U << 0)
#define BIT_BURBUJA          (1U << 1)
#define BIT_TUBO_AUSENTE     (1U << 2)
#define BIT_CIERRE_OK        (1U << 3)
#define BIT_APERTURA_OK      (1U << 4)
#define BIT_SILENCIADA       (1U << 5)
#define BIT_UI_SUSPENDIDA    (1U << 6)
#define BIT_FALLO            (1U << 7)

typedef struct {
    QueueHandle_t cola_control;
    QueueHandle_t cola_ui;
    EventGroupHandle_t bits;
} app_ctx_t;

BaseType_t app_publicar(
    app_ctx_t *ctx,
    evento_tipo_t tipo,
    int32_t dato
);
