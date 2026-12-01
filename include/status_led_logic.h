#pragma once
#include <stdint.h>

enum class WifiIndicatorState { AccessPoint, Connecting, Connected, Error };

struct StatusRgb {
  uint8_t red, green, blue;
  bool operator==(const StatusRgb& other) const {
    return red == other.red && green == other.green && blue == other.blue;
  }
};

// Logica fara dependente hardware, verificabila si pe calculator.
class StatusLedLogic {
public:
  void lightsStarted(uint32_t now) { pulseAt = now; pulseActive = true; }
  StatusRgb update(WifiIndicatorState wifi, uint32_t now) {
    if (pulseActive && static_cast<uint32_t>(now - pulseAt) >= 1500) pulseActive = false;
    // O eroare de conectare are prioritate fata de confirmarea aprinderii.
    if (wifi == WifiIndicatorState::Error) return {32, 0, 0};
    if (pulseActive) return {32, 32, 0};
    if (wifi == WifiIndicatorState::Connected) return {0, 32, 0};
    if (wifi == WifiIndicatorState::Connecting && (now / 400) % 2) return {0, 0, 0};
    return {0, 0, 32};
  }
private:
  bool pulseActive = false;
  uint32_t pulseAt = 0;
};
