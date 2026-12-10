/*
 * Publisher MQTT pour NodeMCU ESP8266 (HW-364B / ESP-12E / ESP-12F)
 * Reproduit le comportement de publisher.py :
 *   - Génère des valeurs aléatoires pour lab1, lab2, lab3
 *   - Capteurs : temperature (°C), humidite (%), pression (hPa), mouvement (0/1)
 *   - Publie toutes les 3 secondes sur tp-iot/<lab>/telemetry/<sensor> (retain = true)
 *
 * Bibliothèque à installer dans Arduino IDE :
 *   Tools -> Manage Libraries... -> rechercher "PubSubClient" (by Nick O'Leary) -> Install
 */

#include <ESP8266WiFi.h>
#include <PubSubClient.h>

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

WiFiClient wifiClient;
PubSubClient mqttClient(wifiClient);

unsigned long lastPublishMs = 0;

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

  WiFi.mode(WIFI_STA);
  WiFi.disconnect(true);
  delay(200);

  Serial.println("Scan des réseaux Wi-Fi 2,4 GHz visibles :");
  int n = WiFi.scanNetworks();
  if (n <= 0) {
    Serial.println("  Aucun réseau 2,4 GHz détecté.");
  } else {
    for (int i = 0; i < n; i++) {
      Serial.print("  - \"");
      Serial.print(WiFi.SSID(i));
      Serial.print("\" (RSSI=");
      Serial.print(WiFi.RSSI(i));
      Serial.print(" dBm, ch=");
      Serial.print(WiFi.channel(i));
      Serial.println(")");
    }
  }
  WiFi.scanDelete();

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

    if (mqttClient.connect(MQTT_CLIENT_ID)) {
      Serial.println("OK !");
    } else {
      Serial.print("échec (rc=");
      Serial.print(mqttClient.state());
      Serial.println("). Nouvel essai dans 3s...");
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

    mqttClient.loop();
    yield();
  }
  Serial.println("---");
}

void setup() {
  Serial.begin(115200);
  delay(200);
  Serial.println();
  Serial.println("=== ESP8266 TP-IoT MQTT Publisher ===");

  randomSeed(micros());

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
