# Sensor de goteo y detección de burbujas de aire

![ESP32-C6](https://img.shields.io/badge/MCU-ESP32--C6-blue) ![ESP-IDF](https://img.shields.io/badge/ESP--IDF-6.1-red) ![Estado](https://img.shields.io/badge/Estado-Prototipo%20experimental-orange)

Prototipo académico de un sistema embebido para detectar cambios ópticos asociados a burbujas de aire en una manguera de suero. El proyecto integra un sensor infrarrojo, una placa electrónica personalizada, una interfaz de usuario y un mecanismo motorizado diseñado para interrumpir el paso del líquido ante una detección.

> **Advertencia:** proyecto experimental para ensayos de laboratorio. No es un dispositivo médico validado ni debe conectarse a pacientes o vías de infusión reales. La detección óptica y el cierre efectivo de la manguera todavía requieren validación. Un final de carrera no demuestra que el flujo se haya interrumpido.

## Objetivo

Desarrollar un prototipo que permita estudiar la detección de burbujas mediante un sensor infrarrojo y evaluar una respuesta automática con señalización visual, acústica y accionamiento mecánico.

## Características implementadas en el firmware

- Adquisición de la salida analógica AD del sensor infrarrojo mediante ADC calibrado.
- Filtrado digital, histéresis y confirmación de lecturas consecutivas.
- Control de un motor bidireccional mediante señales FI y BI.
- Supervisión de dos finales de carrera y tiempos máximos de movimiento.
- Pantalla OLED con mensajes de estado, LED y buzzer.
- Botones para silenciar la alarma y solicitar apertura o confirmar manualmente la colocación de la manguera.
- Máquina de estados con FreeRTOS, colas y grupos de eventos.
- Diagnóstico independiente del buzzer y modo de simulación de eventos por consola.

Estas funciones están presentes en el código fuente; su presencia no demuestra su eficacia física o clínica.

## Arquitectura general

```mermaid
flowchart LR
    IR[Sensor IR: salida AD] --> MCU[XIAO ESP32-C6]
    BOT[Botones] --> MCU
    FC[Finales de carrera] --> MCU
    MCU --> OLED[Pantalla OLED]
    MCU --> AL[LED y buzzer]
    MCU --> DR[Driver de motor: FI / BI]
    DR --> MOT[Motor y mecanismo de cierre]
```

El firmware separa la adquisición del sensor, el procesamiento de entradas, el control de estados y la interfaz OLED en tareas independientes. El módulo de control coordina las órdenes de movimiento y alarma.

## Hardware y herramientas

| Elemento | Descripción |
| --- | --- |
| Microcontrolador | Seeed Studio XIAO ESP32-C6 |
| Sensor | Infrarrojo con salida analógica AD |
| Actuación | Motor DC y driver bidireccional; TA6586 en la documentación original |
| Posición | Dos finales de carrera |
| Interfaz | OLED I²C (dirección configurada `0x3C`), buzzer, LED y dos botones |
| Firmware | C, ESP-IDF 6.1 y FreeRTOS |
| Diseño electrónico | Altium Designer |
| Diseño mecánico | SolidWorks, modelos STEP y STL |

## Estructura del repositorio

```text
sensor-goteo-esp32c6/
├── README.md
├── .gitignore
├── .gitattributes
├── firmware/
│   ├── CMakeLists.txt
│   ├── sdkconfig
│   ├── sdkconfig.defaults
│   └── main/
│       ├── CMakeLists.txt
│       ├── main.c
│       ├── configuracion.h
│       ├── sensor_ir.c / .h
│       ├── control.c / .h
│       ├── motor.c / .h
│       ├── botones.c / .h
│       ├── finales_carrera.c / .h
│       ├── alertas.c / .h
│       ├── ui.c / .h
│       └── eventos.h
├── hardware/
│   └── pcb/                 # Proyecto Altium, esquema, PCB y bibliotecas
├── mechanical/
│   ├── CAD/                 # Piezas editables de SolidWorks
│   ├── STL/                 # Modelos para laminación e impresión 3D
│   ├── carcasa/             # Conjunto adicional recuperado del ZIP original
│   ├── simulacion.SLDASM
│   └── placafinalduncionando.step
└── docs/
    └── NOTAS.md             # Procedencia y pendientes de reproducción
```

## Compilación del firmware

Se requiere ESP-IDF 6.1 instalado y una terminal con su entorno activado. Desde la raíz del repositorio:

```powershell
cd firmware
idf.py build
```

El objetivo `esp32c6` ya figura en `sdkconfig` y `sdkconfig.defaults`. Si se necesita regenerar la configuración, utilizar `idf.py set-target esp32c6` teniendo en cuenta que puede reemplazar `sdkconfig`. La carpeta `build/` se genera localmente y no se versiona.

Para reproducir pruebas de laboratorio, revisar primero `main/configuracion.h`: el código recibido tiene `BENCH_ENABLE_MOTOR=1`, lo que habilita órdenes reales de movimiento. Mantener el motor sin alimentación para pruebas de lógica iniciales; no conectar a una vía de infusión. No se ha verificado una compilación nueva ni el comportamiento físico de esta copia reorganizada.

## Configuración y calibración

La asignación de pines y los parámetros se concentran en [`firmware/main/configuracion.h`](firmware/main/configuracion.h). La lógica de adquisición y clasificación está en [`firmware/main/sensor_ir.c`](firmware/main/sensor_ir.c). Los umbrales presentes son valores de desarrollo, no resultados de una calibración clínica. La detección automática de ausencia de manguera está deshabilitada en la versión recibida.

## Diseño electrónico y mecánico

El proyecto de Altium se encuentra en [`hardware/pcb/`](hardware/pcb/). Se incluye el esquema exportado a PDF y los archivos editables de diseño. Los modelos mecánicos se encuentran en [`mechanical/`](mechanical/), con archivos nativos de SolidWorks, STEP y STL. Los archivos G-code no forman parte de este repositorio base: dependen de la impresora, material y parámetros de laminación.

## Estado del proyecto y trabajo pendiente

- [x] Código fuente del sistema embebido.
- [x] Diseño de PCB y modelos mecánicos disponibles.
- [ ] Verificar compilación reproducible desde un clon limpio.
- [ ] Confirmar dependencias de Altium y SolidWorks en otro equipo.
- [ ] Documentar calibración y resultados de ensayos de laboratorio.
- [ ] Evaluar fuerza, recorrido, repetibilidad y efectividad del mecanismo de cierre.
- [ ] Documentar lista de materiales, fotografías y parámetros de fabricación.
- [ ] Evaluar riesgos y limitaciones del sistema; no destinado a uso clínico.

## Autoría y licencia

Proyecto académico. Autoría y condiciones de licencia pendientes de especificar por el titular del proyecto. Las bibliotecas y modelos de terceros pueden estar sujetos a sus propias licencias; comprobar permisos antes de hacer público el repositorio.
