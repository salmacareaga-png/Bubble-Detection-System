#pragma once
#include "driver/gpio.h"

/* CONFIGURACION DE BANCO */

#define BENCH_SENSOR_SIMULADO       0
#define BENCH_ENABLE_MOTOR          1

/* ==========================================
   XIAO ESP32-C6 - DISTRIBUCION DE PINES
   ========================================== */

#define PIN_IR                      GPIO_NUM_0    /* D0 - AD */
#define PIN_FI                      GPIO_NUM_1    /* D1 - MOTOR */
#define PIN_BI                      GPIO_NUM_2    /* D2 - MOTOR */
#define PIN_CIERRE                  GPIO_NUM_21   /* D3 - P2 */

#define PIN_OLED_SDA                GPIO_NUM_22   /* D4 */
#define PIN_OLED_SCL                GPIO_NUM_23   /* D5 */

#define PIN_APERTURA                GPIO_NUM_16   /* D6 - P1 */
#define PIN_BUZZER                  GPIO_NUM_17   /* D7 */

#define PIN_BOTON_APERTURA          GPIO_NUM_19   /* D8 - S2 */
#define PIN_BOTON_SILENCIO          GPIO_NUM_20   /* D9 - S1 */
#define PIN_LED                     GPIO_NUM_18   /* D10 */

/* ==========================================
   OLED
   ========================================== */

#define OLED_DIRECCION              0x3C
#define OLED_FRECUENCIA_HZ          100000

/* ==========================================
   SENSOR INFRARROJO
   ========================================== */

#define SENSOR_UMBRAL_BURBUJA_MV    1000
#define SENSOR_HISTERESIS_MV        50
#define SENSOR_PERIODO_MS           10
#define SENSOR_CONFIRMACIONES       4
#define SENSOR_REFERENCIA_MUESTRAS  50
#define SENSOR_ERRORES_CONSECUTIVOS 3
#define SENSOR_MAX_MV               3300

#define SENSOR_AUSENCIA_HABILITADA  0
#define SENSOR_UMBRAL_AUSENCIA_MV   2900

/* ==========================================
   ENTRADAS
   ========================================== */

#define ENTRADAS_PERIODO_MS         10
#define ENTRADAS_REBOTE_MS          20
#define FINAL_CONFIRMACION_MS       100

/* ==========================================
   MOTOR
   ========================================== */

#define MOTOR_CIERRE_LIMITE_MS      8000
#define MOTOR_APERTURA_LIMITE_MS    8000

/* ==========================================
   CONTROL
   ========================================== */

#define CONTROL_PERIODO_MS          10
#define LED_PARPADEO_MS             400
#define OLED_PARPADEO_MS            450
#define COLA_EVENTOS_TAMANO         24
