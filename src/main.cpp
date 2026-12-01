/* ESP32-S3 + WS2812B: control web local, configurare Wi-Fi si control serial. */
#include <Arduino.h>
#include <FastLED.h>
#include "light_controller.h"
#include "status_led.h"

LightSettings lights;
uint8_t currentEffect = 0;
const char* const effectNames[EFFECT_COUNT] = {
  "Curcubeu", "Cometa", "Confetti", "Teatru", "Respiratie", "Foc",
  "Lumina constanta", "Umplere progresiva", "Un LED pe rand"
};
CRGB leds[NUM_LEDS];
// Efectele folosesc leds; luminozitatea se aplica doar copiei trimise benzii.
// Astfel, LED-ul de stare ramane vizibil si la luminozitatea benzii 0%.
CRGB stripOutput[NUM_LEDS];
uint32_t frame = 0;
uint32_t lastFrameAt = 0;
uint32_t effectStartedAt = 0;
bool lightsStartAnnounced = false;

bool effectSupportsColor(uint8_t effect) { return effect != 0 && effect != 5; }
CRGB chosenColor() { return CRGB(lights.color); }
CRGB effectColor(uint8_t hue) {
  return lights.useColor ? chosenColor() : CRGB(CHSV(hue, 255, 255));
}
void startEffect(uint8_t effect) {
  currentEffect = effect;
  frame = 0;
  effectStartedAt = millis();
  fill_solid(leds, NUM_LEDS, CRGB::Black);
}
void applyLightSettings(const LightSettings& next) {
  if (next.effect != lights.effect || next.autoCycle != lights.autoCycle ||
      (next.enabled && !lights.enabled)) startEffect(next.effect);
  lights = next;
  if (!lights.enabled) fill_solid(leds, NUM_LEDS, CRGB::Black);
  scheduleLightSave();
}
void renderEffect() {
  const uint8_t hue = static_cast<uint8_t>(frame);
  switch (currentEffect) {
    case 0:
      fill_rainbow(leds, NUM_LEDS, hue, 255 / NUM_LEDS + 1);
      break;
    case 1: {
      const uint16_t travel = frame % (2 * (NUM_LEDS - 1));
      const uint16_t pos = travel < NUM_LEDS ? travel : 2 * (NUM_LEDS - 1) - travel;
      fadeToBlackBy(leds, NUM_LEDS, 40);
      leds[pos] = effectColor(hue);
      break;
    }
    case 2:
      fadeToBlackBy(leds, NUM_LEDS, 15);
      leds[random16(NUM_LEDS)] += effectColor(random8());
      break;
    case 3:
      for (uint16_t i = 0; i < NUM_LEDS; ++i)
        leds[i] = ((i + frame / 3) % 3 == 0) ? effectColor(hue) : CRGB::Black;
      break;
    case 4: {
      CRGB color = lights.useColor ? chosenColor() : CRGB(CHSV(160, 200, 255));
      color.nscale8_video(beatsin8(12, 10, 255));
      fill_solid(leds, NUM_LEDS, color);
      break;
    }
    case 5: {
      static uint8_t heat[NUM_LEDS] = {};
      for (uint16_t i = 0; i < NUM_LEDS; ++i)
        heat[i] = qsub8(heat[i], random8(0, (55 * 10) / NUM_LEDS + 2));
      for (uint16_t k = NUM_LEDS - 1; k >= 2; --k)
        heat[k] = (heat[k - 1] + heat[k - 2] + heat[k - 2]) / 3;
      if (random8() < 120) {
        const uint8_t y = random8(7);
        heat[y] = qadd8(heat[y], random8(160, 255));
      }
      for (uint16_t i = 0; i < NUM_LEDS; ++i) leds[i] = HeatColor(heat[i]);
      break;
    }
    case 6:
      fill_solid(leds, NUM_LEDS, chosenColor());
      break;
    case 7: {
      const uint32_t step = frame / 3;
      fill_solid(leds, NUM_LEDS, CRGB::Black);
      fill_solid(leds, step % (NUM_LEDS + 1), effectColor((step / (NUM_LEDS + 1)) * 32));
      break;
    }
    case 8:
      fill_solid(leds, NUM_LEDS, CRGB::Black);
      leds[(frame / 3) % NUM_LEDS] = effectColor((frame / 3) * 4);
      break;
  }
}
void printHelp() {
  Serial.println(F("Comenzi: 0-8 = efect, a = auto, +/- = luminozitate, s = stinge, i = stare, h = ajutor"));
  for (uint8_t i = 0; i < EFFECT_COUNT; ++i) Serial.printf("%u = %s\n", i, effectNames[i]);
}
void handleSerial() {
  while (Serial.available()) {
    const char c = Serial.read();
    LightSettings next = lights;
    if (c >= '0' && c < '0' + EFFECT_COUNT) {
      next.effect = c - '0';
      next.autoCycle = false;
      next.enabled = true;
    } else if (c == 'a') {
      next.autoCycle = !next.autoCycle;
      if (next.autoCycle) next.enabled = true;
    } else if (c == '+' || c == '-') {
      next.brightness = c == '+' ? qadd8(next.brightness, 15) : qsub8(next.brightness, 15);
    } else if (c == 's') {
      next.enabled = false;
    } else {
      if (c == 'h') printHelp();
      if (c == 'i') {
        Serial.printf("Stare: pornit=%u, luminozitate=%u/255, efect=%u, culoare=#%06lX, auto=%u, driver=FastLED comun\n",
                      lights.enabled, lights.brightness, currentEffect,
                      static_cast<unsigned long>(lights.color), lights.autoCycle);
      }
      continue;
    }
    applyLightSettings(next);
    Serial.printf("Efect: %s, luminozitate: %u/255, pornit: %s, auto: %s\n",
                  effectNames[currentEffect], lights.brightness,
                  lights.enabled ? "DA" : "NU", lights.autoCycle ? "DA" : "NU");
  }
}
void setup() {
  Serial.begin(115200);
  delay(300);
  beginWebControl();  // Incarca setarile salvate inainte de initializarea LED-urilor.
  FastLED.addLeds<WS2812B, LED_PIN, GRB>(stripOutput, NUM_LEDS).setCorrection(TypicalLEDStrip);
  beginStatusLed();
  FastLED.setMaxPowerInVoltsAndMilliamps(5, MAX_MILLIAMPS);
  FastLED.setBrightness(255);
  FastLED.clear(true);
  startEffect(lights.effect);
  printHelp();
}
void loop() {
  handleWebControl();
  handleSerial();
  if (!lights.enabled || lights.brightness == 0) lightsStartAnnounced = false;
  const uint32_t now = millis();
  if (lights.enabled && lights.autoCycle && now - effectStartedAt >= 10000)
    startEffect((currentEffect + 1) % EFFECT_COUNT);
  if (now - lastFrameAt >= 20) {
    lastFrameAt = now;
    if (lights.enabled) renderEffect();
    else fill_solid(leds, NUM_LEDS, CRGB::Black);
    if (lights.enabled && !lightsStartAnnounced && lights.brightness > 0) {
      for (uint16_t i = 0; i < NUM_LEDS; ++i) {
        if (leds[i] != CRGB::Black) {
          notifyLightsStarted();
          lightsStartAnnounced = true;
          break;
        }
      }
    }
    handleStatusLed();
    for (uint16_t i = 0; i < NUM_LEDS; ++i) {
      stripOutput[i] = leds[i];
      stripOutput[i].nscale8(lights.brightness);
    }
    FastLED.show();
    if (lights.enabled) ++frame;
  }
  delay(1);
}
