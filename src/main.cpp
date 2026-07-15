#include <Arduino.h>
#include <OneWire.h>
#include <DallasTemperature.h>
#include <Wire.h>
#include <RTClib.h>
#include <SPI.h>
#include <SD.h>

// =====================================================
// ASIGNACIÓN DE PINES
// =====================================================

// Temperatura DS18B20
constexpr uint8_t PIN_DS18B20 = 4;

// Entradas analógicas simuladas
constexpr uint8_t PIN_PH = 34;
constexpr uint8_t PIN_OXIGENO = 35;
constexpr uint8_t PIN_NITRATO = 32;

// Interruptor
constexpr uint8_t PIN_SWITCH = 26;

// RTC I2C
constexpr uint8_t PIN_SDA = 21;
constexpr uint8_t PIN_SCL = 22;

// MicroSD SPI
constexpr uint8_t PIN_SD_SCK = 18;
constexpr uint8_t PIN_SD_MISO = 19;
constexpr uint8_t PIN_SD_MOSI = 23;
constexpr uint8_t PIN_SD_CS = 5;

// =====================================================
// OBJETOS
// =====================================================

OneWire oneWire(PIN_DS18B20);
DallasTemperature sensorTemperatura(&oneWire);

RTC_DS1307 rtc;

// Indica si los módulos se iniciaron correctamente
bool rtcDisponible = false;
bool sdDisponible = false;

// Para evitar imprimir constantemente que está apagado
bool avisoApagadoMostrado = false;

// =====================================================
// FUNCIONES AUXILIARES
// =====================================================

float convertirPH(int lectura) {
  // Escala simulada: 0 a 4095 equivale a pH 0 a 14
  return lectura * 14.0f / 4095.0f;
}

float convertirOxigeno(int lectura) {
  // Escala simulada: 0 a 4095 equivale a 0 a 20 mg/L
  return lectura * 20.0f / 4095.0f;
}

float convertirNitrato(int lectura) {
  // Escala simulada: 0 a 4095 equivale a 0 a 100 mg/L
  return lectura * 100.0f / 4095.0f;
}

String obtenerFechaHora() {
  if (!rtcDisponible) {
    return "RTC-no-disponible";
  }

  DateTime ahora = rtc.now();

  char fechaHora[25];

  snprintf(
    fechaHora,
    sizeof(fechaHora),
    "%04d-%02d-%02d %02d:%02d:%02d",
    ahora.year(),
    ahora.month(),
    ahora.day(),
    ahora.hour(),
    ahora.minute(),
    ahora.second()
  );

  return String(fechaHora);
}

void crearArchivoCSV() {
  if (!sdDisponible) {
    return;
  }

  // Solo crea la cabecera si el archivo aún no existe
  if (!SD.exists("/mediciones.csv")) {
    File archivo = SD.open("/mediciones.csv", FILE_WRITE);

    if (!archivo) {
      Serial.println("Error: no se pudo crear mediciones.csv");
      return;
    }

    archivo.println(
      "fecha_hora,temperatura_c,ph,oxigeno_mg_l,nitrato_mg_l"
    );

    archivo.close();

    Serial.println("Archivo mediciones.csv creado");
  } else {
    Serial.println("El archivo mediciones.csv ya existe");
  }
}

void guardarMedicion(
  const String &fechaHora,
  float temperatura,
  float ph,
  float oxigeno,
  float nitrato
) {
  if (!sdDisponible) {
    return;
  }

  File archivo = SD.open("/mediciones.csv", FILE_APPEND);

  if (!archivo) {
    Serial.println("Error: no se pudo abrir mediciones.csv");
    return;
  }

  archivo.print(fechaHora);
  archivo.print(",");
  archivo.print(temperatura, 2);
  archivo.print(",");
  archivo.print(ph, 2);
  archivo.print(",");
  archivo.print(oxigeno, 2);
  archivo.print(",");
  archivo.println(nitrato, 2);

  archivo.close();

  Serial.println("Medición guardada en la microSD");
}

// =====================================================
// CONFIGURACIÓN
// =====================================================

void setup() {
  Serial.begin(115200);
  delay(500);

  Serial.println();
  Serial.println("========================================");
  Serial.println(" SISTEMA DE MONITOREO DE CALIDAD DEL AGUA");
  Serial.println("========================================");

  // Interruptor
  pinMode(PIN_SWITCH, INPUT);

  // ADC del ESP32
  analogReadResolution(12);

  // DS18B20
  sensorTemperatura.begin();

  Serial.print("Sensores DS18B20 encontrados: ");
  Serial.println(sensorTemperatura.getDeviceCount());

  // RTC DS1307
  Wire.begin(PIN_SDA, PIN_SCL);

  if (rtc.begin()) {
    rtcDisponible = true;
    Serial.println("RTC DS1307: conectado");

    if (!rtc.isrunning()) {
      Serial.println("RTC detenido: configurando fecha de compilación");

      rtc.adjust(
        DateTime(F(__DATE__), F(__TIME__))
      );
    }
  } else {
    Serial.println("RTC DS1307: no detectado");
  }

  // MicroSD
  SPI.begin(
    PIN_SD_SCK,
    PIN_SD_MISO,
    PIN_SD_MOSI,
    PIN_SD_CS
  );

  if (SD.begin(PIN_SD_CS, SPI)) {
    sdDisponible = true;
    Serial.println("MicroSD: inicializada correctamente");

    crearArchivoCSV();
  } else {
    Serial.println("MicroSD: error de inicialización");
  }

  Serial.println();
  Serial.println("Mueva el interruptor hacia 3V3 para medir.");
  Serial.println("Mueva los potenciómetros para cambiar los valores.");
  Serial.println();
}

// =====================================================
// BUCLE PRINCIPAL
// =====================================================

void loop() {
  const bool sistemaActivo =
      digitalRead(PIN_SWITCH) == HIGH;

  if (!sistemaActivo) {
    if (!avisoApagadoMostrado) {
      Serial.println("Sistema desactivado por el interruptor");
      avisoApagadoMostrado = true;
    }

    delay(300);
    return;
  }

  avisoApagadoMostrado = false;

  // Lectura del DS18B20
  sensorTemperatura.requestTemperatures();

  const float temperatura =
      sensorTemperatura.getTempCByIndex(0);

  // Lectura de los tres potenciómetros
  const int lecturaPH = analogRead(PIN_PH);
  const int lecturaOxigeno = analogRead(PIN_OXIGENO);
  const int lecturaNitrato = analogRead(PIN_NITRATO);

  // Conversión de valores
  const float ph = convertirPH(lecturaPH);
  const float oxigeno = convertirOxigeno(lecturaOxigeno);
  const float nitrato = convertirNitrato(lecturaNitrato);

  const String fechaHora = obtenerFechaHora();

  Serial.println("----------------------------------------");
  Serial.print("Fecha y hora: ");
  Serial.println(fechaHora);

  if (temperatura == DEVICE_DISCONNECTED_C) {
    Serial.println("Temperatura: sensor desconectado");
  } else {
    Serial.print("Temperatura: ");
    Serial.print(temperatura, 2);
    Serial.println(" °C");
  }

  Serial.print("pH simulado: ");
  Serial.println(ph, 2);

  Serial.print("Oxígeno disuelto simulado: ");
  Serial.print(oxigeno, 2);
  Serial.println(" mg/L");

  Serial.print("Nitrato simulado: ");
  Serial.print(nitrato, 2);
  Serial.println(" mg/L");

  if (temperatura != DEVICE_DISCONNECTED_C) {
    guardarMedicion(
      fechaHora,
      temperatura,
      ph,
      oxigeno,
      nitrato
    );
  }

  delay(2000);
}