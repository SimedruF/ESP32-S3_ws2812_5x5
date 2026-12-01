/*
 * ESP32-S3 + matrice WS2812B 5x5 — exemplu PlatformIO (src/main.cpp)
 * Biblioteca: FastLED
 * Control din Serial Monitor (115200):
 *   0..5  alege efectul (5 = drapelul României)
 *   a     pornește/oprește ciclarea automată
 *   +/-   luminozitate       h  ajutor
 */
#include <Arduino.h>
#include <FastLED.h>

constexpr uint8_t  LED_PIN       = 5;
constexpr uint8_t  MATRIX_W      = 5;
constexpr uint8_t  MATRIX_H      = 5;
constexpr uint16_t NUM_LEDS      = MATRIX_W * MATRIX_H;
constexpr bool     SERPENTINE    = false;   // true pentru cablare în zig-zag
constexpr uint32_t MAX_MILLIAMPS = 500;     // limită de curent (USB 2.0)

CRGB    leds[NUM_LEDS];
uint8_t brightness = 40;
uint8_t mode       = 5;             // drapelul României la pornire
bool    autoCycle  = false;

uint16_t XY(uint8_t x, uint8_t y) {
  if (SERPENTINE && (y & 1)) {
    return y * MATRIX_W + (MATRIX_W - 1 - x);
  }
  return y * MATRIX_W + x;
}

// ---------- Efecte ----------
void modeRomanianFlag() {
  // Cinci coloane: albastru, albastru, galben, roșu, roșu.
  for (uint8_t y = 0; y < MATRIX_H; y++) {
    for (uint8_t x = 0; x < MATRIX_W; x++) {
      leds[XY(x, y)] = x < 2 ? CRGB::Blue : (x == 2 ? CRGB::Yellow : CRGB::Red);
    }
  }
}

void modeRainbow() {
  static uint8_t hue = 0;
  for (uint8_t y = 0; y < MATRIX_H; y++)
    for (uint8_t x = 0; x < MATRIX_W; x++)
      leds[XY(x, y)] = CHSV(hue + (x + y) * 20, 255, 255);
  hue += 2;
}

void modeConfetti() {
  fadeToBlackBy(leds, NUM_LEDS, 30);
  leds[random16(NUM_LEDS)] += CHSV(random8(), 200, 255);
}

void modeRings() {
  static uint8_t t = 0;
  for (uint8_t y = 0; y < MATRIX_H; y++) {
    for (uint8_t x = 0; x < MATRIX_W; x++) {
      uint8_t d = max(abs(x - 2), abs(y - 2));       // „inelul” față de centru: 0..2
      leds[XY(x, y)] = CHSV((uint8_t)(t - d * 50), 255, 255);
    }
  }
  t += 3;
}

void modeBounce() {
  static int8_t px = 0, py = 1, vx = 1, vy = 1;
  static uint8_t hue = 0;
  fadeToBlackBy(leds, NUM_LEDS, 90);                  // lasă o „coadă”
  leds[XY(px, py)] = CHSV(hue, 255, 255);
  if (px + vx < 0 || px + vx >= MATRIX_W) vx = -vx;
  if (py + vy < 0 || py + vy >= MATRIX_H) vy = -vy;
  px += vx;
  py += vy;
  hue += 16;
}

const uint8_t SMILEY[MATRIX_H] = {
  0b01010,
  0b01010,
  0b00000,
  0b10001,
  0b01110
};

void modeSmiley() {
  static uint8_t hue = 0;
  fill_solid(leds, NUM_LEDS, CRGB::Black);
  for (uint8_t y = 0; y < MATRIX_H; y++)
    for (uint8_t x = 0; x < MATRIX_W; x++)
      if (SMILEY[y] & (1 << (MATRIX_W - 1 - x)))
        leds[XY(x, y)] = CHSV(hue, 255, 255);
  hue++;
}

using ModeFn = void (*)();
ModeFn      modes[]     = { modeRainbow, modeConfetti, modeRings, modeBounce, modeSmiley, modeRomanianFlag };
const char* modeNames[] = { "Curcubeu", "Confetti", "Inele", "Minge", "Smiley", "Drapelul Romaniei" };
constexpr uint8_t NUM_MODES = sizeof(modes) / sizeof(modes[0]);

// ---------- Comenzi seriale ----------
void printHelp() {
  Serial.println(F("Comenzi: 0-4 = efecte, 5 = drapelul Romaniei, a = auto on/off, + / - = luminozitate, h = ajutor"));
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
      Serial.printf("Ciclare automată: %s\n", autoCycle ? "DA" : "NU");
    } else if (c == '+') {
      brightness = qadd8(brightness, 10);             // adunare cu saturare la 255
      FastLED.setBrightness(brightness);
      Serial.printf("Luminozitate: %u\n", brightness);
    } else if (c == '-') {
      brightness = qsub8(brightness, 10);             // scădere cu saturare la 0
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
  FastLED.addLeds<WS2812B, LED_PIN, GRB>(leds, NUM_LEDS);
  FastLED.setMaxPowerInVoltsAndMilliamps(5, MAX_MILLIAMPS);
  FastLED.setBrightness(brightness);
  FastLED.clear(true);
  Serial.println(F("ESP32-S3 + WS2812 5x5 (FastLED)"));
  printHelp();
}

void loop() {
  handleSerial();

  EVERY_N_MILLISECONDS(40) {                          // ~25 cadre pe secundă
    modes[mode]();
    FastLED.show();
  }

  EVERY_N_SECONDS(8) {
    if (autoCycle) setMode(mode + 1);
  }
}
