
#pragma once

#include "esp_err.h"

esp_err_t sensor_ir_iniciar(void);

esp_err_t sensor_ir_leer_nivel(int *nivel);

void sensor_ir_tarea(void *arg);
