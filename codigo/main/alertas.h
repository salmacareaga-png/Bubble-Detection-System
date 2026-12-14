#pragma once
#include <stdbool.h>
#include "esp_err.h"
esp_err_t alertas_iniciar(void);
esp_err_t buzzer_encender(void);
esp_err_t buzzer_apagar(void);
esp_err_t led_encender(bool encendido);
