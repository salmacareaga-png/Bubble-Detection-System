#pragma once
#include <stdbool.h>
#include "esp_err.h"
#include "eventos.h"
esp_err_t ui_iniciar(void);
esp_err_t ui_mostrar(vista_t vista, bool visible);
void ui_tarea(void *arg);
