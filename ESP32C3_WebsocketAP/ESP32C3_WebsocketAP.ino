/*
  ESP32-C3 SoftAP + WebSocket broadcast (JSON)
  - AP SSID: ESP32-C3-AP (password: 12345678)
  - WebSocket server on :81
  - Sends { "t":<ms>,"x":<adc>} ~20 Hz
  - LED status:
      🔴 Red  = starting
      🟢 Green = AP up, no AP stations
      🔵 Blue  = at least one station OR WS client connected

  Notes:
  - Keeps your ANALOG_PIN=1 and RGB_BUILTIN=10 with rgbLedWrite().
  - Uses AP station count for the "connected" indication
    but only *broadcasts* when a WS client is connected.
*/

#include <WiFi.h>
#include <WebSocketsServer.h>

// ---------- CONFIGURATION ----------
const char* ssid     = "ESP32-C3-AP";
const char* password = "12345678";
// const int apChannel = 6;  // uncomment if you want a specific channel

#define ANALOG_PIN   1     // GPIO1 for analog input (ADC)
#define RGB_BUILTIN 10     // onboard RGB LED
#define NUMPIXELS    1

// WebSocket port
const uint16_t WS_PORT = 81;

// ---------- STATE ----------
WebSocketsServer ws(WS_PORT);

int  lastApStationCount = 0;
bool apHasStations      = false;
int  wsClientCount      = 0;   // track actual WS clients (tabs/apps)

// ---------- LED ----------
void setLED(uint8_t r, uint8_t g, uint8_t b) {
  // C3 boards expose a tri-color via rgbLedWrite(pin, g, r, b)
  rgbLedWrite(RGB_BUILTIN, g, r, b);
}

// ---------- WebSocket Events ----------
void onWsEvent(uint8_t num, WStype_t type, uint8_t * payload, size_t length) {
  switch (type) {
    case WStype_CONNECTED: {
      wsClientCount++;
      IPAddress ip = ws.remoteIP(num);
      Serial.printf("[WS] Client %u connected from %s (total WS: %d)\n", num, ip.toString().c_str(), wsClientCount);
      // LED hint: if anyone is on WS, show blue
      setLED(0, 0, 255);
    } break;

    case WStype_DISCONNECTED: {
      wsClientCount = max(0, wsClientCount - 1);
      Serial.printf("[WS] Client %u disconnected (total WS: %d)\n", num, wsClientCount);
      // If no WS clients, fall back to AP station status for LED color
      if (wsClientCount == 0) {
        setLED(apHasStations ? 0 : 0, apHasStations ? 0 : 255, apHasStations ? 255 : 0);
        //         blue if stations     green if none
      }
    } break;

    case WStype_TEXT: {
      // If you want to accept commands back from the web app, parse them here and do something with them
      // For now we just log.
      String msg((char*)payload, length);
      Serial.printf("[WS] <- %s\n", msg.c_str());
    } break;

    default:
      break;
  }
}

void setup() {
  Serial.begin(115200);
  delay(200);

  setLED(255, 0, 0);  // 🔴 starting

  // ---- SoftAP ----
  WiFi.mode(WIFI_AP);
  // WiFi.softAP(ssid, password, apChannel);
  WiFi.softAP(ssid, password);
  delay(300); // let AP settle

  Serial.print("AP IP: ");
  Serial.println(WiFi.softAPIP()); // usually 192.168.4.1

  setLED(0, 255, 0);  // 🟢 AP up, no stations (yet)

  // ---- WebSocket server ----
  ws.begin();
  ws.onEvent(onWsEvent);
  Serial.printf("WebSocket listening on ws://%s:%u\n", WiFi.softAPIP().toString().c_str(), WS_PORT);
}

void loop() {
  ws.loop();

  // Track AP station count to update the LED as you did before
  int stationCount = WiFi.softAPgetStationNum();
  if (stationCount != lastApStationCount) {
    Serial.printf("AP stations: %d\n", stationCount);
    apHasStations = (stationCount > 0);
    lastApStationCount = stationCount;

    if (wsClientCount > 0) {
      // Prefer blue when an actual WS client is present
      setLED(0, 0, 255);
    } else {
      setLED(apHasStations ? 0 : 0, apHasStations ? 0 : 255, apHasStations ? 255 : 0);
      //         blue if stations     green if none
    }
  }

  // Only broadcast if someone is actually connected via WebSocket
  if (wsClientCount > 0) {
    int val = analogRead(ANALOG_PIN);  // raw ADC (0..4095 typical)
    // Build a tiny JSON without ArduinoJson to keep it lean
    char buf[96];
    snprintf(buf, sizeof(buf),
      "{\"t\":%lu,\"x\":%d}",
      millis(), val);

    ws.broadcastTXT(buf);  // send to all WS clients
  }

  delay(50); // ~20 Hz
}
