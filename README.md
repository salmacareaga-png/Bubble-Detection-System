# Sensor de goteo y detección de burbujas de aire

![ESP32-C6](https://img.shields.io/badge/MCU-ESP32--C6-blue) ![ESP-IDF](https://img.shields.io/badge/ESP--IDF-6.1-red) ![Estado](https://img.shields.io/badge/Estado-Prototipo%20experimental-orange)

Prototipo de un sistema embebido para detectar burbujas de aire en una manguera de suero mediante un sensor infrarojo y activa una alarma. 

## Características 

- Adquisición de la salida analógica AD del sensor infrarrojo
- Filtrado digital, histéresis y confirmación de lecturas consecutivas.
- Control de un motor bidireccional mediante señales FI y BI.
- Supervisión de dos finales de carrera y tiempos máximos de movimiento.
- Pantalla OLED con mensajes de estado, LED y buzzer.
- Botones para silenciar la alarma y solicitar apertura o confirmar manualmente la colocación de la manguera.
- Máquina de estados con FreeRTOS, colas y grupos de eventos.


| Componente o señal | Pin XIAO | GPIO | Función |
|---|---|---|---|
| Sensor infrarrojo, salida analógica AD | D0 | GPIO0 | Entrada ADC1, canal 0 |
| Controlador del motor, entrada FI | D1 | GPIO1 | Salida digital |
| Controlador del motor, entrada BI | D2 | GPIO2 | Salida digital |
| Buzzer | D3 | GPIO21 | Salida digital |
| OLED SDA | D4 | GPIO22 | Datos I²C |
| OLED SCL | D5 | GPIO23 | Reloj I²C |
| Final de carrera de cierre | D6 | GPIO16 | Entrada digital activa en bajo |
| Final de carrera de apertura | D7 | GPIO17 | Entrada digital activa en bajo |
| Pulsador S2, apertura y confirmación | D8 | GPIO19 | Entrada digital activa en bajo |
| Pulsador S1, silencio | D9 | GPIO20 | Entrada digital activa en bajo |
| LED indicador | D10 | GPIO18 | Salida digital |


## Contenido 
El respositorio contiene: 
-​Archivos CAD de la carcasa nativos
-​Esquemáticos electrónicos.
-​Código fuente documentado.




## Autoría 

Elaborado por Salma Careaga Luciana Guevara y Joselin Tarifa
