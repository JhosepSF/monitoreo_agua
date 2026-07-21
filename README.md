# 🌊 Sistema IoT de Monitoreo de Calidad del Agua con ESP32

Este proyecto implementa un sistema embebido para el monitoreo de la calidad del agua en estanques de producción intensiva de tilapia con tecnología **Biofloc**, utilizando un microcontrolador **ESP32 DevKit C V4**.

El sistema permite adquirir, procesar, visualizar, almacenar y transmitir datos de parámetros críticos del agua. En la simulación desarrollada en **Wokwi**, la temperatura se mide mediante un sensor digital **DS18B20**, mientras que el pH, el oxígeno disuelto y el ion nitrato se representan mediante potenciómetros conectados a entradas analógicas.

Además, el prototipo incorpora una pantalla OLED, un reloj en tiempo real, almacenamiento en tarjeta MicroSD, conexión Wi-Fi, un servidor web local, generación de alertas operativas y envío HTTP opcional hacia una plataforma externa.

El proyecto puede ejecutarse tanto en simulación mediante **Wokwi para Visual Studio Code** como en una implementación física basada en ESP32.

---

## 🎯 Objetivo del proyecto

Desarrollar un prototipo IoT capaz de monitorear parámetros críticos de calidad del agua en sistemas intensivos de cultivo de tilapia con tecnología Biofloc, proporcionando información para la supervisión operativa, el análisis de tendencias y la detección preventiva de valores fuera de rango.

---

## 🚀 Características principales

### Adquisición multivariable

- Medición de temperatura mediante el sensor digital **DS18B20**, utilizando el protocolo OneWire.
- Simulación de tres parámetros mediante potenciómetros:
  - **pH:** escala simulada de 0 a 14.
  - **Oxígeno disuelto:** escala simulada de 0 a 20 mg/L.
  - **Ion nitrato:** escala simulada de 0 a 1200 mg/L.
- Promedio de múltiples lecturas ADC para reducir variaciones instantáneas.
- Conversión de valores ADC de 12 bits a unidades físicas simuladas.

### Visualización local

- Visualización de las mediciones en el monitor serial.
- Pantalla **OLED SSD1306 de 128 × 64 píxeles**.
- Presentación de:
  - Temperatura.
  - pH.
  - Oxígeno disuelto.
  - Nitrato.
  - Estado operativo.
  - Conexión Wi-Fi.
  - Estado de la MicroSD.
  - Estado del RTC.

### Registro temporal

- Uso de un módulo **RTC DS1307** conectado mediante I2C.
- Registro de fecha y hora en formato:

```text
YYYY-MM-DD HH:MM:SS
```

- Sincronización del RTC mediante servidores NTP cuando existe conexión Wi-Fi.
- Configuración horaria correspondiente a Perú, UTC-5.

### Almacenamiento local

- Registro automático de las mediciones en una tarjeta **MicroSD**.
- Creación automática del archivo:

```text
/mediciones.csv
```

- Almacenamiento de valores, estado operativo, detalle de alertas, lecturas ADC y potencia de señal Wi-Fi.

### Conectividad IoT

- Conexión automática a la red virtual:

```text
Wokwi-GUEST
```

- Servidor web local integrado en el ESP32.
- Consulta de la última medición mediante una API JSON.
- Envío HTTP opcional hacia una plataforma externa.
- Reconexión automática cuando se pierde la conexión Wi-Fi.

### Control de operación

- Interruptor físico para activar o desactivar la adquisición.
- El sistema permanece encendido y conectado aunque la medición esté en espera.
- La primera medición se ejecuta inmediatamente después de activar el interruptor.

### Modos de muestreo

El código incorpora dos modos de funcionamiento:

```cpp
constexpr bool MODO_DEMO = true;
```

- `true`: registra una medición cada 5 segundos.
- `false`: registra una medición cada 5 minutos.

El intervalo se controla mediante `millis()`, evitando pausas prolongadas que bloqueen el servidor web o la gestión de Wi-Fi.

---

## ⚠️ Alcance de la simulación

La simulación reproduce el funcionamiento lógico del sistema de adquisición, procesamiento, visualización, almacenamiento y transmisión de datos.

Sin embargo, los potenciómetros no sustituyen técnicamente a las sondas industriales reales. En el prototipo físico, los sensores de pH, oxígeno disuelto e ion nitrato deben conectarse mediante **RS485-Modbus RTU** y utilizar las ecuaciones de calibración indicadas por sus fabricantes.

Para implementar los sensores reales será necesario conocer:

- Marca y modelo de cada sonda.
- Dirección Modbus.
- Velocidad de transmisión.
- Paridad.
- Bits de parada.
- Registro Modbus de cada variable.
- Factor de escala.
- Procedimiento de calibración.
- Rango y precisión del sensor.

---

## 📏 Rangos operativos configurados

El firmware evalúa las mediciones utilizando los siguientes rangos de referencia:

| Parámetro | Rango o criterio |
| :--- | :--- |
| Temperatura | 25 a 30 °C |
| pH | 6.5 a 8.5 |
| Oxígeno disuelto | Igual o mayor a 5 mg/L |
| Nitrato preventivo | Igual o mayor a 800 mg/L |
| Nitrato crítico | Igual o mayor a 1000 mg/L |

El sistema asigna uno de los siguientes estados:

```text
NORMAL
ADVERTENCIA
CRITICO
```

Ejemplos de alertas generadas:

```text
Temperatura fuera de 25-30 C
pH fuera de 6.5-8.5
Oxigeno menor de 5 mg/L
Nitrato en nivel preventivo
Nitrato igual o mayor de 1000 mg/L
Sensor de temperatura desconectado
```

---

## 🛠️ Especificación de hardware y conexiones

Las conexiones eléctricas se encuentran definidas en `src/main.cpp` y representadas en `diagram.json`.

| Componente / módulo | Pin del componente | Pin ESP32 | Señal o protocolo | Notas |
| :--- | :--- | :--- | :--- | :--- |
| **DS18B20** | DQ | GPIO 4 | OneWire | Requiere resistencia pull-up de 4.7 kΩ a 3.3 V |
| **Potenciómetro de pH** | SIG | GPIO 34 | ADC1_CH6 | Simula pH de 0 a 14 |
| **Potenciómetro de oxígeno** | SIG | GPIO 35 | ADC1_CH7 | Simula 0 a 20 mg/L |
| **Potenciómetro de nitrato** | SIG | GPIO 32 | ADC1_CH4 | Simula 0 a 1200 mg/L |
| **Interruptor** | Terminal central | GPIO 26 | Entrada digital | Activa o detiene el muestreo |
| **RTC DS1307** | SDA | GPIO 21 | I2C | Comparte bus con la pantalla OLED |
| **RTC DS1307** | SCL | GPIO 22 | I2C | Comparte bus con la pantalla OLED |
| **OLED SSD1306** | SDA | GPIO 21 | I2C | Dirección 0x3C |
| **OLED SSD1306** | SCL | GPIO 22 | I2C | Resolución 128 × 64 |
| **MicroSD** | SCK | GPIO 18 | SPI | Reloj SPI |
| **MicroSD** | MISO / DO | GPIO 19 | SPI | Master In, Slave Out |
| **MicroSD** | MOSI / DI | GPIO 23 | SPI | Master Out, Slave In |
| **MicroSD** | CS | GPIO 5 | SPI | Selección del dispositivo |

### Alimentación utilizada en la simulación

| Componente | Alimentación |
| :--- | :--- |
| DS18B20 | 3.3 V |
| Potenciómetros | 3.3 V |
| RTC DS1307 | 5 V |
| OLED SSD1306 | 5 V |
| MicroSD | 5 V en la simulación de Wokwi |
| ESP32 | Alimentación virtual del simulador |

> En una implementación física deben verificarse los niveles lógicos y las especificaciones eléctricas de cada módulo antes de conectarlo al ESP32.

---

## 🧩 Componentes simulados

- ESP32 DevKit C V4.
- Sensor DS18B20.
- Resistencia de 4.7 kΩ.
- Tres potenciómetros.
- RTC DS1307.
- OLED SSD1306 de 128 × 64.
- Tarjeta MicroSD.
- Interruptor deslizante.
- Monitor serial.
- Red Wi-Fi virtual Wokwi-GUEST.

---

## 📁 Estructura del proyecto

```text
monitoreo_agua/
├── .pio/                         # Archivos generados por PlatformIO
├── .vscode/                      # Configuración de Visual Studio Code
├── img/                          # Capturas y evidencias del proyecto
│   ├── Arranque.png
│   ├── Diseño.png
│   ├── Recepcion_Datos_1.png
│   ├── Recepcion_Datos_2.png
│   └── get_data.PNG              # Captura de respuesta API en localhost
├── include/                      # Archivos de cabecera adicionales
├── lib/                          # Librerías locales
├── src/
│   └── main.cpp                  # Código fuente principal
├── test/                         # Pruebas del proyecto
├── diagram.json                  # Circuito de Wokwi
├── platformio.ini                # Configuración de PlatformIO
├── wokwi.toml                    # Configuración del simulador
└── README.md                     # Documentación
```

---

## 📚 Dependencias

El archivo `platformio.ini` incluye las siguientes librerías:

```ini
lib_deps =
  paulstoffregen/OneWire @ ^2.3.8
  milesburton/DallasTemperature @ ^3.11.0
  adafruit/RTClib @ ^2.1.4
  adafruit/Adafruit GFX Library @ ^1.11.11
  adafruit/Adafruit SSD1306 @ ^2.5.13
```

Las librerías `WiFi`, `WebServer`, `HTTPClient`, `SPI`, `SD`, `Wire` y `time` forman parte del framework Arduino para ESP32.

---

## ⚡ Guía de configuración e instalación

### Requisitos previos

1. Visual Studio Code.
2. Extensión PlatformIO IDE.
3. Extensión Wokwi Simulator.
4. Proyecto abierto como carpeta en Visual Studio Code.

### Compilación

1. Abra la carpeta `monitoreo_agua`.
2. Espere a que PlatformIO instale las dependencias.
3. Presione el botón **Build** de PlatformIO.
4. También puede compilar desde la terminal:

```bash
pio run
```

### Carga en hardware físico

1. Conecte el ESP32 mediante USB.
2. Seleccione el puerto serial correspondiente.
3. Presione **Upload** en PlatformIO.
4. Abra el monitor serial a 115200 baudios.

También puede ejecutar:

```bash
pio run --target upload
pio device monitor
```

### Ejecución en Wokwi

1. Compile previamente el firmware.
2. Abra `diagram.json`.
3. Presione `F1` o `Ctrl + Shift + P`.
4. Seleccione:

```text
Wokwi: Start Simulator
```

5. Mueva el interruptor hacia `3V3`.
6. Ajuste los tres potenciómetros.
7. Cambie la temperatura del DS18B20.
8. Observe la pantalla OLED y el monitor serial.

---

## 🌐 Servidor web local

El ESP32 incorpora un servidor web con las siguientes rutas:

| Ruta | Función |
| :--- | :--- |
| `/` | Tablero web de monitoreo |
| `/api/ultima` | Última medición en formato JSON |
| `/api/salud` | Verificación del estado del servicio |

Gracias a la redirección de puertos configurada en `wokwi.toml` (`[[net.forward]]` desde `localhost:9080` hacia el puerto `80` del ESP32), el tablero web y la API JSON pueden consultarse directamente desde el navegador en la red local (`localhost`) durante la simulación:

```text
http://localhost:9080/
```

La ruta para consultar la última medición en formato JSON es:

```text
http://localhost:9080/api/ultima
```

Ejemplo de respuesta JSON:

```json
{
  "fecha_hora": "2026-07-21 09:30:00",
  "temperatura_c": 27.0,
  "ph": 7.2,
  "oxigeno_mg_l": 6.5,
  "nitrato_mg_l": 400.0,
  "estado": "NORMAL",
  "detalle": "Parametros dentro de rangos operativos",
  "wifi_conectado": true,
  "wifi_rssi_dbm": -45,
  "rtc_disponible": true,
  "sd_disponible": true,
  "modo_demo": true
}
```

---

## ☁️ Envío HTTP a una plataforma externa

El código incluye la posibilidad de enviar las mediciones a una API mediante solicitudes HTTP POST.

La función está desactivada inicialmente:

```cpp
constexpr bool HABILITAR_ENVIO_HTTP = false;
```

Para activarla:

```cpp
constexpr bool HABILITAR_ENVIO_HTTP = true;
```

Luego configure la dirección de la API:

```cpp
const char *API_URL =
    "http://host.wokwi.internal:8000/api/mediciones";
```

Opcionalmente, puede utilizar un token:

```cpp
const char *API_TOKEN = "";
```

La plataforma receptora debe aceptar contenido:

```text
Content-Type: application/json
```

---

## 📊 Formato de datos en la tarjeta MicroSD

El sistema crea automáticamente el archivo:

```text
/mediciones.csv
```

La cabecera utilizada es:

```csv
fecha_hora,temperatura_c,ph,oxigeno_mg_l,nitrato_mg_l,estado,detalle,adc_ph,adc_oxigeno,adc_nitrato,wifi_rssi_dbm
```

### Ejemplo de registros

```csv
2026-07-21 09:30:00,27.00,7.20,6.50,400.00,NORMAL,"Parametros dentro de rangos operativos",2106,1330,1365,-45
2026-07-21 09:30:05,24.50,6.10,4.20,850.00,ADVERTENCIA,"Temperatura fuera de 25-30 C; pH fuera de 6.5-8.5; Oxigeno menor de 5 mg/L; Nitrato en nivel preventivo; ",1784,860,2901,-47
2026-07-21 09:30:10,NA,7.00,2.50,1050.00,CRITICO,"Sensor de temperatura desconectado; Oxigeno menor de 5 mg/L; Nitrato igual o mayor de 1000 mg/L; ",2048,512,3583,-46
```

Cuando el DS18B20 se encuentra desconectado, la temperatura se registra como:

```text
NA
```

Los demás parámetros continúan almacenándose.

---

## 🖥️ Información mostrada en la pantalla OLED

Ejemplo de visualización:

```text
BIOFLOC - ESTACION IoT
T:27.0C pH:7.2
OD:6.5 mg/L
NO3:400 mg/L
EST:NORMAL
WiFi:OK SD:OK
RTC:OK -45dBm
```

Durante el arranque o cuando el sistema está detenido, la OLED muestra mensajes de estado.

---

## 🔄 Flujo de funcionamiento

```text
DS18B20 ──────────────────────┐
Potenciómetro de pH ──────────┤
Potenciómetro de oxígeno ─────┤
Potenciómetro de nitrato ─────┤
                              ▼
                            ESP32
                              │
          ┌───────────────────┼────────────────────┐
          ▼                   ▼                    ▼
      RTC DS1307        OLED SSD1306           MicroSD
          │                   │                    │
          └───────────────┬───┴────────────────────┘
                          ▼
                 Evaluación de rangos
                          │
             ┌────────────┴─────────────┐
             ▼                          ▼
       Servidor web              Envío HTTP
       y API JSON                  opcional
```

---

## 🧪 Operación de la simulación

1. Inicie el simulador.
2. Mueva el interruptor hacia `3V3`.
3. Ajuste el sensor DS18B20.
4. Modifique el potenciómetro de pH.
5. Modifique el potenciómetro de oxígeno disuelto.
6. Modifique el potenciómetro de nitrato.
7. Observe:
   - Monitor serial.
   - Pantalla OLED.
   - Archivo CSV.
   - Estado NORMAL, ADVERTENCIA o CRITICO.
   - Tablero web, cuando el Gateway esté disponible.

---

## 🖼️ Capturas y evidencia de funcionamiento

### 1. Diseño del circuito en simulación

El circuito simulado integra el ESP32, los tres potenciómetros, el interruptor, el RTC, la pantalla OLED, la tarjeta MicroSD y el sensor de temperatura.

![Diseño del Circuito](img/Diseño.png)

### 2. Arranque del sistema

Mensajes iniciales de depuración serial durante la inicialización de periféricos, conexión Wi-Fi, comprobación de la MicroSD y detección del RTC.

![Arranque del Sistema](img/Arranque.png)

### 3. Recepción y visualización de mediciones

La terminal serial presenta los valores capturados, el estado de los parámetros, el resultado JSON y la confirmación del almacenamiento en la MicroSD.

![Recepción de Datos 1](img/Recepcion_Datos_1.png)

![Recepción de Datos 2](img/Recepcion_Datos_2.png)

### 4. Consulta de datos mediante el servidor web local (localhost)

Verificación del endpoint `http://localhost:9080/api/ultima` consultado directamente desde el navegador web local, aprovechando la redirección de puerto de Wokwi (`localhost:9080` -> `target:80`):

![Consulta de la API JSON en localhost](img/get_data.PNG)

---

## 🔧 Adaptación a sensores industriales RS485-Modbus RTU

Para acercar el software al prototipo físico, la función que debe modificarse es:

```cpp
Medicion leerSensores()
```

Las lecturas analógicas deberán reemplazarse por consultas Modbus a cada sonda.

La arquitectura física esperada sería:

```text
Sensor de pH ───────────┐
Sensor de oxígeno ──────┤
Sensor de nitrato ──────┤
Sensor de temperatura ──┤
                        ▼
                Bus RS485-Modbus RTU
                        │
                 Conversor TTL-RS485
                        │
                      ESP32
```

No deben definirse registros Modbus, direcciones o factores de escala sin disponer de las fichas técnicas de los sensores reales.

---

## ☀️ Subsistema energético del prototipo físico

La simulación no representa directamente el sistema de alimentación autónoma. En la implementación de campo se contempla:

- Panel solar fotovoltaico.
- Controlador de carga.
- Batería de almacenamiento.
- Regulación de voltaje.
- Gabinete de protección.
- Estructura flotante para las sondas.

Estos componentes corresponden a la infraestructura física y no alteran la lógica principal del firmware.

---

## ✅ Estado actual del proyecto

El proyecto permite:

- Leer cuatro parámetros.
- Mostrar valores en la OLED.
- Registrar fecha y hora.
- Almacenar datos en CSV.
- Evaluar rangos operativos.
- Generar alertas.
- Conectarse por Wi-Fi.
- Publicar una API JSON.
- Mostrar un tablero web.
- Enviar datos mediante HTTP.
- Recuperarse de fallos temporales de Wi-Fi o MicroSD.

La simulación es adecuada para demostrar el flujo de adquisición, procesamiento, almacenamiento y transmisión. La integración definitiva con sensores industriales requiere reemplazar los emuladores analógicos por sondas RS485-Modbus RTU calibradas.
