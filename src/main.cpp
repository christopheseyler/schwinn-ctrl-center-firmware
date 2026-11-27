// Console de remplacement Schwinn 800IC (ex-IC8) : ESP32-S3 + écran tactile
// 3,5" en portrait. Tout démarre dans app::start() (src/app/esp_app.cpp).
#include <Arduino.h>

#include "app/esp_app.h"

void setup() {
  Serial.begin(115200);
  app::start();
}

void loop() { vTaskDelay(portMAX_DELAY); }
