#include <Arduino.h>
#include <OneWire.h>
#include <DallasTemperature.h>
#include <Wire.h>
#include <RTClib.h>
#include <Adafruit_GFX.h>
#include <Adafruit_SSD1306.h>
#include <SPI.h>
#include <SD.h>
#include <WiFi.h>
#include <WebServer.h>
#include <HTTPClient.h>
#include <time.h>

// =====================================================
// CONFIGURACIÓN GENERAL
// =====================================================

// true: registra cada 5 segundos para probar rápidamente en Wokwi.
// false: registra cada 5 minutos, más cercano al trabajo de campo.
constexpr bool MODO_DEMO = true;

constexpr uint32_t INTERVALO_DEMO_MS = 5000UL;
constexpr uint32_t INTERVALO_CAMPO_MS = 5UL * 60UL * 1000UL;
constexpr uint32_t INTERVALO_MUESTREO_MS =
    MODO_DEMO ? INTERVALO_DEMO_MS : INTERVALO_CAMPO_MS;

constexpr uint32_t INTERVALO_REINTENTO_WIFI_MS = 30000UL;
constexpr uint32_t INTERVALO_REINTENTO_SD_MS = 60000UL;

// Red virtual oficial de Wokwi.
const char *WIFI_SSID = "Wokwi-GUEST";
const char *WIFI_PASSWORD = "";
constexpr int WIFI_CHANNEL = 6;

// Active esta opción cuando tenga una API receptora.
constexpr bool HABILITAR_ENVIO_HTTP = false;

// Ejemplo para un servidor ejecutado en la computadora con el Gateway privado:
// http://host.wokwi.internal:8000/api/mediciones
const char *API_URL = "http://host.wokwi.internal:8000/api/mediciones";
const char *API_TOKEN = "";

// Zona horaria de Perú: UTC-5.
constexpr long DESFASE_UTC_SEGUNDOS = -5L * 3600L;
constexpr int DESFASE_HORARIO_VERANO_SEGUNDOS = 0;

// =====================================================
// ASIGNACIÓN DE PINES
// =====================================================

constexpr uint8_t PIN_DS18B20 = 4;

constexpr uint8_t PIN_PH = 34;
constexpr uint8_t PIN_OXIGENO = 35;
constexpr uint8_t PIN_NITRATO = 32;

constexpr uint8_t PIN_SWITCH = 26;

constexpr uint8_t PIN_SDA = 21;
constexpr uint8_t PIN_SCL = 22;

constexpr uint8_t PIN_SD_SCK = 18;
constexpr uint8_t PIN_SD_MISO = 19;
constexpr uint8_t PIN_SD_MOSI = 23;
constexpr uint8_t PIN_SD_CS = 5;

// =====================================================
// PANTALLA OLED
// =====================================================

constexpr uint8_t ANCHO_OLED = 128;
constexpr uint8_t ALTO_OLED = 64;
constexpr int8_t PIN_RESET_OLED = -1;
constexpr uint8_t DIRECCION_OLED = 0x3C;

Adafruit_SSD1306 oled(
    ANCHO_OLED,
    ALTO_OLED,
    &Wire,
    PIN_RESET_OLED
);

// =====================================================
// SENSORES, RTC, RED Y ESTADO
// =====================================================

OneWire oneWire(PIN_DS18B20);
DallasTemperature sensorTemperatura(&oneWire);
RTC_DS1307 rtc;
WebServer servidorWeb(80);

bool rtcDisponible = false;
bool sdDisponible = false;
bool oledDisponible = false;
bool ultimaMedicionDisponible = false;
bool sistemaActivoAnterior = false;

uint32_t ultimoMuestreoMs = 0;
uint32_t ultimoIntentoWiFiMs = 0;
uint32_t ultimoIntentoSDMs = 0;
bool servidorWebIniciado = false;
// =====================================================
// RANGOS OPERATIVOS DEL PROYECTO
// =====================================================

constexpr float TEMP_MIN_C = 25.0f;
constexpr float TEMP_MAX_C = 30.0f;

constexpr float PH_MIN = 6.5f;
constexpr float PH_MAX = 8.5f;

constexpr float OXIGENO_MIN_MG_L = 5.0f;

// En el informe se usa 1000 mg/L como umbral operativo de referencia.
// Se incorpora una advertencia preventiva desde 800 mg/L.
constexpr float NITRATO_ADVERTENCIA_MG_L = 800.0f;
constexpr float NITRATO_CRITICO_MG_L = 1000.0f;

// Escalas de los potenciómetros que emulan las sondas.
// En hardware real deben reemplazarse por lecturas Modbus RTU y
// las ecuaciones de calibración del fabricante.
constexpr float PH_ESCALA_MIN = 0.0f;
constexpr float PH_ESCALA_MAX = 14.0f;

constexpr float OXIGENO_ESCALA_MIN = 0.0f;
constexpr float OXIGENO_ESCALA_MAX = 20.0f;

constexpr float NITRATO_ESCALA_MIN = 0.0f;
constexpr float NITRATO_ESCALA_MAX = 1200.0f;

// =====================================================
// ESTRUCTURA DE DATOS
// =====================================================

struct Medicion {
  String fechaHora;

  float temperaturaC = NAN;
  float ph = NAN;
  float oxigenoMgL = NAN;
  float nitratoMgL = NAN;

  int adcPH = 0;
  int adcOxigeno = 0;
  int adcNitrato = 0;

  bool temperaturaValida = false;

  String estado = "SIN_DATOS";
  String detalleAlerta = "Sin mediciones";

  int wifiRssi = 0;
};

Medicion ultimaMedicion;

// =====================================================
// UTILIDADES
// =====================================================

String escaparJSON(const String &texto) {
  String resultado;
  resultado.reserve(texto.length() + 8);

  for (size_t i = 0; i < texto.length(); i++) {
    const char c = texto.charAt(i);

    switch (c) {
      case '"':
        resultado += "\\\"";
        break;
      case '\\':
        resultado += "\\\\";
        break;
      case '\n':
        resultado += "\\n";
        break;
      case '\r':
        resultado += "\\r";
        break;
      case '\t':
        resultado += "\\t";
        break;
      default:
        resultado += c;
        break;
    }
  }

  return resultado;
}

String floatAJSON(
    float valor,
    bool valido,
    uint8_t decimales = 2
) {
  if (!valido || isnan(valor) || isinf(valor)) {
    return "null";
  }

  // Limita la cantidad de decimales para evitar desbordamientos
  decimales = constrain(decimales, 0, 6);

  char buffer[32];

  snprintf(
      buffer,
      sizeof(buffer),
      "%.*f",
      static_cast<int>(decimales),
      static_cast<double>(valor)
  );

  return String(buffer);
}

float mapearADC(
    int lectura,
    float minimo,
    float maximo
) {
  const float proporcion =
      constrain(lectura, 0, 4095) / 4095.0f;

  return minimo + proporcion * (maximo - minimo);
}

int leerADCPromediado(
    uint8_t pin,
    uint8_t muestras = 20
) {
  uint32_t acumulado = 0;

  for (uint8_t i = 0; i < muestras; i++) {
    acumulado += analogRead(pin);
    delayMicroseconds(250);
  }

  return static_cast<int>(acumulado / muestras);
}

String obtenerFechaHora() {
  if (!rtcDisponible) {
    return "RTC-no-disponible";
  }

  const DateTime ahora = rtc.now();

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

String crearJSON(const Medicion &m) {
  String json;
  json.reserve(420);

  json += "{";
  json += "\"fecha_hora\":\"";
  json += escaparJSON(m.fechaHora);
  json += "\",";

  json += "\"temperatura_c\":";
  json += floatAJSON(
      m.temperaturaC,
      m.temperaturaValida
  );
  json += ",";

  json += "\"ph\":";
  json += floatAJSON(m.ph, true);
  json += ",";

  json += "\"oxigeno_mg_l\":";
  json += floatAJSON(m.oxigenoMgL, true);
  json += ",";

  json += "\"nitrato_mg_l\":";
  json += floatAJSON(m.nitratoMgL, true);
  json += ",";

  json += "\"estado\":\"";
  json += escaparJSON(m.estado);
  json += "\",";

  json += "\"detalle\":\"";
  json += escaparJSON(m.detalleAlerta);
  json += "\",";

  json += "\"wifi_conectado\":";
  json +=
      WiFi.status() == WL_CONNECTED
          ? "true"
          : "false";
  json += ",";

  json += "\"wifi_rssi_dbm\":";
  json += String(m.wifiRssi);
  json += ",";

  json += "\"rtc_disponible\":";
  json += rtcDisponible ? "true" : "false";
  json += ",";

  json += "\"sd_disponible\":";
  json += sdDisponible ? "true" : "false";
  json += ",";

  json += "\"modo_demo\":";
  json += MODO_DEMO ? "true" : "false";

  json += "}";

  return json;
}

// =====================================================
// EVALUACIÓN DE RANGOS
// =====================================================

void evaluarEstado(Medicion &m) {
  bool advertencia = false;
  bool critico = false;

  String detalle;

  if (!m.temperaturaValida) {
    critico = true;
    detalle += "Sensor de temperatura desconectado; ";
  } else if (
      m.temperaturaC < TEMP_MIN_C ||
      m.temperaturaC > TEMP_MAX_C
  ) {
    advertencia = true;
    detalle += "Temperatura fuera de 25-30 C; ";
  }

  if (m.ph < PH_MIN || m.ph > PH_MAX) {
    advertencia = true;
    detalle += "pH fuera de 6.5-8.5; ";
  }

  if (m.oxigenoMgL < OXIGENO_MIN_MG_L) {
    advertencia = true;
    detalle += "Oxigeno menor de 5 mg/L; ";

    if (m.oxigenoMgL < 3.0f) {
      critico = true;
    }
  }

  if (m.nitratoMgL >= NITRATO_CRITICO_MG_L) {
    critico = true;
    detalle += "Nitrato igual o mayor de 1000 mg/L; ";
  } else if (
      m.nitratoMgL >= NITRATO_ADVERTENCIA_MG_L
  ) {
    advertencia = true;
    detalle += "Nitrato en nivel preventivo; ";
  }

  if (critico) {
    m.estado = "CRITICO";
  } else if (advertencia) {
    m.estado = "ADVERTENCIA";
  } else {
    m.estado = "NORMAL";
    detalle = "Parametros dentro de rangos operativos";
  }

  m.detalleAlerta = detalle;
}

// =====================================================
// OLED
// =====================================================

void mostrarMensajeOLED(
    const String &linea1,
    const String &linea2 = "",
    const String &linea3 = ""
) {
  if (!oledDisponible) {
    return;
  }

  oled.clearDisplay();
  oled.setTextColor(SSD1306_WHITE);
  oled.setTextSize(1);
  oled.setCursor(0, 0);

  oled.println(linea1);
  oled.println();
  oled.println(linea2);
  oled.println(linea3);
  oled.display();
}

void actualizarOLED(const Medicion &m) {
  if (!oledDisponible) {
    return;
  }

  oled.clearDisplay();
  oled.setTextColor(SSD1306_WHITE);
  oled.setTextSize(1);
  oled.setCursor(0, 0);

  oled.println("BIOFLOC - ESTACION IoT");

  oled.print("T:");
  if (m.temperaturaValida) {
    oled.print(m.temperaturaC, 1);
    oled.print("C");
  } else {
    oled.print("ERR");
  }

  oled.print(" pH:");
  oled.println(m.ph, 1);

  oled.print("OD:");
  oled.print(m.oxigenoMgL, 1);
  oled.println(" mg/L");

  oled.print("NO3:");
  oled.print(m.nitratoMgL, 0);
  oled.println(" mg/L");

  oled.print("EST:");
  oled.println(m.estado);

  oled.print("WiFi:");
  oled.print(
      WiFi.status() == WL_CONNECTED
          ? "OK "
          : "NO "
  );

  oled.print("SD:");
  oled.println(sdDisponible ? "OK" : "NO");

  oled.print("RTC:");
  oled.print(rtcDisponible ? "OK" : "NO");

  if (WiFi.status() == WL_CONNECTED) {
    oled.print(" ");
    oled.print(WiFi.RSSI());
    oled.print("dBm");
  }

  oled.display();
}

// =====================================================
// MICROSD
// =====================================================

bool inicializarSD() {
  SPI.begin(
      PIN_SD_SCK,
      PIN_SD_MISO,
      PIN_SD_MOSI,
      PIN_SD_CS
  );

  if (!SD.begin(PIN_SD_CS, SPI)) {
    sdDisponible = false;
    Serial.println(
        "[SD] Error de inicializacion"
    );
    return false;
  }

  sdDisponible = true;
  Serial.println(
      "[SD] Inicializada correctamente"
  );

  if (!SD.exists("/mediciones.csv")) {
    File archivo =
        SD.open("/mediciones.csv", FILE_WRITE);

    if (!archivo) {
      Serial.println(
          "[SD] No se pudo crear mediciones.csv"
      );
      sdDisponible = false;
      return false;
    }

    archivo.println(
        "fecha_hora,"
        "temperatura_c,"
        "ph,"
        "oxigeno_mg_l,"
        "nitrato_mg_l,"
        "estado,"
        "detalle,"
        "adc_ph,"
        "adc_oxigeno,"
        "adc_nitrato,"
        "wifi_rssi_dbm"
    );

    archivo.close();

    Serial.println(
        "[SD] Archivo mediciones.csv creado"
    );
  }

  return true;
}

void guardarMedicionCSV(const Medicion &m) {
  if (!sdDisponible) {
    return;
  }

  File archivo =
      SD.open("/mediciones.csv", FILE_APPEND);

  if (!archivo) {
    Serial.println(
        "[SD] No se pudo abrir mediciones.csv"
    );
    sdDisponible = false;
    return;
  }

  archivo.print(m.fechaHora);
  archivo.print(",");

  if (m.temperaturaValida) {
    archivo.print(m.temperaturaC, 2);
  } else {
    archivo.print("NA");
  }

  archivo.print(",");
  archivo.print(m.ph, 2);
  archivo.print(",");
  archivo.print(m.oxigenoMgL, 2);
  archivo.print(",");
  archivo.print(m.nitratoMgL, 2);
  archivo.print(",");
  archivo.print(m.estado);
  archivo.print(",\"");

  String detalleCSV = m.detalleAlerta;
  detalleCSV.replace("\"", "\"\"");
  archivo.print(detalleCSV);

  archivo.print("\",");
  archivo.print(m.adcPH);
  archivo.print(",");
  archivo.print(m.adcOxigeno);
  archivo.print(",");
  archivo.print(m.adcNitrato);
  archivo.print(",");
  archivo.println(m.wifiRssi);

  archivo.close();

  Serial.println(
      "[SD] Medicion guardada"
  );
}

// =====================================================
// WIFI, NTP Y TRANSMISIÓN
// =====================================================

void conectarWiFi() {
  if (WiFi.status() == WL_CONNECTED) {
    return;
  }

  Serial.print("[WiFi] Conectando a ");
  Serial.println(WIFI_SSID);

  WiFi.mode(WIFI_STA);
  WiFi.begin(
      WIFI_SSID,
      WIFI_PASSWORD,
      WIFI_CHANNEL
  );

  const uint32_t inicio = millis();

  while (
      WiFi.status() != WL_CONNECTED &&
      millis() - inicio < 10000UL
  ) {
    delay(250);
    Serial.print(".");
  }

  Serial.println();

  if (WiFi.status() == WL_CONNECTED) {
    Serial.println("[WiFi] Conectado");
    Serial.print("[WiFi] IP: ");
    Serial.println(WiFi.localIP());
    Serial.print("[WiFi] RSSI: ");
    Serial.print(WiFi.RSSI());
    Serial.println(" dBm");
  } else {
    Serial.println(
        "[WiFi] No se pudo conectar"
    );
  }
}

void sincronizarRTCConNTP() {
  if (
      !rtcDisponible ||
      WiFi.status() != WL_CONNECTED
  ) {
    return;
  }

  Serial.println(
      "[NTP] Sincronizando fecha y hora"
  );

  configTime(
      DESFASE_UTC_SEGUNDOS,
      DESFASE_HORARIO_VERANO_SEGUNDOS,
      "pool.ntp.org",
      "time.nist.gov"
  );

  struct tm informacionTiempo;

  if (
      getLocalTime(
          &informacionTiempo,
          5000
      )
  ) {
    rtc.adjust(
        DateTime(
            informacionTiempo.tm_year + 1900,
            informacionTiempo.tm_mon + 1,
            informacionTiempo.tm_mday,
            informacionTiempo.tm_hour,
            informacionTiempo.tm_min,
            informacionTiempo.tm_sec
        )
    );

    Serial.println(
        "[NTP] RTC actualizado"
    );
  } else {
    Serial.println(
        "[NTP] No se obtuvo la hora"
    );
  }
}

bool enviarMedicionHTTP(const Medicion &m) {
  if (!HABILITAR_ENVIO_HTTP) {
    return false;
  }

  if (WiFi.status() != WL_CONNECTED) {
    Serial.println(
        "[HTTP] Sin conexion WiFi"
    );
    return false;
  }

  WiFiClient cliente;
  HTTPClient http;

  if (!http.begin(cliente, API_URL)) {
    Serial.println(
        "[HTTP] No se pudo abrir la URL"
    );
    return false;
  }

  http.setTimeout(5000);
  http.addHeader(
      "Content-Type",
      "application/json"
  );

  if (strlen(API_TOKEN) > 0) {
    http.addHeader(
        "Authorization",
        String("Bearer ") + API_TOKEN
    );
  }

  const String cuerpo = crearJSON(m);
  const int codigo = http.POST(cuerpo);

  Serial.print("[HTTP] Codigo: ");
  Serial.println(codigo);

  if (codigo > 0) {
    const String respuesta =
        http.getString();

    if (respuesta.length() > 0) {
      Serial.print("[HTTP] Respuesta: ");
      Serial.println(respuesta);
    }
  }

  http.end();

  return codigo >= 200 && codigo < 300;
}

// =====================================================
// SERVIDOR WEB LOCAL
// =====================================================

const char PAGINA_WEB[] PROGMEM = R"HTML(
<!DOCTYPE html>
<html lang="es">
<head>
  <meta charset="UTF-8">
  <meta
    name="viewport"
    content="width=device-width, initial-scale=1"
  >
  <title>Monitoreo Biofloc IoT</title>
  <style>
    body {
      font-family: Arial, sans-serif;
      margin: 0;
      background: #f3f6f7;
      color: #15333b;
    }

    header {
      background: #075e54;
      color: white;
      padding: 20px;
      text-align: center;
    }

    main {
      max-width: 920px;
      margin: 24px auto;
      padding: 0 16px;
    }

    .estado {
      padding: 14px;
      border-radius: 10px;
      margin-bottom: 18px;
      font-weight: bold;
      background: white;
    }

    .normal {
      border-left: 8px solid #2e7d32;
    }

    .advertencia {
      border-left: 8px solid #ed8b00;
    }

    .critico {
      border-left: 8px solid #c62828;
    }

    .sin_datos {
      border-left: 8px solid #607d8b;
    }

    .grid {
      display: grid;
      grid-template-columns:
        repeat(auto-fit, minmax(190px, 1fr));
      gap: 16px;
    }

    .card {
      background: white;
      border-radius: 12px;
      padding: 18px;
      box-shadow:
        0 2px 10px rgba(0, 0, 0, 0.08);
    }

    .valor {
      font-size: 30px;
      font-weight: bold;
      margin-top: 8px;
    }

    .pie {
      margin-top: 20px;
      background: white;
      border-radius: 12px;
      padding: 16px;
    }
  </style>
</head>
<body>
  <header>
    <h1>Estación IoT Biofloc</h1>
    <p>Monitoreo de calidad del agua</p>
  </header>

  <main>
    <div id="estado" class="estado sin_datos">
      Esperando mediciones...
    </div>

    <section class="grid">
      <article class="card">
        <div>Temperatura</div>
        <div id="temperatura" class="valor">--</div>
      </article>

      <article class="card">
        <div>pH</div>
        <div id="ph" class="valor">--</div>
      </article>

      <article class="card">
        <div>Oxígeno disuelto</div>
        <div id="oxigeno" class="valor">--</div>
      </article>

      <article class="card">
        <div>Ion nitrato</div>
        <div id="nitrato" class="valor">--</div>
      </article>
    </section>

    <div class="pie">
      <div>
        <strong>Fecha y hora:</strong>
        <span id="fecha">--</span>
      </div>

      <div>
        <strong>Detalle:</strong>
        <span id="detalle">--</span>
      </div>

      <div>
        <strong>Wi-Fi:</strong>
        <span id="wifi">--</span>
      </div>

      <div>
        <strong>microSD:</strong>
        <span id="sd">--</span>
      </div>
    </div>
  </main>

  <script>
    function formato(valor, decimales, unidad) {
      if (valor === null || valor === undefined) {
        return "No disponible";
      }

      return Number(valor).toFixed(decimales) + unidad;
    }

    async function actualizar() {
      try {
        const respuesta =
          await fetch("/api/ultima", {
            cache: "no-store"
          });

        if (!respuesta.ok) {
          throw new Error("HTTP " + respuesta.status);
        }

        const datos = await respuesta.json();

        document.getElementById("temperatura")
          .textContent =
          formato(datos.temperatura_c, 1, " °C");

        document.getElementById("ph")
          .textContent =
          formato(datos.ph, 2, "");

        document.getElementById("oxigeno")
          .textContent =
          formato(datos.oxigeno_mg_l, 2, " mg/L");

        document.getElementById("nitrato")
          .textContent =
          formato(datos.nitrato_mg_l, 1, " mg/L");

        document.getElementById("fecha")
          .textContent =
          datos.fecha_hora || "--";

        document.getElementById("detalle")
          .textContent =
          datos.detalle || "--";

        document.getElementById("wifi")
          .textContent =
          datos.wifi_conectado
            ? "Conectado (" +
              datos.wifi_rssi_dbm +
              " dBm)"
            : "Desconectado";

        document.getElementById("sd")
          .textContent =
          datos.sd_disponible
            ? "Disponible"
            : "No disponible";

        const bloqueEstado =
          document.getElementById("estado");

        const estado =
          (datos.estado || "SIN_DATOS")
            .toLowerCase();

        bloqueEstado.className =
          "estado " + estado;

        bloqueEstado.textContent =
          "Estado: " +
          (datos.estado || "SIN DATOS");
      } catch (error) {
        document.getElementById("estado")
          .textContent =
          "No se pudo actualizar: " +
          error.message;
      }
    }

    actualizar();
    setInterval(actualizar, 2000);
  </script>
</body>
</html>
)HTML";

void configurarServidorWeb() {
  if (servidorWebIniciado) {
    return;
  }

  servidorWeb.on(
      "/",
      HTTP_GET,
      []() {
        servidorWeb.send_P(
            200,
            "text/html; charset=utf-8",
            PAGINA_WEB
        );
      }
  );

  servidorWeb.on(
      "/api/ultima",
      HTTP_GET,
      []() {
        if (!ultimaMedicionDisponible) {
          servidorWeb.send(
              200,
              "application/json",
              "{"
              "\"estado\":\"SIN_DATOS\","
              "\"detalle\":\"Esperando la primera medicion\","
              "\"temperatura_c\":null,"
              "\"ph\":null,"
              "\"oxigeno_mg_l\":null,"
              "\"nitrato_mg_l\":null,"
              "\"wifi_conectado\":true,"
              "\"wifi_rssi_dbm\":0,"
              "\"sd_disponible\":false"
              "}"
          );
          return;
        }

        servidorWeb.send(
            200,
            "application/json",
            crearJSON(ultimaMedicion)
        );
      }
  );

  servidorWeb.on(
      "/api/salud",
      HTTP_GET,
      []() {
        servidorWeb.send(
            200,
            "application/json",
            "{\"estado\":\"ok\"}"
        );
      }
  );

  servidorWeb.onNotFound(
      []() {
        servidorWeb.send(
            404,
            "application/json",
            "{\"error\":\"Ruta no encontrada\"}"
        );
      }
  );

  servidorWeb.begin();
  servidorWebIniciado = true;

  Serial.println(
      "[WEB] Servidor iniciado en puerto 80"
  );
}

// =====================================================
// ADQUISICIÓN
// =====================================================

Medicion leerSensores() {
  Medicion m;

  sensorTemperatura.requestTemperatures();

  m.temperaturaC =
      sensorTemperatura.getTempCByIndex(0);

  m.temperaturaValida =
      m.temperaturaC != DEVICE_DISCONNECTED_C &&
      m.temperaturaC >= -55.0f &&
      m.temperaturaC <= 125.0f;

  m.adcPH = leerADCPromediado(PIN_PH);
  m.adcOxigeno =
      leerADCPromediado(PIN_OXIGENO);
  m.adcNitrato =
      leerADCPromediado(PIN_NITRATO);

  m.ph = mapearADC(
      m.adcPH,
      PH_ESCALA_MIN,
      PH_ESCALA_MAX
  );

  m.oxigenoMgL = mapearADC(
      m.adcOxigeno,
      OXIGENO_ESCALA_MIN,
      OXIGENO_ESCALA_MAX
  );

  m.nitratoMgL = mapearADC(
      m.adcNitrato,
      NITRATO_ESCALA_MIN,
      NITRATO_ESCALA_MAX
  );

  m.fechaHora = obtenerFechaHora();

  m.wifiRssi =
      WiFi.status() == WL_CONNECTED
          ? WiFi.RSSI()
          : 0;

  evaluarEstado(m);

  return m;
}

void imprimirMedicion(const Medicion &m) {
  Serial.println(
      "----------------------------------------"
  );

  Serial.print("Fecha y hora: ");
  Serial.println(m.fechaHora);

  Serial.print("Temperatura: ");

  if (m.temperaturaValida) {
    Serial.print(m.temperaturaC, 2);
    Serial.println(" C");
  } else {
    Serial.println("sensor desconectado");
  }

  Serial.print("pH simulado: ");
  Serial.println(m.ph, 2);

  Serial.print("Oxigeno disuelto simulado: ");
  Serial.print(m.oxigenoMgL, 2);
  Serial.println(" mg/L");

  Serial.print("Nitrato simulado: ");
  Serial.print(m.nitratoMgL, 2);
  Serial.println(" mg/L");

  Serial.print("Estado: ");
  Serial.println(m.estado);

  Serial.print("Detalle: ");
  Serial.println(m.detalleAlerta);

  Serial.print("JSON: ");
  Serial.println(crearJSON(m));
}

void ejecutarCicloDeMedicion() {
  ultimaMedicion = leerSensores();
  ultimaMedicionDisponible = true;

  imprimirMedicion(ultimaMedicion);
  actualizarOLED(ultimaMedicion);
  guardarMedicionCSV(ultimaMedicion);
  enviarMedicionHTTP(ultimaMedicion);
}

// =====================================================
// CONFIGURACIÓN
// =====================================================

void setup() {
  Serial.begin(115200);
  delay(500);

  Serial.println();
  Serial.println(
      "========================================"
  );
  Serial.println(
      " ESTACION IoT DE CALIDAD DEL AGUA"
  );
  Serial.println(
      " CULTIVO INTENSIVO DE TILAPIA - BIOFLOC"
  );
  Serial.println(
      "========================================"
  );

  pinMode(PIN_SWITCH, INPUT_PULLDOWN);

  analogReadResolution(12);
  analogSetAttenuation(ADC_11db);

  Wire.begin(PIN_SDA, PIN_SCL);

  oledDisponible = oled.begin(
      SSD1306_SWITCHCAPVCC,
      DIRECCION_OLED
  );

  if (oledDisponible) {
    mostrarMensajeOLED(
        "BIOFLOC - ESTACION IoT",
        "Inicializando...",
        MODO_DEMO
            ? "Modo: DEMO"
            : "Modo: CAMPO"
    );
  } else {
    Serial.println(
        "[OLED] No detectada"
    );
  }

  sensorTemperatura.begin();

  Serial.print(
      "[DS18B20] Sensores encontrados: "
  );
  Serial.println(
      sensorTemperatura.getDeviceCount()
  );

  rtcDisponible = rtc.begin();

  if (rtcDisponible) {
    Serial.println("[RTC] DS1307 conectado");

    if (!rtc.isrunning()) {
      rtc.adjust(
          DateTime(
              F(__DATE__),
              F(__TIME__)
          )
      );

      Serial.println(
          "[RTC] Ajustado con fecha de compilacion"
      );
    }
  } else {
    Serial.println("[RTC] No detectado");
  }

  inicializarSD();

  conectarWiFi();

  if (WiFi.status() == WL_CONNECTED) {
    sincronizarRTCConNTP();
    configurarServidorWeb();

    Serial.println();
    Serial.println(
        "[WEB] En Wokwi con Gateway privado:"
    );
    Serial.println(
        "      http://localhost:9080/"
    );
  }

  mostrarMensajeOLED(
      "BIOFLOC - ESTACION IoT",
      "Mueva SW a 3V3",
      "para iniciar"
  );

  Serial.println();
  Serial.println(
      "Mueva el interruptor hacia 3V3 para medir."
  );
  Serial.println(
      "Ajuste los potenciometros para simular"
  );
  Serial.println(
      "pH, oxigeno disuelto y nitrato."
  );
  Serial.println();
}

// =====================================================
// BUCLE PRINCIPAL
// =====================================================

void loop() {
  const uint32_t ahoraMs = millis();

  if (
      WiFi.status() != WL_CONNECTED &&
      ahoraMs - ultimoIntentoWiFiMs >=
          INTERVALO_REINTENTO_WIFI_MS
  ) {
    ultimoIntentoWiFiMs = ahoraMs;
    conectarWiFi();
  }

  if (WiFi.status() == WL_CONNECTED) {
    if (!servidorWebIniciado) {
      sincronizarRTCConNTP();
      configurarServidorWeb();

      Serial.println(
          "[WEB] Acceso local:"
      );

      Serial.println(
          "      http://localhost:9080/"
      );
    }

    servidorWeb.handleClient();
  }

  if (
      !sdDisponible &&
      ahoraMs - ultimoIntentoSDMs >=
          INTERVALO_REINTENTO_SD_MS
  ) {
    ultimoIntentoSDMs = ahoraMs;
    inicializarSD();
  }

  const bool sistemaActivo =
      digitalRead(PIN_SWITCH) == HIGH;

  if (!sistemaActivo) {
    if (sistemaActivoAnterior) {
      Serial.println(
          "[SISTEMA] Desactivado por interruptor"
      );

      mostrarMensajeOLED(
          "BIOFLOC - ESTACION IoT",
          "Sistema en espera",
          "SW hacia 3V3"
      );
    }

    sistemaActivoAnterior = false;
    delay(20);
    return;
  }

  if (!sistemaActivoAnterior) {
    Serial.println(
        "[SISTEMA] Activado"
    );

    sistemaActivoAnterior = true;

    // Fuerza una medición inmediata.
    ultimoMuestreoMs =
        ahoraMs - INTERVALO_MUESTREO_MS;
  }

  if (
      ahoraMs - ultimoMuestreoMs >=
      INTERVALO_MUESTREO_MS
  ) {
    ultimoMuestreoMs = ahoraMs;
    ejecutarCicloDeMedicion();
  }

  delay(10);
}
