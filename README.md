# 🌊 Sistema de Monitoreo de Calidad del Agua con ESP32

Este proyecto consiste en un sistema embebido de monitoreo de la calidad del agua basado en el microcontrolador **ESP32 DevKit v4**. Permite la adquisición de datos de sensores críticos en tiempo real, su visualización mediante comunicación serial y el almacenamiento local en una tarjeta MicroSD en formato CSV, todo sincronizado temporalmente gracias a un módulo de reloj en tiempo real (RTC).

El sistema está diseñado tanto para su implementación física como para su simulación interactiva a través de **Wokwi** en Visual Studio Code.

---

## 🚀 Características Principales

*   **Adquisición Multivariable**:
    *   Medición real de temperatura del agua mediante el sensor **DS18B20** (interfaz de 1 hilo - OneWire).
    *   Simulación de tres parámetros de calidad mediante potenciómetros:
        *   **pH** (Escala simulada de 0 a 14 pH).
        *   **Oxígeno Disuelto** (Escala simulada de 0 a 20 mg/L).
        *   **Nitratos** (Escala simulada de 0 a 100 mg/L).
*   **Almacenamiento Local (Data Logging)**: Registro automático en una tarjeta **MicroSD** en un archivo llamado `mediciones.csv`.
*   **Sincronización Temporal (RTC)**: Estampa de tiempo exacta (año-mes-día hora:minutos:segundos) para cada medición utilizando el chip **DS1307** por comunicación I2C.
*   **Control de Operación**: Interruptor físico (slide switch) para activar o desactivar la adquisición y el registro de datos sin necesidad de desenergizar el dispositivo.
*   **Frecuencia de Muestreo**: Lectura y registro cada **2 segundos** mientras el sistema esté activo.

---

## 🛠️ Especificación de Hardware y Conexiones

A continuación se detallan las conexiones eléctricas definidas en el archivo [main.cpp](src/main.cpp) y representadas en la simulación:

| Componente / Módulo | Pin del Componente | Pin ESP32 (GPIO) | Tipo de Señal / Protocolo | Notas |
| :--- | :--- | :--- | :--- | :--- |
| **Sensor de Temperatura** | DQ (Datos) | **GPIO 4** | OneWire / Digital | Requiere resistencia pull-up de 4.7kΩ a 3.3V |
| **Potenciómetro pH** | SIG (Señal) | **GPIO 34** | Analógica (ADC1_CH6) | Rango de 12 bits (0 - 4095) |
| **Potenciómetro Oxígeno** | SIG (Señal) | **GPIO 35** | Analógica (ADC1_CH7) | Rango de 12 bits (0 - 4095) |
| **Potenciómetro Nitratos**| SIG (Señal) | **GPIO 32** | Analógica (ADC1_CH4) | Rango de 12 bits (0 - 4095) |
| **Interruptor (Switch)** | Terminal Central | **GPIO 26** | Digital Input | Determina si el sistema mide (HIGH) o no (LOW) |
| **Reloj RTC DS1307** | SDA | **GPIO 21** | I2C (Serial Data) | Dirección I2C estándar |
| | SCL | **GPIO 22** | I2C (Serial Clock) | |
| **Módulo MicroSD** | SCK | **GPIO 18** | SPI (Clock) | Comunicación SPI estándar |
| | MISO (DO) | **GPIO 19** | SPI (Master In Slave Out) | |
| | MOSI (DI) | **GPIO 23** | SPI (Master Out Slave In) | |
| | CS (Chip Select) | **GPIO 5** | SPI (SS / CS) | Selección del dispositivo SPI |

---

## 📁 Estructura del Proyecto

```text
monitoreo_agua/
├── .pio/                 # Archivos temporales de compilación de PlatformIO
├── .vscode/              # Configuración de workspace de VS Code
├── img/                  # Capturas de pantalla e imágenes de diseño
│   ├── Arranque.png
│   ├── Diseño.png
│   ├── Recepcion_Datos_1.png
│   └── Recepcion_Datos_2.png
├── include/              # Cabeceras del proyecto
├── lib/                  # Librerías locales específicas
├── src/
│   └── main.cpp          # Código fuente principal en C++ (Arduino Framework)
├── test/                 # Códigos de prueba unitaria
├── diagram.json          # Diagrama de conexiones para la simulación en Wokwi
├── platformio.ini        # Configuración de compilación y dependencias de PlatformIO
├── wokwi.toml            # Configuración de ejecución del simulador Wokwi
└── README.md             # Este archivo
```

---

## ⚡ Guía de Configuración e Instalación

### Requisitos Previos
1. **Visual Studio Code** instalado.
2. Extensión **PlatformIO IDE** instalada en VS Code.
3. Extensión **Wokwi Simulator** instalada en VS Code (si deseas ejecutar la simulación).

### Compilación y Carga en Hardware Físico
1. Abre la carpeta `monitoreo_agua` en Visual Studio Code.
2. PlatformIO detectará el archivo [platformio.ini](platformio.ini) e instalará automáticamente las dependencias necesarias:
    *   `paulstoffregen/OneWire`
    *   `milesburton/DallasTemperature`
    *   `adafruit/RTClib`
3. Conecta tu ESP32 mediante puerto USB.
4. Presiona el botón **Build** (ícono de check ✔️ en la barra inferior) para compilar.
5. Presiona el botón **Upload** (ícono de flecha derecha ➡️) para subir el firmware a la placa.
6. Abre el monitor serie con velocidad configurada en `115200` baudios.

### Ejecución de la Simulación en Wokwi
1. Con la extensión Wokwi instalada en VS Code y habiendo compilado el firmware previamente:
2. Abre el archivo [diagram.json](diagram.json).
3. Presiona la tecla `F1` (o `Ctrl+Shift+P`) y selecciona `Wokwi: Start Simulator`.
4. El simulador abrirá una pestaña mostrando las conexiones del circuito y se iniciará la ejecución mostrando el registro serial en tiempo real.

---

## 📊 Formato de Datos en la Tarjeta SD

El sistema registra los datos en el archivo `/mediciones.csv` en la raíz de la tarjeta MicroSD.
El archivo se crea automáticamente con la siguiente estructura de cabecera en el primer arranque:

```csv
fecha_hora,temperatura_c,ph,oxigeno_mg_l,nitrato_mg_l
```

### Ejemplo de registros guardados:
```csv
2026-07-15 16:30:00,24.50,7.20,8.50,15.30
2026-07-15 16:30:02,24.55,7.18,8.48,15.28
2026-07-15 16:30:04,24.52,7.21,8.52,15.35
```

---

## 🖼️ Capturas y Evidencia de Funcionamiento

### 1. Diseño del Circuito en Simulación
A continuación se observa el circuito simulado en Wokwi, conectando el ESP32, los tres potenciómetros, el interruptor, el RTC, la tarjeta MicroSD y el sensor de temperatura:

![Diseño del Circuito](img/Diseño.png)

### 2. Arranque del Sistema
Mensajes iniciales de depuración serial tras iniciar el microcontrolador (inicialización de periféricos y comprobación de tarjeta MicroSD y RTC):

![Arranque del Sistema](img/Arranque.png)

### 3. Recepción y Visualización de Mediciones
Imágenes de la terminal serial mostrando las mediciones en tiempo real a intervalos de 2 segundos, y guardando cada medición de manera exitosa en la microSD:

![Recepción de Datos 1](img/Recepcion_Datos_1.png)

![Recepción de Datos 2](img/Recepcion_Datos_2.png)
