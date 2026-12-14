#pragma once
#include "esp_err.h"

typedef enum { MOTOR_QUIETO, MOTOR_CIERRE, MOTOR_APERTURA } motor_direccion_t;
esp_err_t motor_iniciar(void);
esp_err_t motor_cerrar(void);
esp_err_t motor_abrir(void);
esp_err_t motor_detener(void);
motor_direccion_t motor_direccion(void);
