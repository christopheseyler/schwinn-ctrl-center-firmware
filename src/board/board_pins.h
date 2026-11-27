// Broches de la carte Waveshare ESP32-S3-Touch-LCD-3.5 (schéma Rev2.0, tableau
// des GPIO) et de la carte d'interface Schwinn800IC (connecteur J8).
#pragma once

namespace board {

// Écran ST7796 (SPI). CS n'est relié à aucun GPIO (tenu actif sur la carte) ;
// le reset passe par l'extenseur TCA9554 (EXIO1).
constexpr int kLcdSclk = 5;
constexpr int kLcdMosi = 1;
constexpr int kLcdMiso = 2;
constexpr int kLcdDc = 3;
constexpr int kLcdBacklight = 6;

// Bus I2C de la carte : tactile FT6336 (0x38), extenseur TCA9554 (0x20),
// AXP2101, RTC PCF85063, IMU QMI8658, codec ES8311.
constexpr int kI2cPort = 0;
constexpr int kI2cSda = 8;
constexpr int kI2cScl = 7;
constexpr int kTouchAddr = 0x38;
constexpr int kExpanderAddr = 0x20;
constexpr int kExpanderInt = 4;

// Sorties de l'extenseur TCA9554.
constexpr int kExioCamPwdn = 0;
constexpr int kExioLcdReset = 1;
constexpr int kExioTouchInt = 2;
constexpr int kExioAmpEnable = 7;  // ampli NS4150B (bips)

// Carte d'interface (J8).
constexpr int kSensorSda = 38;  // capteur d'angle du frein (AS5600), via l'adaptateur de niveaux
constexpr int kSensorScl = 39;
constexpr int kConsoleSda = 17;  // bus de la console d'origine (mode Y)
constexpr int kConsoleScl = 18;
constexpr int kReed = 47;        // capteur de vitesse (reed), actif à l'état bas

}  // namespace board
