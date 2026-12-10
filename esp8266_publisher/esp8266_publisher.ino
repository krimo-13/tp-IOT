/*
 * Publisher MQTT + affichage OLED 0,96" pour NodeMCU ESP8266 (HW-364B / ESP-12E / ESP-12F)
 * Reproduit le comportement de publisher.py :
 *   - Génère des valeurs aléatoires pour lab1, lab2, lab3
 *   - Capteurs : temperature (°C), humidite (%), pression (hPa), mouvement (0/1)
 *   - Publie toutes les 3 secondes sur tp-iot/<lab>/telemetry/<sensor> (retain = true)
 *   - Affiche le statut Wi-Fi / MQTT et les mesures en direct sur l'écran OLED 0,96" intégré
 *
 * Bibliothèques à installer dans Arduino IDE (Tools -> Manage Libraries...) :
 *   1. "PubSubClient" (by Nick O'Leary)
 *   2. "Adafruit SSD1306" (by Adafruit) -> cliquez sur "Install All" pour installer Adafruit GFX avec
 */

#include <ESP8266WiFi.h>
#include <PubSubClient.h>
#include <Wire.h>
#include <Adafruit_GFX.h>
#include <Adafruit_SSD1306.h>

// ===================== CONFIGURATION A MODIFIER =====================
const char* WIFI_SSID     = " Abdelkrim";               // Nom exact du partage de connexion (avec l'espace au début !)
const char* WIFI_PASSWORD = "15102003";                 // Mot de passe du partage de connexion

const char* MQTT_HOST     = "10.41.4.94";               // Adresse IPv4 du PC Mosquitto (ZBOOK) sur le Wi-Fi du téléphone
const uint16_t MQTT_PORT  = 1883;
// ====================================================================

const char* MQTT_CLIENT_ID = "tp-iot-esp8266-publisher";
const char* TOPIC_PREFIX   = "tp-iot";
const unsigned long PUBLISH_INTERVAL_MS = 3000;

const char* LABS[] = {"lab1", "lab2", "lab3"};
const size_t LAB_COUNT = sizeof(LABS) / sizeof(LABS[0]);

// Ecran OLED SSD1306 128x64 I2C (adresse 0x3C)
#define OLED_WIDTH  128
#define OLED_HEIGHT 64
#define OLED_ADDR   0x3C

Adafruit_SSD1306 display(OLED_WIDTH, OLED_HEIGHT, &Wire, -1);
bool oledReady = false;

WiFiClient wifiClient;
PubSubClient mqttClient(wifiClient);

unsigned long lastPublishMs = 0;
unsigned long sendCount = 0;

// Auto-détection des broches I2C et de l'adresse de l'OLED (HW-364B : SDA=12/D6, SCL=14/D5)
bool initOLED() {
  const uint8_t candidates[][2] = {
    {12, 14}, // HW-364B standard (D6 = SDA, D5 = SCL)
    {14, 12}, // HW-364B inversé  (D5 = SDA, D6 = SCL)
    {4, 5},   // NodeMCU standard (D2 = SDA, D1 = SCL)
    {5, 4}    // NodeMCU inversé  (D1 = SDA, D2 = SCL)
  };
  const uint8_t addrs[] = {0x3C, 0x3D};

  for (size_t i = 0; i < 4; i++) {
    uint8_t sda = candidates[i][0];
    uint8_t scl = candidates[i][1];
    Wire.begin(sda, scl);
    for (size_t a = 0; a < 2; a++) {
      Wire.beginTransmission(addrs[a]);
      if (Wire.endTransmission() == 0) {
        // periphBegin = false pour conserver nos broches Wire.begin(sda, scl)
        if (display.begin(SSD1306_SWITCHCAPVCC, addrs[a], true, false)) {
          display.clearDisplay();
          display.setTextColor(SSD1306_WHITE);
          display.setTextSize(1);
          display.display();
          Serial.printf("OLED SSD1306 détecté sur SDA=GPIO%d, SCL=GPIO%d (addr=0x%02X)\n", sda, scl, addrs[a]);
          return true;
        }
      }
    }
  }

  Serial.println("OLED non détecté (l'envoi MQTT continue normalement).");
  return false;
}

void showStatusOLED(const char* line1, const char* line2 = "", const char* line3 = "") {
  if (!oledReady) return;
  display.clearDisplay();
  display.setTextSize(1);
  display.setTextColor(SSD1306_WHITE);
  display.setCursor(0, 0);
  display.println("TP-IoT ESP8266");
  display.drawLine(0, 10, 127, 10, SSD1306_WHITE);
  display.setCursor(0, 18);
  display.println(line1);
  display.setCursor(0, 32);
  display.println(line2);
  display.setCursor(0, 46);
  display.println(line3);
  display.display();
}

void showTelemetryOLED(const char* lab, float temp, float hum, float pres, int mouv) {
  if (!oledReady) return;
  display.clearDisplay();
  display.setTextSize(1);
  display.setTextColor(SSD1306_WHITE);

  display.setCursor(0, 0);
  display.print("TP-IoT | ");
  display.print(lab);
  display.print(" #");
  display.println(sendCount);

  display.drawLine(0, 10, 127, 10, SSD1306_WHITE);

  display.setCursor(0, 14);
  display.printf("Temp : %.1f C\n", temp);
  display.setCursor(0, 24);
  display.printf("Hum  : %.1f %%\n", hum);
  display.setCursor(0, 34);
  display.printf("Pres : %.1f hPa\n", pres);
  display.setCursor(0, 44);
  display.printf("Mouv : %s\n", mouv ? "DETECTE !" : "Non");

  display.setCursor(0, 56);
  display.print("IP: ");
  display.print(WiFi.localIP());

  display.display();
}

// Génère un flottant aléatoire entre minVal et maxVal arrondi à 1 décimale
float randomFloat1Dec(float minVal, float maxVal) {
  long minScaled = lroundf(minVal * 10.0f);
  long maxScaled = lroundf(maxVal * 10.0f);
  long r = random(minScaled, maxScaled + 1);
  return r / 10.0f;
}

const char* wifiStatusText(wl_status_t st) {
  switch (st) {
    case WL_IDLE_STATUS:     return "IDLE";
    case WL_NO_SSID_AVAIL:   return "NO_SSID_AVAIL (reseau introuvable)";
    case WL_CONNECT_FAILED:  return "CONNECT_FAILED (echec connexion)";
    case WL_WRONG_PASSWORD:  return "WRONG_PASSWORD (mot de passe incorrect)";
    case WL_DISCONNECTED:    return "DISCONNECTED";
    case WL_CONNECTED:       return "CONNECTED";
    default:                 return "AUTRE";
  }
}

void connectWiFi() {
  if (WiFi.status() == WL_CONNECTED) {
    return;
  }

  showStatusOLED("Connexion Wi-Fi...", WIFI_SSID);

  WiFi.mode(WIFI_STA);
  WiFi.disconnect(true);
  delay(200);

  Serial.print("Connexion au Wi-Fi \"");
  Serial.print(WIFI_SSID);
  Serial.print("\"");

  WiFi.begin(WIFI_SSID, WIFI_PASSWORD);

  int tries = 0;
  while (WiFi.status() != WL_CONNECTED) {
    delay(500);
    Serial.print(".");
    tries++;
    if (tries % 10 == 0) {
      wl_status_t st = WiFi.status();
      Serial.print(" [status=");
      Serial.print((int)st);
      Serial.print(": ");
      Serial.print(wifiStatusText(st));
      Serial.println("]");
    }
  }

  Serial.println();
  Serial.print("Wi-Fi connecté ! IP ESP8266 : ");
  Serial.println(WiFi.localIP());

  showStatusOLED("Wi-Fi OK !", WiFi.localIP().toString().c_str(), "Connexion MQTT...");
}

void connectMQTT() {
  while (!mqttClient.connected()) {
    if (WiFi.status() != WL_CONNECTED) {
      connectWiFi();
    }

    Serial.print("Connexion au broker MQTT ");
    Serial.print(MQTT_HOST);
    Serial.print(":");
    Serial.print(MQTT_PORT);
    Serial.print(" ... ");

    showStatusOLED("Wi-Fi OK", "Connexion MQTT...", MQTT_HOST);

    if (mqttClient.connect(MQTT_CLIENT_ID)) {
      Serial.println("OK !");
      showStatusOLED("Wi-Fi OK", "MQTT OK !", "Envoi en cours...");
    } else {
      Serial.print("échec (rc=");
      Serial.print(mqttClient.state());
      Serial.println("). Nouvel essai dans 3s...");
      char errBuf[32];
      snprintf(errBuf, sizeof(errBuf), "MQTT echec rc=%d", mqttClient.state());
      showStatusOLED("Wi-Fi OK", errBuf, "Nouvel essai...");
      delay(3000);
    }
  }
}

void publishFloatSensor(const char* lab, const char* sensor, float value, const char* unit) {
  char topic[64];
  char payload[160];

  snprintf(topic, sizeof(topic), "%s/%s/telemetry/%s", TOPIC_PREFIX, lab, sensor);
  snprintf(
    payload,
    sizeof(payload),
    "{\"lab\":\"%s\",\"sensor\":\"%s\",\"value\":%.1f,\"unit\":\"%s\",\"timestamp\":%lu}",
    lab,
    sensor,
    value,
    unit,
    millis() / 1000UL
  );

  bool ok = mqttClient.publish(topic, payload, true); // retain = true
  if (ok) {
    Serial.print("Publié sur ");
    Serial.print(topic);
    Serial.print(" : ");
    Serial.println(payload);
  } else {
    Serial.print("Erreur publication sur ");
    Serial.println(topic);
  }
}

void publishIntSensor(const char* lab, const char* sensor, int value, const char* unit) {
  char topic[64];
  char payload[160];

  snprintf(topic, sizeof(topic), "%s/%s/telemetry/%s", TOPIC_PREFIX, lab, sensor);
  snprintf(
    payload,
    sizeof(payload),
    "{\"lab\":\"%s\",\"sensor\":\"%s\",\"value\":%d,\"unit\":\"%s\",\"timestamp\":%lu}",
    lab,
    sensor,
    value,
    unit,
    millis() / 1000UL
  );

  bool ok = mqttClient.publish(topic, payload, true); // retain = true
  if (ok) {
    Serial.print("Publié sur ");
    Serial.print(topic);
    Serial.print(" : ");
    Serial.println(payload);
  } else {
    Serial.print("Erreur publication sur ");
    Serial.println(topic);
  }
}

void publishAllLabs() {
  sendCount++;
  size_t displayLabIdx = (sendCount - 1) % LAB_COUNT; // Alterne lab1 -> lab2 -> lab3 sur l'OLED

  for (size_t i = 0; i < LAB_COUNT; i++) {
    const char* lab = LABS[i];

    float temperature = randomFloat1Dec(18.0f, 32.0f);
    float humidite    = randomFloat1Dec(35.0f, 80.0f);
    float pression    = randomFloat1Dec(990.0f, 1035.0f);
    int   mouvement   = (random(0, 4) == 0) ? 1 : 0; // 25 % de chance d'être à 1 (comme publisher.py)

    publishFloatSensor(lab, "temperature", temperature, "C");
    publishFloatSensor(lab, "humidite",    humidite,    "%");
    publishFloatSensor(lab, "pression",    pression,    "hPa");
    publishIntSensor(lab,   "mouvement",   mouvement,   "0/1");

    if (i == displayLabIdx) {
      showTelemetryOLED(lab, temperature, humidite, pression, mouvement);
    }

    mqttClient.loop();
    yield();
  }
  Serial.println("---");
}

void setup() {
  Serial.begin(115200);
  delay(200);
  Serial.println();
  Serial.println("=== ESP8266 TP-IoT MQTT Publisher + OLED ===");

  randomSeed(micros());

  oledReady = initOLED();
  showStatusOLED("Demarrage...", "Wi-Fi & MQTT");

  mqttClient.setServer(MQTT_HOST, MQTT_PORT);
  mqttClient.setBufferSize(512);

  connectWiFi();
  connectMQTT();
}

void loop() {
  if (WiFi.status() != WL_CONNECTED) {
    connectWiFi();
  }
  if (!mqttClient.connected()) {
    connectMQTT();
  }

  mqttClient.loop();

  unsigned long now = millis();
  if (now - lastPublishMs >= PUBLISH_INTERVAL_MS) {
    lastPublishMs = now;
    publishAllLabs();
  }
}
