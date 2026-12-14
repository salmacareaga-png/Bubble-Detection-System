#include <stdbool.h>
#include "sensor_ir.h"
#include "configuracion.h"
#include "eventos.h"
#include "esp_adc/adc_oneshot.h"
#include "esp_adc/adc_cali.h"
#include "esp_adc/adc_cali_scheme.h"
#include "esp_log.h"
#include "freertos/task.h"

static const char *TAG = "SENSOR";

static adc_oneshot_unit_handle_t adc = NULL;
static adc_cali_handle_t calibracion = NULL;

static adc_unit_t unidad_adc;
static adc_channel_t canal_adc;

typedef enum {
    CL_AGUA,
    CL_BURBUJA,
    CL_AUSENCIA
} clase_t;

esp_err_t sensor_ir_iniciar(void)
{
    esp_err_t err = adc_oneshot_io_to_channel(
        PIN_IR,
        &unidad_adc,
        &canal_adc
    );

    if (err != ESP_OK) {

        ESP_LOGE(TAG,
                 "GPIO%d no tiene ADC",
                 (int)PIN_IR);

        return err;
    }

    adc_oneshot_unit_init_cfg_t unidad = {
        .unit_id = unidad_adc
    };

    err = adc_oneshot_new_unit(
        &unidad,
        &adc
    );

    if (err != ESP_OK)
        return err;

    adc_oneshot_chan_cfg_t canal = {

        .atten = ADC_ATTEN_DB_12,
        .bitwidth = ADC_BITWIDTH_12
    };

    err = adc_oneshot_config_channel(
        adc,
        canal_adc,
        &canal
    );

    if (err != ESP_OK)
        return err;

    adc_cali_curve_fitting_config_t cfg = {

        .unit_id = unidad_adc,
        .chan = canal_adc,
        .atten = ADC_ATTEN_DB_12,
        .bitwidth = ADC_BITWIDTH_12
    };

    err = adc_cali_create_scheme_curve_fitting(
        &cfg,
        &calibracion
    );

    if (err != ESP_OK) {

        ESP_LOGE(TAG,
                 "Sin calibracion ADC valida: %s",
                 esp_err_to_name(err));

        return err;
    }

    return ESP_OK;
}

esp_err_t sensor_ir_leer_mv(int *mv)
{
    if (mv == NULL ||
        adc == NULL ||
        calibracion == NULL) {

        return ESP_ERR_INVALID_STATE;
    }

    int bruto = 0;

    esp_err_t err = adc_oneshot_read(
        adc,
        canal_adc,
        &bruto
    );

    if (err != ESP_OK)
        return err;

    return adc_cali_raw_to_voltage(
        calibracion,
        bruto,
        mv
    );
}

static clase_t clasificar(
    int mv,
    clase_t previa)
{

#if SENSOR_AUSENCIA_HABILITADA

    if (mv >= SENSOR_UMBRAL_AUSENCIA_MV)
        return CL_AUSENCIA;

#endif

    if (previa == CL_BURBUJA) {

        return (
            mv >
            SENSOR_UMBRAL_BURBUJA_MV +
            SENSOR_HISTERESIS_MV
        )
        ? CL_AGUA
        : CL_BURBUJA;
    }

    return (
        mv <= SENSOR_UMBRAL_BURBUJA_MV
    )
    ? CL_BURBUJA
    : CL_AGUA;
}

static bool publicar(
    app_ctx_t *ctx,
    evento_tipo_t t,
    int valor)
{
    if (app_publicar(ctx, t, valor) == pdPASS)
        return true;

    ESP_LOGE(TAG,
             "Cola llena; estado de FALLO");

    xEventGroupSetBits(
        ctx->bits,
        BIT_FALLO
    );

    return false;
}

void sensor_ir_tarea(void *arg)
{
    app_ctx_t *ctx = (app_ctx_t *)arg;

    bool primer = true;
    bool referencia_valida = false;
    bool aviso_sin_referencia = false;

    int mv_filtrado = 0;
    int agua_seguida = 0;
    int fallos = 0;

    clase_t estable = CL_AGUA;
    clase_t propuesta = CL_AGUA;

    int confirmaciones = 0;

    TickType_t proxima = xTaskGetTickCount();
    TickType_t registro = proxima;

    ESP_LOGW(TAG,
             "NO ARMADO: esperando %d lecturas > %d mV",
             SENSOR_REFERENCIA_MUESTRAS,
             SENSOR_UMBRAL_BURBUJA_MV +
             SENSOR_HISTERESIS_MV);

    for (;;) {

        int mv = 0;

        esp_err_t err = sensor_ir_leer_mv(&mv);

        if (err != ESP_OK ||
            mv < 0 ||
            mv > SENSOR_MAX_MV) {

            if (++fallos ==
                SENSOR_ERRORES_CONSECUTIVOS) {

                (void)publicar(
                    ctx,
                    EV_SENSOR_FALLO,
                    (int)err
                );
            }

            vTaskDelayUntil(
                &proxima,
                pdMS_TO_TICKS(SENSOR_PERIODO_MS)
            );

            continue;
        }

        fallos = 0;

        if (primer) {

            mv_filtrado = mv;
            primer = false;

        } else {

            mv_filtrado =
                (3 * mv_filtrado + mv) / 4;
        }

        if (!referencia_valida) {

            if (mv_filtrado >
                SENSOR_UMBRAL_BURBUJA_MV +
                SENSOR_HISTERESIS_MV) {

                if (++agua_seguida >=
                    SENSOR_REFERENCIA_MUESTRAS) {

                    referencia_valida = true;
                    estable = CL_AGUA;
                    propuesta = CL_AGUA;

                    confirmaciones = 0;

                    (void)publicar(
                        ctx,
                        EV_SENSOR_REFERENCIA,
                        mv_filtrado
                    );

                    ESP_LOGI(TAG,
                             "REFERENCIA ESTABLE: %d mV (pendiente validar agua)",
                             mv_filtrado);
                }

            } else {

                agua_seguida = 0;

                if (!aviso_sin_referencia) {

                    ESP_LOGW(TAG,
                             "INICIO %d mV: NO ARMADO",
                             mv_filtrado);

                    aviso_sin_referencia = true;
                }
            }

        } else {

            clase_t nueva = clasificar(
                mv_filtrado,
                estable
            );

            if (nueva != propuesta) {

                propuesta = nueva;
                confirmaciones = 1;

            } else if (
                confirmaciones <
                SENSOR_CONFIRMACIONES) {

                ++confirmaciones;
            }

            if (nueva != estable &&
                confirmaciones >=
                SENSOR_CONFIRMACIONES) {

                estable = nueva;

                evento_tipo_t tipo =
                    EV_SENSOR_AGUA;

                if (estable == CL_BURBUJA)
                    tipo = EV_SENSOR_BURBUJA;

                if (estable == CL_AUSENCIA)
                    tipo = EV_SENSOR_AUSENCIA;

                (void)publicar(
                    ctx,
                    tipo,
                    mv_filtrado
                );

                ESP_LOGI(TAG,
                         "Clasificacion %d; ADC=%d mV",
                         (int)estable,
                         mv_filtrado);
            }
        }

        if ((xTaskGetTickCount() - registro) >=
            pdMS_TO_TICKS(2000)) {

            ESP_LOGI(TAG,
                     "AD=%d mV, referencia=%s",
                     mv_filtrado,
                     referencia_valida
                     ? "OK"
                     : "PENDIENTE");

            registro = xTaskGetTickCount();
        }

        vTaskDelayUntil(
            &proxima,
            pdMS_TO_TICKS(SENSOR_PERIODO_MS)
        );
    }
}
