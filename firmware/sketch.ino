// S05 Baby Nursery - ESP32-S3 + DHT22 -> Azure IoT Hub (MQTT)
// The device creates its own SAS token from the device key (HMAC-SHA256).
#include <WiFi.h>
#include <WiFiClientSecure.h>
#include <PubSubClient.h>
#include <DHT.h>
#include <time.h>
#include <mbedtls/md.h>
#include <mbedtls/base64.h>
#include <ctype.h>
#include <string.h>
#include "secrets.h"   // IOT_HUB_HOST, DEVICE_ID, DEVICE_KEY  -> NEVER upload to GitHub

// ---------- 1. WiFi ----------
const char* WIFI_SSID = "Wokwi-GUEST";
const char* WIFI_PASSWORD = "";

// ---------- 2. Sensor ----------
#define DHT_PIN 15
DHT dht(DHT_PIN, DHT22);

// ---------- 3. MQTT ----------
WiFiClientSecure secureClient;
PubSubClient mqtt(secureClient);

const unsigned long SEND_INTERVAL = 30000;     // card S05: 30 seconds
const unsigned long SAS_LIFETIME = 604800;     // token valid 7 days -> no hourly reconnect

unsigned long lastSend = 0;
unsigned long sasExpiry = 0;

char mqttUsername[200];
char telemetryTopic[200];
char sasToken[500];

// ---------- 4. URL encoding ----------
void urlEncode(const char* input, char* output, size_t size) {
  const char hex[] = "0123456789ABCDEF";
  size_t j = 0;
  for (size_t i = 0; input[i] != '\0' && j + 4 < size; i++) {
    unsigned char c = (unsigned char)input[i];
    if (isalnum(c) || c == '-' || c == '_' || c == '.' || c == '~') {
      output[j++] = c;
    } else {
      output[j++] = '%';
      output[j++] = hex[c >> 4];
      output[j++] = hex[c & 0x0F];
    }
  }
  output[j] = '\0';
}

// ---------- 5. SAS token ----------
bool generateSAS() {
  char resource[200];
  char encodedResource[300];
  char stringToSign[400];

  sasExpiry = (unsigned long)time(nullptr) + SAS_LIFETIME;

  snprintf(resource, sizeof(resource), "%s/devices/%s", IOT_HUB_HOST, DEVICE_ID);
  urlEncode(resource, encodedResource, sizeof(encodedResource));
  snprintf(stringToSign, sizeof(stringToSign), "%s\n%lu", encodedResource, sasExpiry);

  unsigned char key[64];
  size_t keyLength = 0;
  if (mbedtls_base64_decode(key, sizeof(key), &keyLength,
        (const unsigned char*)DEVICE_KEY, strlen(DEVICE_KEY)) != 0) {
    Serial.println("ERROR: Azure key decoding failed.");
    return false;
  }

  unsigned char hash[32];
  const mbedtls_md_info_t* md = mbedtls_md_info_from_type(MBEDTLS_MD_SHA256);
  if (md == nullptr || mbedtls_md_hmac(md, key, keyLength,
        (const unsigned char*)stringToSign, strlen(stringToSign), hash) != 0) {
    Serial.println("ERROR: HMAC generation failed.");
    return false;
  }

  unsigned char signature[100];
  size_t signatureLength = 0;
  if (mbedtls_base64_encode(signature, sizeof(signature), &signatureLength,
        hash, sizeof(hash)) != 0 || signatureLength >= sizeof(signature)) {
    Serial.println("ERROR: Signature encoding failed.");
    return false;
  }
  signature[signatureLength] = '\0';

  char encodedSignature[180];
  urlEncode((const char*)signature, encodedSignature, sizeof(encodedSignature));

  snprintf(sasToken, sizeof(sasToken), "SharedAccessSignature sr=%s&sig=%s&se=%lu",
           encodedResource, encodedSignature, sasExpiry);
  return true;
}

// ---------- 6. WiFi ----------
bool connectWiFi() {
  Serial.println("\nConnecting to Wokwi WiFi...");
  WiFi.mode(WIFI_STA);
  WiFi.begin(WIFI_SSID, WIFI_PASSWORD, 6);   // Wokwi guest WiFi uses channel 6
  unsigned long start = millis();
  while (WiFi.status() != WL_CONNECTED && millis() - start < 30000) {
    delay(500);
    Serial.print(".");
  }
  if (WiFi.status() != WL_CONNECTED) {
    Serial.println("\nWiFi connection FAILED.");
    return false;
  }
  Serial.println("\nWiFi connected!");
  return true;
}

// ---------- 7. Time (needed for the SAS expiry) ----------
bool syncTime() {
  Serial.println("\nSynchronizing time...");
  configTime(0, 0, "pool.ntp.org", "time.google.com");
  unsigned long start = millis();
  while (time(nullptr) < 1700000000 && millis() - start < 30000) {
    delay(500);
    Serial.print(".");
  }
  if (time(nullptr) < 1700000000) {
    Serial.println("\nTime synchronization FAILED.");
    return false;
  }
  Serial.println("\nTime synchronized!");
  return true;
}

// ---------- 8. IoT Hub ----------
bool connectAzure() {
  if (!generateSAS()) return false;
  Serial.println("\nConnecting to Azure IoT Hub...");
  if (mqtt.connect(DEVICE_ID, mqttUsername, sasToken)) {
    Serial.println("SUCCESS: Azure IoT Hub connected!");
    return true;
  }
  Serial.print("MQTT connection failed. State: ");
  Serial.println(mqtt.state());   // 4 or 5 = wrong key / token
  return false;
}

// ---------- 9. Send one reading ----------
// The device only sends raw values. The Function calculates discomfortIndex and status.
void sendTelemetry() {
  float temperature = NAN;
  float humidity = NAN;
  for (int attempt = 1; attempt <= 3; attempt++) {   // try up to 3 times
    temperature = dht.readTemperature();
    humidity = dht.readHumidity();
    if (!isnan(temperature) && !isnan(humidity)) break;
    delay(2100);   // DHT22 needs 2 seconds between reads
  }
  if (isnan(temperature) || isnan(humidity)) {
    Serial.println("ERROR: DHT22 reading failed.");
    return;
  }

  char payload[200];
  snprintf(payload, sizeof(payload),
           "{\"deviceId\":\"%s\",\"scenario\":\"S05\",\"temperature\":%.1f,\"humidity\":%.1f}",
           DEVICE_ID, temperature, humidity);

  if (mqtt.publish(telemetryTopic, payload)) {
    Serial.print("Azure: MESSAGE SENT ");
  } else {
    Serial.print("Azure: MESSAGE FAILED ");
  }
  Serial.println(payload);
}

// ---------- 10. Setup ----------
void setup() {
  Serial.begin(115200);
  delay(1000);
  Serial.println("\nS05 Baby Nursery Started");

  dht.begin();
  delay(2000);   // DHT22 needs 2 seconds after power-on

  snprintf(mqttUsername, sizeof(mqttUsername), "%s/%s/?api-version=2021-04-12",
           IOT_HUB_HOST, DEVICE_ID);

  // Content type + encoding are REQUIRED (brief), and Event Grid needs them
  // to read data.body.temperature for the alert filter.
  snprintf(telemetryTopic, sizeof(telemetryTopic),
           "devices/%s/messages/events/$.ct=application%%2Fjson&$.ce=utf-8", DEVICE_ID);

  mqtt.setServer(IOT_HUB_HOST, 8883);
  mqtt.setBufferSize(1024);
  mqtt.setKeepAlive(15);   // short keep-alive: Wokwi runs slower than real time
  mqtt.setSocketTimeout(15);
  secureClient.setInsecure();   // simulation only: certificate not checked

  if (!connectWiFi()) return;
  if (!syncTime()) return;
  Serial.println("\nS05 setup completed.");
}

// ---------- 11. Loop ----------
void loop() {
  if (WiFi.status() != WL_CONNECTED) {
    if (!connectWiFi()) { delay(5000); return; }
  }
  if (time(nullptr) < 1700000000) {
    if (!syncTime()) { delay(5000); return; }
  }

  // One MQTT connection: reconnect ONLY when it has dropped
  // (or, at most once a week, when the SAS token is about to expire).
  if (mqtt.connected() && time(nullptr) >= (time_t)(sasExpiry - 300)) {
    Serial.println("Refreshing SAS token...");
    mqtt.disconnect();
  }
  if (!mqtt.connected()) {
    if (!connectAzure()) { delay(5000); return; }
  }

  mqtt.loop();   // keeps the connection alive

  if (lastSend == 0 || millis() - lastSend >= SEND_INTERVAL) {
    lastSend = millis();
    sendTelemetry();
  }
}
