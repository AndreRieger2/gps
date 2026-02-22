#include <TinyGPS++.h>
#include <WiFi.h>
#include <HTTPClient.h>

// ================= GPS =================
#define RXD2 16
#define TXD2 17
#define GPS_BAUD 9600

TinyGPSPlus gps;
HardwareSerial gpsSerial(2);

// ================= WIFI =================
const char* ssid = "STUDIOS_AN EXTENSOR";
const char* password = "Nossolar2403";
const char* serverName = "http://10.0.0.35:5000/gps";

// 🔹 Protótipo da função
void enviarDados(float lat, float lon, float alt, float speed);

void setup() {

  Serial.begin(115200);
  gpsSerial.begin(GPS_BAUD, SERIAL_8N1, RXD2, TXD2);

  Serial.println("Iniciando WiFi...");
  WiFi.begin(ssid, password);

  while (WiFi.status() != WL_CONNECTED) {
    delay(1000);
    Serial.println("Conectando...");
  }

  Serial.println("WiFi conectado!");
}

void loop() {

  while (gpsSerial.available() > 0) {
    gps.encode(gpsSerial.read());
  }
  if (gps.location.isUpdated()) {

    Serial.println("Enviando dados...");

    enviarDados(
      gps.location.lat(),
      gps.location.lng(),
      gps.altitude.meters(),
      gps.speed.kmph()
    );
  }

  delay(5000); // envia a cada 1 segundo
}

// ================= FUNÇÃO FORA DO LOOP =================

void enviarDados(float lat, float lon, float alt, float speed) {

  if (WiFi.status() == WL_CONNECTED) {

    HTTPClient http;
    http.begin(serverName);
    http.addHeader("Content-Type", "application/json");

    String json = "{\"latitude\":" + String(lat,6) +
                  ",\"longitude\":" + String(lon,6) +
                  ",\"altitude\":" + String(alt) +
                  ",\"speed\":" + String(speed) + "}";

    int httpResponseCode = http.POST(json);

    Serial.print("Código HTTP: ");
    Serial.println(httpResponseCode);

    http.end();
  }
}
