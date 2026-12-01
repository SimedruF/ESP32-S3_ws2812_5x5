#pragma once
#include <Arduino.h>

// Valorile hardware existente in proiect sunt pastrate.
constexpr uint8_t LED_PIN = 5;
constexpr uint16_t NUM_LEDS = 75;
constexpr uint32_t MAX_MILLIAMPS = 3000;
constexpr uint8_t EFFECT_COUNT = 9;

struct LightSettings {
  uint8_t effect = 0;
  uint8_t brightness = 80;
  uint32_t color = 0xFFAA22;
  bool useColor = false;
  bool enabled = true;
  bool autoCycle = true;
};

extern LightSettings lights;
extern uint8_t currentEffect;
extern const char* const effectNames[EFFECT_COUNT];
bool effectSupportsColor(uint8_t effect);
void applyLightSettings(const LightSettings& next);
void scheduleLightSave();
void beginWebControl();
void handleWebControl();
