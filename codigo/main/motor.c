#include "motor.h"
#include "configuracion.h"
#include "driver/gpio.h"
#include "esp_log.h"

static const char *TAG = "MOTOR";
static motor_direccion_t direccion = MOTOR_QUIETO;

static esp_err_t salida(int fi, int bi)
{
    /* Primero ambas entradas a LOW; evita invertir con ambas activas. */
    esp_err_t e = gpio_set_level(PIN_FI, 0);
    if (e != ESP_OK) return e;
    e = gpio_set_level(PIN_BI, 0);
    if (e != ESP_OK) return e;
#if BENCH_ENABLE_MOTOR
    if (fi) {
        e = gpio_set_level(PIN_FI, 1);
        if (e != ESP_OK) return e;
    }
    if (bi) {
        e = gpio_set_level(PIN_BI, 1);
        if (e != ESP_OK) return e;
    }
#else
    if (fi || bi) ESP_LOGW(TAG, "Giro inhibido: BENCH_ENABLE_MOTOR=0");
#endif
    return ESP_OK;
}

esp_err_t motor_iniciar(void)
{
    gpio_config_t cfg = {
        .pin_bit_mask = (1ULL << PIN_FI) | (1ULL << PIN_BI),
        .mode = GPIO_MODE_OUTPUT,
        .pull_up_en = GPIO_PULLUP_DISABLE,
        .pull_down_en = GPIO_PULLDOWN_ENABLE,
        .intr_type = GPIO_INTR_DISABLE
    };
    esp_err_t e = gpio_config(&cfg);
    if (e != ESP_OK) return e;
    direccion = MOTOR_QUIETO;
    return salida(0, 0);
}

esp_err_t motor_detener(void)
{
    esp_err_t e = salida(0, 0);
    if (e == ESP_OK && direccion != MOTOR_QUIETO) {
        ESP_LOGW(TAG, "ORDEN PARAR FI=0 BI=0 (rueda libre, no frenado activo)");
        direccion = MOTOR_QUIETO;
    }
    return e;
}

esp_err_t motor_cerrar(void)
{
    esp_err_t e = salida(1, 0);
    if (e == ESP_OK) {
        direccion = MOTOR_CIERRE;
        ESP_LOGW(TAG, "ORDEN CIERRE FI=%d BI=0", BENCH_ENABLE_MOTOR ? 1 : 0);
    }
    return e;
}

esp_err_t motor_abrir(void)
{
    esp_err_t e = salida(0, 1);
    if (e == ESP_OK) {
        direccion = MOTOR_APERTURA;
        ESP_LOGW(TAG, "ORDEN APERTURA FI=0 BI=%d", BENCH_ENABLE_MOTOR ? 1 : 0);
    }
    return e;
}

motor_direccion_t motor_direccion(void) { return direccion; }
