idf_component_register(
    SRCS "main.c" "sensor_ir.c" "motor.c" "alertas.c" "botones.c"
         "finales_carrera.c" "control.c" "ui.c"
    INCLUDE_DIRS "."
    REQUIRES esp_driver_gpio esp_driver_i2c esp_adc esp_timer freertos log
)
