#pragma once
#include "status_led_logic.h"

// Profilul esp32s3 foloseste GPIO48. Pentru DevKitC-1 v1.1 seteaza
// -DSTATUS_LED_PIN=38 in platformio.ini (GPIO-ul fizic, nu RGB_BUILTIN).
#ifndef STATUS_LED_PIN
#define STATUS_LED_PIN 48
#endif

void beginStatusLed();
void notifyLightsStarted();
void handleStatusLed();
WifiIndicatorState wifiIndicatorState();
