#include <assert.h>
#include <stdint.h>
#include "status_led_logic.h"

int main() {
  const StatusRgb blue{0, 0, 32}, green{0, 32, 0}, red{32, 0, 0}, yellow{32, 32, 0}, off{0, 0, 0};
  StatusLedLogic led;
  assert(led.update(WifiIndicatorState::AccessPoint, 0) == blue);
  assert(led.update(WifiIndicatorState::Connected, 0) == green);
  assert(led.update(WifiIndicatorState::Error, 0) == red);
  assert(led.update(WifiIndicatorState::Connecting, 0) == blue);
  assert(led.update(WifiIndicatorState::Connecting, 400) == off);
  assert(led.update(WifiIndicatorState::Connecting, 800) == blue);
  led.lightsStarted(1000);
  assert(led.update(WifiIndicatorState::Connected, 1000) == yellow);
  assert(led.update(WifiIndicatorState::AccessPoint, 2499) == yellow);
  assert(led.update(WifiIndicatorState::Connected, 2500) == green);
  led.lightsStarted(3000);
  assert(led.update(WifiIndicatorState::Error, 3001) == red);
  assert(led.update(WifiIndicatorState::AccessPoint, 4500) == blue);
  // Confirmarea pornirii ramane corecta si la trecerea millis() prin zero.
  led.lightsStarted(UINT32_MAX - 1000);
  assert(led.update(WifiIndicatorState::Connected, 498) == yellow);
  assert(led.update(WifiIndicatorState::Connected, 499) == green);
  assert(led.update(WifiIndicatorState::Connected, UINT32_MAX - 1000) == green);
}
