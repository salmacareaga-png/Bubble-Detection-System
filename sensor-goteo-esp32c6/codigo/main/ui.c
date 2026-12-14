#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>
#include "ui.h"
#include "configuracion.h"
#include "driver/i2c_master.h"
#include "esp_log.h"
#include "freertos/task.h"

static const char *TAG = "OLED";

static i2c_master_bus_handle_t bus = NULL;
static i2c_master_dev_handle_t oled = NULL;

static uint8_t imagen[1024];

/* Fuente de caracteres 5x7 */

static const uint8_t letras[40][5] = {

    {0,0,0,0,0},

    {0x7e,0x11,0x11,0x11,0x7e},
    {0x7f,0x49,0x49,0x49,0x36},
    {0x3e,0x41,0x41,0x41,0x22},
    {0x7f,0x41,0x41,0x22,0x1c},
    {0x7f,0x49,0x49,0x49,0x41},
    {0x7f,0x09,0x09,0x09,0x01},
    {0x3e,0x41,0x49,0x49,0x7a},
    {0x7f,0x08,0x08,0x08,0x7f},
    {0,0x41,0x7f,0x41,0},
    {0x20,0x40,0x41,0x3f,0x01},
    {0x7f,0x08,0x14,0x22,0x41},
    {0x7f,0x40,0x40,0x40,0x40},
    {0x7f,0x02,0x0c,0x02,0x7f},
    {0x7f,0x04,0x08,0x10,0x7f},
    {0x3e,0x41,0x41,0x41,0x3e},
    {0x7f,0x09,0x09,0x09,0x06},
    {0x3e,0x41,0x51,0x21,0x5e},
    {0x7f,0x09,0x19,0x29,0x46},
    {0x46,0x49,0x49,0x49,0x31},
    {0x01,0x01,0x7f,0x01,0x01},
    {0x3f,0x40,0x40,0x40,0x3f},
    {0x1f,0x20,0x40,0x20,0x1f},
    {0x7f,0x20,0x18,0x20,0x7f},
    {0x63,0x14,0x08,0x14,0x63},
    {0x03,0x04,0x78,0x04,0x03},
    {0x61,0x51,0x49,0x45,0x43},

    {0x3e,0x45,0x49,0x51,0x3e},
    {0,0x42,0x7f,0x40,0},
    {0x42,0x61,0x51,0x49,0x46},
    {0x21,0x41,0x45,0x4b,0x31},
    {0x18,0x14,0x12,0x7f,0x10},
    {0x27,0x45,0x45,0x45,0x39},
    {0x3c,0x4a,0x49,0x49,0x30},
    {0x01,0x71,0x09,0x05,0x03},
    {0x36,0x49,0x49,0x49,0x36},
    {0x06,0x49,0x49,0x29,0x1e},

    {0,0x36,0x36,0,0},
    {0,0,0x60,0x60,0},
    {0x08,0x08,0x08,0x08,0x08}
};

static unsigned indice(char c)
{
    if (c >= 'A' && c <= 'Z')
        return 1U + (unsigned)(c - 'A');

    if (c >= '0' && c <= '9')
        return 27U + (unsigned)(c - '0');

    if (c == ':')
        return 37;

    if (c == '.')
        return 38;

    if (c == '-')
        return 39;

    return 0;
}

static void pixel(int x, int y)
{
    if (x >= 0 && x < 128 &&
        y >= 0 && y < 64) {

        imagen[x + (y / 8) * 128] |=
            (uint8_t)(1U << (y % 8));
    }
}

static void texto(
    int x,
    int y,
    const char *txt,
    int escala)
{
    for (; *txt; ++txt, x += 6 * escala) {

        const uint8_t *g =
            letras[indice(*txt)];

        for (int col = 0; col < 5; ++col) {

            for (int fila = 0;
                 fila < 7;
                 ++fila) {

                if (!(g[col] & (1U << fila)))
                    continue;

                for (int a = 0;
                     a < escala;
                     ++a) {

                    for (int b = 0;
                         b < escala;
                         ++b) {

                        pixel(
                            x + col * escala + a,
                            y + fila * escala + b
                        );
                    }
                }
            }
        }
    }
}

static esp_err_t comando(uint8_t c)
{
    uint8_t cmd[] = {
        0x00,
        c
    };

    return i2c_master_transmit(
        oled,
        cmd,
        sizeof(cmd),
        100
    );
}

esp_err_t ui_iniciar(void)
{
    i2c_master_bus_config_t bus_cfg = {

        .i2c_port = I2C_NUM_0,
        .sda_io_num = PIN_OLED_SDA,
        .scl_io_num = PIN_OLED_SCL,
        .clk_source = I2C_CLK_SRC_DEFAULT,
        .glitch_ignore_cnt = 7,
        .flags.enable_internal_pullup = true
    };

    esp_err_t e = i2c_new_master_bus(
        &bus_cfg,
        &bus
    );

    if (e != ESP_OK)
        return e;

    e = i2c_master_probe(
        bus,
        OLED_DIRECCION,
        100
    );

    if (e != ESP_OK)
        return e;

    i2c_device_config_t dcfg = {

        .dev_addr_length = I2C_ADDR_BIT_LEN_7,
        .device_address = OLED_DIRECCION,
        .scl_speed_hz = OLED_FRECUENCIA_HZ
    };

    e = i2c_master_bus_add_device(
        bus,
        &dcfg,
        &oled
    );

    if (e != ESP_OK)
        return e;

    const uint8_t init[] = {

        0xAE,
        0xD5,0x80,
        0xA8,0x3F,
        0xD3,0x00,
        0x40,
        0x8D,0x14,
        0x20,0x00,
        0xA1,
        0xC8,
        0xDA,0x12,
        0x81,0x7F,
        0xD9,0xF1,
        0xDB,0x20,
        0xA4,
        0xA6,
        0x2E,
        0xAF
    };

    for (size_t i = 0;
         i < sizeof(init);
         ++i) {

        e = comando(init[i]);

        if (e != ESP_OK)
            return e;
    }

    return ESP_OK;
}

static esp_err_t transferir(void)
{
    const uint8_t rangos[] = {

        0x21,0,127,
        0x22,0,7
    };

    for (size_t i = 0;
         i < sizeof(rangos);
         ++i) {

        esp_err_t e = comando(
            rangos[i]
        );

        if (e != ESP_OK)
            return e;
    }

    for (int i = 0;
         i < 1024;
         i += 32) {

        uint8_t paquete[33];

        paquete[0] = 0x40;

        memcpy(
            paquete + 1,
            imagen + i,
            32
        );

        esp_err_t e =
            i2c_master_transmit(
                oled,
                paquete,
                sizeof(paquete),
                100
            );

        if (e != ESP_OK)
            return e;
    }

    return ESP_OK;
}

esp_err_t ui_mostrar(
    vista_t vista,
    bool visible)
{
    memset(
        imagen,
        0,
        sizeof(imagen)
    );

    if (visible) {

        switch (vista) {

            case UI_VERIFICA_SENSOR:

                texto(16,12,"VERIFICA",2);
                texto(28,37,"SENSOR",2);

                break;

            case UI_MONITOREO:

                texto(4,24,"MONITOREANDO...",1);

                break;

            case UI_COLOCA_MANGUERA:

                texto(10,12,"COLOCA LA",2);
                texto(16,37,"MANGUERA",2);

                break;

            case UI_CERRANDO:

                texto(19,22,"CERRANDO",2);

                break;

            case UI_BURBUJA:

                texto(22,12,"BURBUJA",2);
                texto(10,37,"DETECTADA",2);

                break;

            case UI_ABRIENDO:

                texto(16,22,"ABRIENDO",2);

                break;

            case UI_FALLO:

                texto(28,11,"FALLO",2);
                texto(6,38,"REVISAR SISTEMA",1);

                break;
        }
    }

#if BENCH_SENSOR_SIMULADO

    texto(4,56,"BANCO SIMULADO",1);

#endif

    return transferir();
}

void ui_tarea(void *arg)
{
    app_ctx_t *ctx = (app_ctx_t *)arg;

    vista_t actual =
        UI_VERIFICA_SENSOR;

    vista_t pedido;

    bool visible = true;
    bool necesita = true;

    TickType_t parpadeo =
        xTaskGetTickCount();

    for (;;) {

        if (xQueueReceive(
                ctx->cola_ui,
                &pedido,
                pdMS_TO_TICKS(50)
            ) == pdPASS) {

            actual = pedido;
            visible = true;
            necesita = true;

            parpadeo = xTaskGetTickCount();

        } else if (
            actual == UI_BURBUJA &&
            xTaskGetTickCount() - parpadeo >=
            pdMS_TO_TICKS(OLED_PARPADEO_MS)) {

            visible = !visible;
            parpadeo = xTaskGetTickCount();
            necesita = true;
        }

        if (!necesita)
            continue;

        if (xEventGroupGetBits(ctx->bits) &
            BIT_UI_SUSPENDIDA)
            continue;

        necesita = false;

        esp_err_t e = ui_mostrar(
            actual,
            visible
        );

        if (e != ESP_OK) {

            ESP_LOGE(TAG,
                     "Error OLED: %s",
                     esp_err_to_name(e));

            if (app_publicar(
                    ctx,
                    EV_OLED_FALLO,
                    (int32_t)e
                ) != pdPASS) {

                xEventGroupSetBits(
                    ctx->bits,
                    BIT_FALLO
                );
            }

            vTaskDelay(
                pdMS_TO_TICKS(250)
            );
        }
    }
}
