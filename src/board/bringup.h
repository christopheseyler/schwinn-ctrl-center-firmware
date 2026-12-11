// Mise en route de la carte Waveshare (phase 1).
//
//  - report() : rapport de démarrage sur le port série (puce, flash, PSRAM,
//    périphériques du bus I2C, rails de l'AXP2101). Appelé à chaque démarrage,
//    après displayInit() (le bus I2C de la carte est alors initialisé).
//  - displayTest() : écran de test plein écran, sans LVGL, pour régler la
//    rotation, les couleurs (invert / rgb_order) et les bornes du tactile.
//    Ne rend jamais la main. Environnement PlatformIO « waveshare35_test ».
#pragma once

namespace board::bringup {

void report();

[[noreturn]] void displayTest();

}  // namespace board::bringup
