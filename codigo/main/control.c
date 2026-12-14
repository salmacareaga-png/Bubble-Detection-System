/*
 * control.c - XIAO ESP32-C6
 * ESP-IDF 6.1
 *
 * PROTOTIPO PARA ENSAYOS DE BANCO.
 * NO UTILIZAR CON PACIENTES.
 *
 * POSICIONES:
 *
 * ABIERTO:  GPIO16=0, GPIO21=1
 * TRANSITO: GPIO16=1, GPIO21=1
 * CERRADO:  GPIO16=1, GPIO21=0
 * FALLO:    GPIO16=0, GPIO21=0
 *
 * P1 APERTURA: GPIO16 - D6
 * P2 CIERRE:   GPIO21 - D3
 * SENSOR AD:   GPIO0  - D0
 */

#include <stdbool.h>
#include <stdint.h>

#include "control.h"
#include "configuracion.h"
#include "eventos.h"
#include "motor.h"
#include "alertas.h"
#include "finales_carrera.h"

#include "esp_err.h"
#include "esp_timer.h"
#include "esp_log.h"

#include "freertos/task.h"

static const char *TAG = "CONTROL";

/* ==========================================
   MAQUINA DE ESTADOS
   ========================================== */

typedef struct {

    estado_t estado;

    bool referencia_ok;
    bool manguera_confirmada;

    evento_tipo_t ultima_clase;

    bool orden_movimiento;
    bool parada_contacto;
    bool origen_liberado;

    int64_t inicio_us;
    int64_t contacto_us;

    bool led_estado;
    TickType_t ultimo_led;

} fsm_t;

/* ==========================================
   ACTUALIZACION DE PANTALLA
   ========================================== */

static void mostrar(
    app_ctx_t *ctx,
    vista_t vista)
{
    if (xQueueOverwrite(
            ctx->cola_ui,
            &vista) != pdPASS) {

        ESP_LOGE(TAG,
                 "Cola OLED no disponible");

        xEventGroupSetBits(
            ctx->bits,
            BIT_FALLO
        );
    }
}

/* ==========================================
   ESTADO DE FALLO
   ========================================== */

static void fallo(
    app_ctx_t *ctx,
    fsm_t *f,
    const char *motivo)
{
    esp_err_t e = motor_detener();

    if (e != ESP_OK) {

        ESP_LOGE(
            TAG,
            "No se pudo detener motor: %s",
            esp_err_to_name(e)
        );
    }

    (void)buzzer_apagar();

    f->estado = ST_FALLO;

    f->orden_movimiento = false;
    f->parada_contacto = false;

    xEventGroupSetBits(
        ctx->bits,
        BIT_FALLO
    );

    xEventGroupClearBits(
        ctx->bits,
        BIT_UI_SUSPENDIDA
    );

    mostrar(ctx, UI_FALLO);

    f->led_estado = true;

    f->ultimo_led =
        xTaskGetTickCount();

    (void)led_encender(true);

    ESP_LOGE(
        TAG,
        "FALLO BLOQUEANTE: %s",
        motivo
    );
}

/* ==========================================
   INICIAR MONITOREO
   ========================================== */

static void intentar_monitoreo(
    app_ctx_t *ctx,
    fsm_t *f)
{
    if (f->estado != ST_ESPERA_MANGUERA ||
        !f->manguera_confirmada) {

        return;
    }

    if (!final_apertura_activo() ||
        final_cierre_activo()) {

        fallo(
            ctx,
            f,
            "Posicion abierta GPIO16 perdida antes de monitorear"
        );

        return;
    }

    if (!f->referencia_ok ||
        f->ultima_clase != EV_SENSOR_AGUA) {

        mostrar(
            ctx,
            UI_VERIFICA_SENSOR
        );

        ESP_LOGW(
            TAG,
            "Manguera confirmada; esperando referencia ADC valida"
        );

        return;
    }

    if (motor_detener() != ESP_OK) {

        fallo(
            ctx,
            f,
            "No se pudo mantener motor apagado"
        );

        return;
    }

    f->estado = ST_MONITOREO;

    xEventGroupSetBits(
        ctx->bits,
        BIT_REF_VALIDA
    );

    xEventGroupClearBits(
        ctx->bits,
        BIT_TUBO_AUSENTE
    );

    (void)led_encender(true);

    mostrar(ctx, UI_MONITOREO);

    ESP_LOGI(
        TAG,
        "MONITOREANDO: GPIO16 ACTIVO, GPIO21 LIBRE, MOTOR OFF"
    );
}

/* ==========================================
   ESPERA DE COLOCACION DE MANGUERA
   ========================================== */

static void entrar_espera_manguera(
    app_ctx_t *ctx,
    fsm_t *f)
{
    if (!final_apertura_activo() ||
        final_cierre_activo()) {

        fallo(
            ctx,
            f,
            "Apertura no confirmada en GPIO16"
        );

        return;
    }

    if (motor_detener() != ESP_OK ||
        buzzer_apagar() != ESP_OK) {

        fallo(
            ctx,
            f,
            "Error apagando salidas en posicion abierta"
        );

        return;
    }

    f->estado = ST_ESPERA_MANGUERA;

    f->orden_movimiento = false;
    f->parada_contacto = false;
    f->origen_liberado = false;

    f->manguera_confirmada = false;

    xEventGroupClearBits(
        ctx->bits,

        BIT_UI_SUSPENDIDA |
        BIT_BURBUJA |
        BIT_CIERRE_OK |
        BIT_SILENCIADA |
        BIT_TUBO_AUSENTE
    );

    xEventGroupSetBits(
        ctx->bits,
        BIT_APERTURA_OK
    );

    (void)led_encender(false);

    mostrar(
        ctx,
        UI_COLOCA_MANGUERA
    );

    ESP_LOGI(
        TAG,
        "ABIERTO: GPIO16=0, GPIO21=1; MOTOR OFF"
    );

    ESP_LOGW(
        TAG,
        "COLOCA LA MANGUERA; boton 2 confirma colocacion EN BANCO"
    );
}

/* ==========================================
   APERTURA DEL MOTOR
   ========================================== */

static void iniciar_apertura(
    app_ctx_t *ctx,
    fsm_t *f,
    bool inicial)
{
    if (inicial &&
        f->estado != ST_ESPERA_SENSOR) {

        return;
    }

    if (!inicial &&
        f->estado != ST_ALERTA) {

        return;
    }

    if (final_apertura_activo() &&
        final_cierre_activo()) {

        fallo(
            ctx,
            f,
            "GPIO21 y GPIO16 activos simultaneamente"
        );

        return;
    }

    if (inicial &&
        final_apertura_activo()) {

        ESP_LOGI(
            TAG,
            "ENCENDIDO: GPIO16 ya presionado"
        );

        entrar_espera_manguera(
            ctx,
            f
        );

        return;
    }

    if (!inicial &&
        (!final_cierre_activo() ||
         final_apertura_activo())) {

        fallo(
            ctx,
            f,
            "Apertura solicitada fuera de posicion cerrada GPIO21"
        );

        return;
    }

#if !BENCH_ENABLE_MOTOR

    fallo(
        ctx,
        f,
        "Motor inhibido: BENCH_ENABLE_MOTOR=0"
    );

    return;

#endif

    if (buzzer_apagar() != ESP_OK) {

        fallo(
            ctx,
            f,
            "Error apagando buzzer"
        );

        return;
    }

    f->estado = inicial
        ? ST_APERTURA_INICIAL
        : ST_ABRIENDO;

    f->orden_movimiento = false;
    f->parada_contacto = false;

    f->origen_liberado =
        !final_cierre_activo();

    xEventGroupSetBits(
        ctx->bits,
        BIT_UI_SUSPENDIDA
    );

    (void)led_encender(false);

    f->inicio_us =
        esp_timer_get_time();

    if (motor_abrir() != ESP_OK) {

        fallo(
            ctx,
            f,
            "Error ordenando abrir"
        );

        return;
    }

    f->orden_movimiento = true;

    ESP_LOGW(
        TAG,
        "%s: FI=0 BI=1; destino GPIO16",

        inicial
        ? "APERTURA INICIAL"
        : "APERTURA DESDE GPIO21"
    );
}

/* ==========================================
   CIERRE DEL MOTOR
   ========================================== */

static void iniciar_cierre(
    app_ctx_t *ctx,
    fsm_t *f)
{
    if (f->estado != ST_MONITOREO ||
        !f->referencia_ok ||
        !f->manguera_confirmada) {

        return;
    }

    if (!final_apertura_activo() ||
        final_cierre_activo()) {

        fallo(
            ctx,
            f,
            "No parte de posicion ABIERTA GPIO16"
        );

        return;
    }

#if !BENCH_ENABLE_MOTOR

    fallo(
        ctx,
        f,
        "Motor inhibido: BENCH_ENABLE_MOTOR=0"
    );

    return;

#endif

    if (buzzer_apagar() != ESP_OK ||
        led_encender(false) != ESP_OK) {

        fallo(
            ctx,
            f,
            "No se pudieron preparar salidas"
        );

        return;
    }

    f->estado = ST_CERRANDO;

    f->orden_movimiento = false;
    f->parada_contacto = false;
    f->origen_liberado = false;

    xEventGroupSetBits(
        ctx->bits,

        BIT_BURBUJA |
        BIT_UI_SUSPENDIDA
    );

    f->inicio_us =
        esp_timer_get_time();

    if (motor_cerrar() != ESP_OK) {

        fallo(
            ctx,
            f,
            "Error ordenando cerrar"
        );

        return;
    }

    f->orden_movimiento = true;

    ESP_LOGW(
        TAG,
        "BURBUJA: MOTOR CIERRA FI=1 BI=0; GPIO16 debe liberarse; destino GPIO21"
    );
}

/* ==========================================
   CONFIRMACION DE CIERRE
   ========================================== */

static void cierre_confirmado(
    app_ctx_t *ctx,
    fsm_t *f,
    const evento_t *ev)
{
    if (f->estado != ST_CERRANDO ||
        !f->orden_movimiento) {

        return;
    }

    if (ev->instante_us < f->inicio_us ||
        !final_cierre_activo()) {

        return;
    }

    if (!f->parada_contacto ||
        final_apertura_activo() ||
        !f->origen_liberado) {

        fallo(
            ctx,
            f,
            "Secuencia de finales invalida durante cierre"
        );

        return;
    }

    if (motor_detener() != ESP_OK) {

        fallo(
            ctx,
            f,
            "Error al ordenar parada en cierre"
        );

        return;
    }

    f->orden_movimiento = false;
    f->parada_contacto = false;

    f->estado = ST_ALERTA;

    xEventGroupSetBits(
        ctx->bits,
        BIT_CIERRE_OK
    );

    if (buzzer_encender() != ESP_OK) {

        fallo(
            ctx,
            f,
            "Error activando buzzer"
        );

        return;
    }

    xEventGroupClearBits(
        ctx->bits,
        BIT_UI_SUSPENDIDA
    );

    mostrar(
        ctx,
        UI_BURBUJA
    );

    f->led_estado = true;

    f->ultimo_led =
        xTaskGetTickCount();

    (void)led_encender(true);

    ESP_LOGW(
        TAG,
        "GPIO16 liberado -> GPIO21 confirmado -> MOTOR OFF -> BUZZER -> OLED"
    );
}

/* ==========================================
   CONFIRMACION DE APERTURA
   ========================================== */

static void apertura_confirmada(
    app_ctx_t *ctx,
    fsm_t *f,
    const evento_t *ev)
{
    if ((f->estado != ST_ABRIENDO &&
         f->estado != ST_APERTURA_INICIAL) ||
        !f->orden_movimiento) {

        return;
    }

    if (ev->instante_us < f->inicio_us ||
        !final_apertura_activo()) {

        return;
    }

    if (!f->parada_contacto ||
        final_cierre_activo() ||
        !f->origen_liberado) {

        fallo(
            ctx,
            f,
            "Secuencia de finales invalida durante apertura"
        );

        return;
    }

    entrar_espera_manguera(
        ctx,
        f
    );
}

/* ==========================================
   SUPERVISION DEL MOTOR
   ========================================== */

static void supervisar_motor(
    app_ctx_t *ctx,
    fsm_t *f)
{
    const bool abriendo =
        f->estado == ST_ABRIENDO ||
        f->estado == ST_APERTURA_INICIAL;

    const bool cerrando =
        f->estado == ST_CERRANDO;

    if (!abriendo && !cerrando) {

        return;
    }

    const bool extremo_abierto =
        final_apertura_activo();

    const bool extremo_cerrado =
        final_cierre_activo();

    if (extremo_abierto &&
        extremo_cerrado) {

        fallo(
            ctx,
            f,
            "Ambos finales activos simultaneamente"
        );

        return;
    }

    const bool origen_activo =
        abriendo
        ? extremo_cerrado
        : extremo_abierto;

    const bool destino_activo =
        abriendo
        ? extremo_abierto
        : extremo_cerrado;

    if (!origen_activo &&
        !f->origen_liberado) {

        f->origen_liberado = true;

        ESP_LOGI(
            TAG,
            "GPIO%d LIBERADO: movimiento correcto hacia GPIO%d",

            abriendo
            ? PIN_CIERRE
            : PIN_APERTURA,

            abriendo
            ? PIN_APERTURA
            : PIN_CIERRE
        );
    }

    const int64_t ahora_us =
        esp_timer_get_time();

    if (destino_activo &&
        !f->parada_contacto) {

        if (!f->origen_liberado) {

            fallo(
                ctx,
                f,
                "Destino activo sin liberar el origen"
            );

            return;
        }

        if (motor_detener() != ESP_OK) {

            fallo(
                ctx,
                f,
                "Error al detener en final de destino"
            );

            return;
        }

        f->parada_contacto = true;

        f->contacto_us = ahora_us;

        ESP_LOGW(
            TAG,
            "CONTACTO RAW GPIO%d: MOTOR OFF; esperando antirrebote",

            abriendo
            ? PIN_APERTURA
            : PIN_CIERRE
        );
    }

    if (f->parada_contacto) {

        if ((ahora_us - f->contacto_us) / 1000 >
            FINAL_CONFIRMACION_MS) {

            fallo(
                ctx,
                f,
                "Contacto no confirmado dentro del plazo"
            );
        }

        return;
    }

    const int limite =
        abriendo
        ? MOTOR_APERTURA_LIMITE_MS
        : MOTOR_CIERRE_LIMITE_MS;

    if ((ahora_us - f->inicio_us) / 1000 >
        limite) {

        fallo(
            ctx,
            f,
            "TIMEOUT: el final de destino nunca se activo"
        );
    }
}

/* ==========================================
   TAREA PRINCIPAL FREERTOS
   ========================================== */

void control_tarea(void *arg)
{
    app_ctx_t *ctx =
        (app_ctx_t *)arg;

    fsm_t f = {

        .estado = ST_ESPERA_SENSOR,

        .referencia_ok = false,
        .manguera_confirmada = false,

        .ultima_clase = EV_SENSOR_AUSENCIA,

        .orden_movimiento = false,
        .parada_contacto = false,
        .origen_liberado = false,

        .ultimo_led = xTaskGetTickCount()
    };

    ESP_ERROR_CHECK(
        motor_detener()
    );

    ESP_ERROR_CHECK(
        buzzer_apagar()
    );

    ESP_ERROR_CHECK(
        led_encender(false)
    );

    mostrar(
        ctx,
        UI_VERIFICA_SENSOR
    );

    vTaskDelay(
        pdMS_TO_TICKS(30)
    );

    ESP_LOGI(
        TAG,
        "INICIO: GPIO16 (abierto)=%d, GPIO21 (cerrado)=%d",

        final_apertura_activo()
        ? 0
        : 1,

        final_cierre_activo()
        ? 0
        : 1
    );

    iniciar_apertura(
        ctx,
        &f,
        true
    );

    for (;;) {

        /* SUPERVISION DE FALLOS */

        if (f.estado != ST_FALLO &&
            (xEventGroupGetBits(ctx->bits) &
             BIT_FALLO)) {

            fallo(
                ctx,
                &f,
                "Fallo asincrono / cola de eventos llena"
            );
        }

        supervisar_motor(
            ctx,
            &f
        );

        evento_t ev;

        /* RECEPCION DE EVENTOS */

        if (xQueueReceive(
                ctx->cola_control,
                &ev,
                pdMS_TO_TICKS(CONTROL_PERIODO_MS)
            ) == pdPASS &&
            f.estado != ST_FALLO) {

            switch (ev.tipo) {

                /* REFERENCIA DEL SENSOR */

                case EV_SENSOR_REFERENCIA:

                    f.referencia_ok = true;

                    f.ultima_clase =
                        EV_SENSOR_AGUA;

                    ESP_LOGI(
                        TAG,
                        "REFERENCIA SENSOR AD: %ld mV",
                        (long)ev.dato
                    );

                    intentar_monitoreo(
                        ctx,
                        &f
                    );

                    break;

                /* AGUA DETECTADA */

                case EV_SENSOR_AGUA:

                    f.ultima_clase =
                        EV_SENSOR_AGUA;

                    xEventGroupClearBits(
                        ctx->bits,

                        BIT_BURBUJA |
                        BIT_TUBO_AUSENTE
                    );

                    intentar_monitoreo(
                        ctx,
                        &f
                    );

                    break;

                /* BURBUJA DETECTADA */

                case EV_SENSOR_BURBUJA:

                    f.ultima_clase =
                        EV_SENSOR_BURBUJA;

                    xEventGroupSetBits(
                        ctx->bits,
                        BIT_BURBUJA
                    );

                    iniciar_cierre(
                        ctx,
                        &f
                    );

                    break;

                /* AUSENCIA DE MANGUERA */

                case EV_SENSOR_AUSENCIA:

                    f.ultima_clase =
                        EV_SENSOR_AUSENCIA;

                    xEventGroupSetBits(
                        ctx->bits,
                        BIT_TUBO_AUSENTE
                    );

                    if (f.estado == ST_MONITOREO ||
                        f.estado == ST_ESPERA_MANGUERA) {

                        f.estado =
                            ST_ESPERA_MANGUERA;

                        f.manguera_confirmada =
                            false;

                        (void)led_encender(false);

                        mostrar(
                            ctx,
                            UI_COLOCA_MANGUERA
                        );
                    }

                    break;

                /* FALLO DEL SENSOR */

                case EV_SENSOR_FALLO:

                    fallo(
                        ctx,
                        &f,
                        "ADC o sensor invalido"
                    );

                    break;

                /* FINAL DE CIERRE P2 */

                case EV_LIM_CIERRE:

                    cierre_confirmado(
                        ctx,
                        &f,
                        &ev
                    );

                    break;

                /* FINAL DE APERTURA P1 */

                case EV_LIM_APERTURA:

                    apertura_confirmada(
                        ctx,
                        &f,
                        &ev
                    );

                    break;

                /* BOTON S1 */

                case EV_SILENCIAR:

                    if (f.estado == ST_ALERTA) {

                        if (buzzer_apagar() != ESP_OK) {

                            fallo(
                                ctx,
                                &f,
                                "Error apagando buzzer"
                            );

                        } else {

                            xEventGroupSetBits(
                                ctx->bits,
                                BIT_SILENCIADA
                            );

                            ESP_LOGI(
                                TAG,
                                "BUZZER SILENCIADO, ALERTA CONTINUA"
                            );
                        }
                    }

                    break;

                /* BOTON S2 */

                case EV_ABRIR:

                    if (f.estado == ST_ALERTA) {

                        iniciar_apertura(
                            ctx,
                            &f,
                            false
                        );

                    } else if (
                        f.estado ==
                        ST_ESPERA_MANGUERA) {

                        f.manguera_confirmada =
                            true;

                        ESP_LOGI(
                            TAG,
                            "COLOCACION CONFIRMADA MANUALMENTE (BOTON 2)"
                        );

                        intentar_monitoreo(
                            ctx,
                            &f
                        );
                    }

                    break;

                /* FALLO OLED */

                case EV_OLED_FALLO:

                    fallo(
                        ctx,
                        &f,
                        "Error de pantalla OLED"
                    );

                    break;

                default:

                    break;
            }
        }

        /* PARPADEO DEL LED */

        if (f.estado == ST_ALERTA ||
            f.estado == ST_FALLO) {

            TickType_t ahora =
                xTaskGetTickCount();

            if (ahora - f.ultimo_led >=
                pdMS_TO_TICKS(LED_PARPADEO_MS)) {

                f.ultimo_led = ahora;

                f.led_estado =
                    !f.led_estado;

                (void)led_encender(
                    f.led_estado
                );
            }
        }
    }
}
