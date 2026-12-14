#include "finales_carrera.h"
#include "configuracion.h"
#include "driver/gpio.h"

esp_err_t finales_iniciar(void)
{
    gpio_config_t cfg = {
        .pin_bit_mask = (1ULL << PIN_CIERRE) | (1ULL << PIN_APERTURA),
        .mode = GPIO_MODE_INPUT,
        .pull_up_en = GPIO_PULLUP_ENABLE,
        .pull_down_en = GPIO_PULLDOWN_DISABLE,
        .intr_type = GPIO_INTR_DISABLE
    };
    return gpio_config(&cfg);
}
bool final_cierre_activo(void) { return gpio_get_level(PIN_CIERRE) == 0; }
bool final_apertura_activo(void) { return gpio_get_level(PIN_APERTURA) == 0; }
