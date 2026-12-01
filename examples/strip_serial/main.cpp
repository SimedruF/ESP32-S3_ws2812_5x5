/*
 * ESP32-S3 N16R8 + bandă WS2812B (75 LED) + sursă MEAN WELL RS-25-5
 * Exemplu PlatformIO (src/main.cpp) — biblioteca FastLED
 * Comenzi în Serial Monitor (115200): 0..5 efect, a auto, + / - luminozitate, h ajutor
 */
#include <Arduino.h>
#include <FastLED.h>

constexpr uint8_t  LED_PIN       = 5;
constexpr uint16_t NUM_LEDS      = 75;
constexpr uint32_t MAX_MILLIAMPS = 3000;   // limită de curent pentru bandă (sursa dă 5 A)

CRGB    leds[NUM_LEDS];
uint8_t brightness = 80;
uint8_t mode       = 0;
bool    autoCycle  = true;

// ---------- Efecte ----------
void modeRainbow() {
  static uint8_t hue = 0;
  fill_rainbow(leds, NUM_LEDS, hue, 255 / NUM_LEDS + 1);
  hue++;
}

void modeComet() {
  static int16_t pos = 0;
  static int8_t  dir = 1;
  static uint8_t hue = 0;
  fadeToBlackBy(leds, NUM_LEDS, 40);
  leds[pos] = CHSV(hue, 255, 255);
  pos += dir;
  if (pos <= 0 || pos >= NUM_LEDS - 1) {   // ricoșează la capete
    dir = -dir;
    hue += 32;
  }
}

void modeConfetti() {
  fadeToBlackBy(leds, NUM_LEDS, 15);
  leds[random16(NUM_LEDS)] += CHSV(random8(), 200, 255);
}

void modeChase() {
  static uint8_t step = 0, frame = 0, hue = 0;
  for (uint16_t i = 0; i < NUM_LEDS; i++)
    leds[i] = ((i + step) % 3 == 0) ? CRGB(CHSV(hue, 255, 255)) : CRGB::Black;
  if (++frame % 3 == 0) step++;
  hue++;
}

void modeBreathe() {
  uint8_t v = beatsin8(12, 10, 255);         // 12 „respirații” pe minut
  fill_solid(leds, NUM_LEDS, CHSV(160, 200, v));
}

// Foc (după ideea exemplului Fire2012 din FastLED)
void modeFire() {
  static uint8_t heat[NUM_LEDS];
  for (uint16_t i = 0; i < NUM_LEDS; i++)                       // răcire
    heat[i] = qsub8(heat[i], random8(0, (55 * 10) / NUM_LEDS + 2));
  for (uint16_t k = NUM_LEDS - 1; k >= 2; k--)                  // căldura urcă
    heat[k] = (heat[k - 1] + heat[k - 2] + heat[k - 2]) / 3;
  if (random8() < 120) {                                         // scântei noi
    uint8_t y = random8(7);
    heat[y] = qadd8(heat[y], random8(160, 255));
  }
  for (uint16_t j = 0; j < NUM_LEDS; j++) leds[j] = HeatColor(heat[j]);
}

using ModeFn = void (*)();
ModeFn      modes[]     = { modeRainbow, modeComet, modeConfetti, modeChase, modeBreathe, modeFire };
const char* modeNames[] = { "Curcubeu", "Cometa", "Confetti", "Teatru", "Respiratie", "Foc" };
constexpr uint8_t NUM_MODES = sizeof(modes) / sizeof(modes[0]);

// ---------- Comenzi seriale ----------
void printHelp() {
  Serial.println(F("Comenzi: 0-5 = efect, a = auto on/off, + / - = luminozitate, h = ajutor"));
}

void setMode(uint8_t m) {
  mode = m % NUM_MODES;
  FastLED.clear();
  Serial.printf("Efect %u: %s\n", mode, modeNames[mode]);
}

void handleSerial() {
  while (Serial.available()) {
    char c = Serial.read();
    if (c >= '0' && c < '0' + NUM_MODES) {
      autoCycle = false;
      setMode(c - '0');
    } else if (c == 'a') {
      autoCycle = !autoCycle;
      Serial.printf("Ciclare automata: %s\n", autoCycle ? "DA" : "NU");
    } else if (c == '+' || c == '-') {
      brightness = (c == '+') ? qadd8(brightness, 15) : qsub8(brightness, 15);
      FastLED.setBrightness(brightness);
      Serial.printf("Luminozitate: %u\n", brightness);
    } else if (c == 'h') {
      printHelp();
    }
  }
}

void setup() {
  Serial.begin(115200);
  delay(500);
  FastLED.addLeds<WS2812B, LED_PIN, GRB>(leds, NUM_LEDS).setCorrection(TypicalLEDStrip);
  FastLED.setMaxPowerInVoltsAndMilliamps(5, MAX_MILLIAMPS);
  FastLED.setBrightness(brightness);
  FastLED.clear(true);

  Serial.println(F("ESP32-S3 N16R8 + WS2812B x75 (FastLED)"));
  Serial.printf("Flash: %u MB, PSRAM: %u KB\n",
                (unsigned)(ESP.getFlashChipSize() / (1024 * 1024)), (unsigned)(ESP.getPsramSize() / 1024));
  printHelp();
}

void loop() {
  handleSerial();

  EVERY_N_MILLISECONDS(20) {                 // ~50 cadre pe secundă
    modes[mode]();
    FastLED.show();
  }

  EVERY_N_SECONDS(10) {
    if (autoCycle) setMode(mode + 1);
  }
}