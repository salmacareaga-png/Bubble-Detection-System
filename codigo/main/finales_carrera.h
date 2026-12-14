#pragma once
#include <stdbool.h>
#include "esp_err.h"
esp_err_t finales_iniciar(void);
bool final_cierre_activo(void);
bool final_apertura_activo(void);
