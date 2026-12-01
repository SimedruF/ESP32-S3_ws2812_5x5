#include "light_controller.h"
#include "web_ui.h"
#include "status_led.h"
#include <WiFi.h>
#include <WebServer.h>
#include <DNSServer.h>
#include <ESPmDNS.h>
#include <Preferences.h>

namespace {
WebServer server(80);
DNSServer dns;
Preferences prefs;
constexpr char AP_PASSWORD[] = "lumini2026";
constexpr uint32_t CONNECT_TIMEOUT_MS = 20000;
String apName;
String savedSsid, savedPassword, attemptSsid, attemptPassword;
String wifiError;
String scanCache = "[]";
bool storageReady = false;
bool savePending = false;
bool queued = false;
bool attempting = false;
bool userAttempt = false;
bool scanActive = false;
bool scanFailed = false;
bool lastAttemptFailed = false;
bool apAvailable = false;
uint32_t saveChangedAt = 0;
uint32_t queueAt = 0;
uint32_t attemptAt = 0;
uint32_t retryAt = 0;

struct StoredLights {
  uint32_t magic;
  uint32_t color;
  uint8_t effect, brightness, flags, reserved;
};
struct StoredWifi { char ssid[33]; char password[65]; };
constexpr uint32_t SETTINGS_MAGIC = 0x4C454431;

String jsonString(const String& input) {
  String result;
  result.reserve(input.length() + 8);
  result += '"';
  for (size_t i = 0; i < input.length(); ++i) {
    const uint8_t c = input[i];
    if (c == '"' || c == '\\') { result += '\\'; result += static_cast<char>(c); }
    else if (c < 0x20) {
      char escaped[7];
      snprintf(escaped, sizeof(escaped), "\\u%04x", c);
      result += escaped;
    } else result += static_cast<char>(c);
  }
  result += '"';
  return result;
}
void sendJson(int code, const String& body) {
  server.sendHeader("Cache-Control", "no-store");
  server.sendHeader("X-Content-Type-Options", "nosniff");
  server.send(code, "application/json; charset=utf-8", body);
}
void fail(int code, const String& error) { sendJson(code, "{\"error\":" + jsonString(error) + "}"); }
bool parseNumber(const String& text, uint32_t maxValue, uint32_t& result) {
  if (text.isEmpty() || text.length() > 10) return false;
  result = 0;
  for (size_t i = 0; i < text.length(); ++i) {
    if (text[i] < '0' || text[i] > '9') return false;
    const uint8_t digit = text[i] - '0';
    if (result > maxValue / 10 || (result == maxValue / 10 && digit > maxValue % 10)) return false;
    result = result * 10 + digit;
  }
  return true;
}
bool parseBool(const String& text, bool& result) {
  if (text != "0" && text != "1") return false;
  result = text == "1";
  return true;
}
bool parseColor(const String& text, uint32_t& result) {
  if (text.length() != 7 || text[0] != '#') return false;
  result = 0;
  for (uint8_t i = 1; i < 7; ++i) {
    char c = text[i];
    uint8_t digit;
    if (c >= '0' && c <= '9') digit = c - '0';
    else if (c >= 'a' && c <= 'f') digit = c - 'a' + 10;
    else if (c >= 'A' && c <= 'F') digit = c - 'A' + 10;
    else return false;
    result = (result << 4) | digit;
  }
  return true;
}
String stateJson() {
  const bool connected = WiFi.status() == WL_CONNECTED;
  const char* phase = (queued || attempting) ? "connecting" : connected ? "connected" :
                      lastAttemptFailed ? "failed" : savedSsid.isEmpty() ? "unconfigured" : "disconnected";
  char color[8];
  snprintf(color, sizeof(color), "#%06lx", static_cast<unsigned long>(lights.color));
  String body;
  body.reserve(1600);
  body = "{\"ledCount\":" + String(NUM_LEDS) + ",\"currentLimit\":" + String(MAX_MILLIAMPS);
  body += ",\"effect\":" + String(currentEffect) + ",\"selectedEffect\":" + String(lights.effect);
  body += ",\"brightness\":" + String(lights.brightness) + ",\"color\":" + jsonString(color);
  body += ",\"enabled\":" + String(lights.enabled ? "true" : "false");
  body += ",\"useColor\":" + String(lights.useColor ? "true" : "false");
  body += ",\"autoCycle\":" + String(lights.autoCycle ? "true" : "false");
  body += ",\"storageReady\":" + String(storageReady ? "true" : "false");
  body += ",\"effects\":[";
  for (uint8_t i = 0; i < EFFECT_COUNT; ++i) {
    if (i) body += ',';
    body += "{\"id\":" + String(i) + ",\"name\":" + jsonString(effectNames[i]);
    body += ",\"customColor\":" + String(effectSupportsColor(i) ? "true" : "false") + "}";
  }
  body += "],\"wifi\":{\"phase\":" + jsonString(phase);
  body += ",\"connected\":" + String(connected ? "true" : "false");
  body += ",\"ssid\":" + jsonString(connected ? WiFi.SSID() : String());
  body += ",\"savedSsid\":" + jsonString(savedSsid);
  body += ",\"targetSsid\":" + jsonString(attemptSsid);
  body += ",\"ip\":" + jsonString(connected ? WiFi.localIP().toString() : String());
  body += ",\"apSsid\":" + jsonString(apName) + ",\"apIp\":" + jsonString(WiFi.softAPIP().toString());
  body += ",\"hostname\":\"esp32-lumini.local\",\"error\":" + jsonString(wifiError) + "}}";
  return body;
}
void updateLights() {
  if (server.args() == 0) { fail(400, "Lipsesc setarile."); return; }
  LightSettings next = lights;
  for (int i = 0; i < server.args(); ++i) {
    const String name = server.argName(i), value = server.arg(i);
    uint32_t number = 0;
    bool valid = false;
    if (name == "effect") {
      valid = parseNumber(value, EFFECT_COUNT - 1, number);
      if (valid) next.effect = number;
    } else if (name == "brightness") {
      valid = parseNumber(value, 255, number);
      if (valid) next.brightness = number;
    } else if (name == "color") valid = parseColor(value, next.color);
    else if (name == "enabled") valid = parseBool(value, next.enabled);
    else if (name == "useColor") valid = parseBool(value, next.useColor);
    else if (name == "autoCycle") valid = parseBool(value, next.autoCycle);
    if (!valid) { fail(400, "Valoare invalida pentru " + name); return; }
  }
  applyLightSettings(next);
  sendJson(200, stateJson());
}
void queueConnection(const String& ssid, const String& password, bool fromUser) {
  attemptSsid = ssid;
  attemptPassword = password;
  userAttempt = fromUser;
  queued = true;
  attempting = false;
  queueAt = millis();
  lastAttemptFailed = false;
  wifiError = "";
}
void connectWifi() {
  if (scanActive) { fail(409, "Asteapta finalizarea scanarii Wi-Fi."); return; }
  if (!server.hasArg("ssid") || !server.hasArg("password")) { fail(400, "Lipsesc reteaua sau parola."); return; }
  const String ssid = server.arg("ssid"), password = server.arg("password");
  bool validPassword = password.isEmpty() || (password.length() >= 8 && password.length() <= 63);
  if (password.length() == 64) {
    validPassword = true;
    for (size_t i = 0; i < password.length(); ++i)
      if (!isxdigit(static_cast<unsigned char>(password[i]))) validPassword = false;
  }
  if (ssid.isEmpty() || ssid.length() > 32 || !validPassword) {
    fail(400, "SSID: 1-32 octeti. Parola: 8-63 caractere (sau 64 cifre hex); goala doar pentru o retea deschisa.");
    return;
  }
  queueConnection(ssid, password, true);
  sendJson(202, stateJson()); // Raspunde inainte ca schimbarea canalului radio sa mute AP-ul.
}
void forgetWifi() {
  if (storageReady && prefs.isKey("wifi") && !prefs.remove("wifi")) {
    fail(500, "Reteaua nu a putut fi stearsa din memorie."); return;
  }
  savedSsid = savedPassword = attemptSsid = attemptPassword = "";
  queued = attempting = lastAttemptFailed = false;
  wifiError = "";
  WiFi.disconnect(false, false);
  sendJson(200, stateJson());
}
void beginScan() {
  if (queued || attempting) { fail(409, "Conectarea este in curs. Reincearca dupa finalizare."); return; }
  if (scanActive) { sendJson(202, "{\"scanning\":true}"); return; }
  WiFi.scanDelete();
  scanCache = "[]";
  scanFailed = false;
  const int16_t result = WiFi.scanNetworks(true, false);
  scanActive = result == WIFI_SCAN_RUNNING || result >= 0;
  if (!scanActive) { scanFailed = true; fail(503, "Scanarea nu a pornit. Reincearca."); return; }
  sendJson(202, "{\"scanning\":true}");
}
void finishScan() {
  if (!scanActive) return;
  const int16_t count = WiFi.scanComplete();
  if (count == WIFI_SCAN_RUNNING) return;
  scanActive = false;
  if (count < 0) { scanFailed = true; WiFi.scanDelete(); return; }
  scanCache = "[";
  uint8_t added = 0;
  for (int16_t i = 0; i < count && added < 30; ++i) {
    const String ssid = WiFi.SSID(i);
    if (ssid.isEmpty()) continue;
    bool best = true;
    for (int16_t j = 0; j < count; ++j) {
      if (j != i && WiFi.SSID(j) == ssid &&
          (WiFi.RSSI(j) > WiFi.RSSI(i) || (WiFi.RSSI(j) == WiFi.RSSI(i) && j < i))) { best = false; break; }
    }
    if (!best) continue;
    if (added++) scanCache += ',';
    scanCache += "{\"ssid\":" + jsonString(ssid) + ",\"rssi\":" + String(WiFi.RSSI(i));
    scanCache += ",\"secure\":" + String(WiFi.encryptionType(i) != WIFI_AUTH_OPEN ? "true" : "false") + "}";
  }
  scanCache += ']';
  WiFi.scanDelete();
}
void saveLights() {
  StoredLights stored{};
  stored.magic = SETTINGS_MAGIC;
  stored.color = lights.color;
  stored.effect = lights.effect;
  stored.brightness = lights.brightness;
  stored.flags = (lights.enabled ? 1 : 0) | (lights.autoCycle ? 2 : 0) | (lights.useColor ? 4 : 0);
  if (prefs.putBytes("lights", &stored, sizeof(stored)) != sizeof(stored))
    Serial.println(F("Eroare: setarile LED nu au putut fi salvate."));
}
void loadSettings() {
  storageReady = prefs.begin("led-web", false);
  if (!storageReady) { Serial.println(F("Eroare la deschiderea memoriei de setari.")); return; }
  StoredLights stored{};
  if (prefs.getBytesLength("lights") == sizeof(stored) &&
      prefs.getBytes("lights", &stored, sizeof(stored)) == sizeof(stored) &&
      stored.magic == SETTINGS_MAGIC && stored.effect < EFFECT_COUNT &&
      stored.color <= 0xFFFFFF && stored.flags <= 7) {
    lights.effect = stored.effect;
    lights.brightness = stored.brightness;
    lights.color = stored.color;
    lights.enabled = stored.flags & 1;
    lights.autoCycle = stored.flags & 2;
    lights.useColor = stored.flags & 4;
  }
  StoredWifi wifi{};
  if (prefs.getBytesLength("wifi") == sizeof(wifi) &&
      prefs.getBytes("wifi", &wifi, sizeof(wifi)) == sizeof(wifi)) {
    wifi.ssid[32] = 0;
    wifi.password[64] = 0;
    savedSsid = wifi.ssid;
    savedPassword = wifi.password;
  }
}
void handleConnections() {
  const uint32_t now = millis();
  if (queued && now - queueAt >= 500) {
    queued = false;
    WiFi.disconnect(false, false);
    WiFi.begin(attemptSsid.c_str(), attemptPassword.c_str());
    attemptAt = now;
    attempting = true;
    Serial.println(F("Conectare la reteaua Wi-Fi solicitata..."));
  }
  if (attempting) {
    if (WiFi.status() == WL_CONNECTED && WiFi.SSID() == attemptSsid) {
      attempting = false;
      lastAttemptFailed = false;
      if (userAttempt) {
        StoredWifi wifi{};
        attemptSsid.toCharArray(wifi.ssid, sizeof(wifi.ssid));
        attemptPassword.toCharArray(wifi.password, sizeof(wifi.password));
        if (storageReady && prefs.putBytes("wifi", &wifi, sizeof(wifi)) == sizeof(wifi)) {
          savedSsid = attemptSsid;
          savedPassword = attemptPassword;
        } else wifiError = "Conectat, dar reteaua nu a putut fi salvata. Reincearca.";
      }
      attemptPassword = "";
      Serial.printf("Wi-Fi conectat. Interfata: http://%s/\n", WiFi.localIP().toString().c_str());
    } else if (now - attemptAt >= CONNECT_TIMEOUT_MS) {
      attempting = false;
      lastAttemptFailed = true;
      attemptPassword = "";
      wifiError = "Conectare nereusita. Verifica parola si semnalul retelei de 2,4 GHz. AP-ul ramane disponibil.";
      WiFi.disconnect(false, false);
      retryAt = now;
      Serial.println(F("Conectare Wi-Fi nereusita; AP-ul ramane activ."));
    }
    return;
  }
  if (WiFi.status() == WL_CONNECTED) { retryAt = now; return; }
  if (!queued && !scanActive && !savedSsid.isEmpty() && now - retryAt >= 30000) {
    retryAt = now;
    queueConnection(savedSsid, savedPassword, false);
  }
}
} // namespace

WifiIndicatorState wifiIndicatorState() {
  if (queued || attempting) return WifiIndicatorState::Connecting;
  if (WiFi.status() == WL_CONNECTED) return WifiIndicatorState::Connected;
  if (lastAttemptFailed || !savedSsid.isEmpty() || !apAvailable) return WifiIndicatorState::Error;
  return WifiIndicatorState::AccessPoint;
}

void scheduleLightSave() { savePending = true; saveChangedAt = millis(); }
void beginWebControl() {
  loadSettings();
  char suffix[5];
  snprintf(suffix, sizeof(suffix), "%04X", static_cast<unsigned>(ESP.getEfuseMac() >> 32) & 0xFFFF);
  apName = "ESP32-Lumini-" + String(suffix);
  WiFi.persistent(false);
  WiFi.setHostname("esp32-lumini");
  WiFi.mode(WIFI_AP_STA);
  WiFi.setAutoReconnect(false);
  WiFi.softAPConfig(IPAddress(192,168,4,1), IPAddress(192,168,4,1), IPAddress(255,255,255,0));
  apAvailable = WiFi.softAP(apName.c_str(), AP_PASSWORD);
  if (!apAvailable) Serial.println(F("Eroare: AP-ul nu a putut fi pornit."));
  dns.start(53, "*", WiFi.softAPIP());
  if (MDNS.begin("esp32-lumini")) MDNS.addService("http", "tcp", 80);
  server.on("/", HTTP_GET, [] {
    server.sendHeader("Cache-Control", "no-store");
    server.sendHeader("X-Content-Type-Options", "nosniff");
    server.send_P(200, "text/html; charset=utf-8", WEB_UI);
  });
  server.on("/api/state", HTTP_GET, [] { sendJson(200, stateJson()); });
  server.on("/api/settings", HTTP_POST, updateLights);
  server.on("/api/wifi/connect", HTTP_POST, connectWifi);
  server.on("/api/wifi/forget", HTTP_POST, forgetWifi);
  server.on("/api/wifi/scan", HTTP_POST, beginScan);
  server.on("/api/wifi/scan", HTTP_GET, [] {
    if (scanFailed) { fail(503, "Scanarea a esuat. Reincearca."); return; }
    sendJson(200, String("{\"scanning\":") + (scanActive ? "true" : "false") + ",\"networks\":" + scanCache + "}");
  });
  server.onNotFound([] {
    if (server.uri().startsWith("/api/")) { fail(404, "Ruta inexistenta."); return; }
    server.sendHeader("Location", "http://" + WiFi.softAPIP().toString() + "/", true);
    server.send(302, "text/plain", "Deschide configurarea ESP32.");
  });
  server.begin();
  Serial.printf("\nAP: %s\nParola AP: %s\nInterfata AP: http://%s/\n",
                apName.c_str(), AP_PASSWORD, WiFi.softAPIP().toString().c_str());
  Serial.println(F("Interfata in reteaua locala: http://esp32-lumini.local/"));
  if (!savedSsid.isEmpty()) queueConnection(savedSsid, savedPassword, false);
}
void handleWebControl() {
  dns.processNextRequest();
  server.handleClient();
  finishScan();
  handleConnections();
  if (savePending && storageReady && millis() - saveChangedAt >= 1000) {
    saveLights();
    savePending = false;
  }
}
