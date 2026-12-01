#include <Arduino.h>
#include <FastLED.h>
#include "light_controller.h"
#include "status_led.h"

namespace {
static_assert(STATUS_LED_PIN != LED_PIN, "LED-ul de stare trebuie sa aiba alt pin decat banda.");
StatusLedLogic logic;
CRGB statusPixel;
}

void beginStatusLed() {
  // Ambele iesiri folosesc acelasi driver, evitand conflictele RMT intre drivere.
  FastLED.addLeds<WS2812B, STATUS_LED_PIN, GRB>(&statusPixel, 1);
  statusPixel = CRGB::Black;
  Serial.printf("LED RGB de stare: GPIO%d (verde=Wi-Fi, rosu=eroare, albastru=AP, galben=aprindere)\n", STATUS_LED_PIN);
}
void notifyLightsStarted() { logic.lightsStarted(millis()); }
void handleStatusLed() {
  const StatusRgb color = logic.update(wifiIndicatorState(), millis());
  statusPixel = CRGB(color.red, color.green, color.blue);
  // Trimiterea se face impreuna cu banda, prin singurul FastLED.show() din loop.
}
