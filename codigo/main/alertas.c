#include "alertas.h"
#include "configuracion.h"
#include "driver/gpio.h"
#include "esp_log.h"

static const char *TAG = "ALARMAS";
static bool buzzer_estado = false;

esp_err_t alertas_iniciar(void)
{
    gpio_config_t cfg = {

        .pin_bit_mask =
            (1ULL << PIN_BUZZER) |
            (1ULL << PIN_LED),

        .mode = GPIO_MODE_OUTPUT,
        .pull_up_en = GPIO_PULLUP_DISABLE,
        .pull_down_en = GPIO_PULLDOWN_ENABLE,
        .intr_type = GPIO_INTR_DISABLE
    };

    esp_err_t e = gpio_config(&cfg);

    if (e != ESP_OK)
        return e;

    e = gpio_set_level(PIN_BUZZER, 0);

    if (e != ESP_OK)
        return e;

    buzzer_estado = false;

    return gpio_set_level(PIN_LED, 0);
}

esp_err_t buzzer_encender(void)
{
    esp_err_t e = gpio_set_level(
        PIN_BUZZER,
        1
    );

    if (e == ESP_OK && !buzzer_estado) {

        buzzer_estado = true;

        ESP_LOGW(TAG,
                 "BUZZER ON: GPIO17=HIGH");
    }

    return e;
}

esp_err_t buzzer_apagar(void)
{
    esp_err_t e = gpio_set_level(
        PIN_BUZZER,
        0
    );

    if (e == ESP_OK && buzzer_estado) {

        buzzer_estado = false;

        ESP_LOGI(TAG,
                 "BUZZER OFF: GPIO17=LOW");
    }

    return e;
}

esp_err_t led_encender(bool b)
{
    return gpio_set_level(
        PIN_LED,
        b ? 1 : 0
    );
}
