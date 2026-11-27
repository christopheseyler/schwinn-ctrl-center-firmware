// Généré par tools/psd_export.py depuis resources/Screens.psd : ne pas modifier à la main.
// Boîtes (x, y, largeur, hauteur) en px écran : pixels visibles pour un texte, calque entier sinon.
#pragma once

#include <cstdint>

namespace ui::tokens {

enum class Family : uint8_t { None, Digit, Hemi };

struct Token {
  int16_t x, y, w, h;
  uint32_t color;     // 0xRRGGBB
  Family family;
  int16_t size;       // taille de police dans le PSD (px), 0 si pas de texte
  const char* text;   // texte de la maquette, "" si pas de texte
};

constexpr uint32_t kBackground = 0x000000;

// Main Screen
namespace main_screen {
constexpr Token icone_back{9, 409, 56, 50, 0x636363, Family::None, 0, ""};
constexpr Token icone_update{7, 331, 61, 53, 0x171717, Family::None, 0, ""};
constexpr Token icone_calibration{9, 253, 57, 56, 0x171717, Family::None, 0, ""};
constexpr Token icone_wifi{7, 176, 61, 52, 0x171717, Family::None, 0, ""};
constexpr Token icone_bluetooth{10, 90, 55, 60, 0xFF0000, Family::None, 0, ""};
constexpr Token icone_profile_off{9, 9, 55, 60, 0x171717, Family::None, 0, ""};
namespace background {
constexpr Token settings_screen_bg{80, 0, 240, 480, 0xEBEBEB, Family::None, 0, ""};
constexpr Token settings_icones_bg{0, 0, 80, 480, 0x212121, Family::None, 0, ""};
}  // namespace background
}  // namespace main_screen

// Settings
namespace settings {
constexpr Token icone_back{9, 409, 56, 50, 0x636363, Family::None, 0, ""};
constexpr Token icone_update{7, 331, 61, 53, 0x171717, Family::None, 0, ""};
constexpr Token icone_calibration{9, 253, 57, 56, 0x171717, Family::None, 0, ""};
constexpr Token icone_wifi{7, 176, 61, 52, 0x171717, Family::None, 0, ""};
constexpr Token icone_bluetooth{10, 90, 55, 60, 0xFF0000, Family::None, 0, ""};
constexpr Token icone_profile_off{9, 9, 55, 60, 0x171717, Family::None, 0, ""};
namespace background {
constexpr Token settings_screen_bg{80, 0, 240, 480, 0xEBEBEB, Family::None, 0, ""};
constexpr Token settings_icones_bg{0, 0, 80, 480, 0x212121, Family::None, 0, ""};
}  // namespace background
}  // namespace settings

// RPM Session - Session
namespace session {
namespace calories {
constexpr Token label{189, 384, 96, 17, 0xFF0000, Family::Hemi, 24, "Calories"};
constexpr Token value{12, 383, 163, 82, 0xFFFFFF, Family::Digit, 100, "800"};
constexpr Token unit{178, 418, 128, 43, 0xFF0000, Family::Hemi, 60, "kCal"};
}  // namespace calories
namespace heart_rate {
constexpr Token label{187, 277, 128, 16, 0xFF0000, Family::Hemi, 24, "Heart-Rate"};
constexpr Token value{47, 276, 128, 82, 0xFFFFFF, Family::Digit, 100, "100"};
constexpr Token unit{178, 313, 128, 41, 0xFF0000, Family::Hemi, 60, "BPM"};
}  // namespace heart_rate
namespace intensity {
constexpr Token label{189, 174, 105, 22, 0xFF0000, Family::Hemi, 24, "Intensity"};
constexpr Token value{46, 173, 128, 82, 0xFFFFFF, Family::Digit, 100, "100"};
constexpr Token unit{188, 206, 38, 43, 0xFF0000, Family::Hemi, 60, "%"};
}  // namespace intensity
namespace cadence {
constexpr Token label{191, 71, 102, 17, 0xFF0000, Family::Hemi, 24, "Cadence"};
constexpr Token value{51, 70, 124, 82, 0xFFFFFF, Family::Digit, 100, "125"};
constexpr Token unit{186, 106, 128, 41, 0xFF0000, Family::Hemi, 60, "RPM"};
}  // namespace cadence
namespace time {
constexpr Token value{101, 10, 206, 45, 0xFFFFFF, Family::Digit, 55, "00:45:33"};
constexpr Token label{38, 10, 54, 17, 0xFF0000, Family::Hemi, 24, "Time"};
}  // namespace time
}  // namespace session

// RPM Session - Pause-Stop
namespace pause_stop {
constexpr Token ellipse_1{79, 50, 162, 162, 0xFF0000, Family::None, 0, ""};
}  // namespace pause_stop

// Splash Screen
namespace splash_screen {
constexpr Token ic8{88, 244, 150, 68, 0xC8C8C8, Family::Hemi, 100, "IC8"};
constexpr Token schwinn{32, 171, 255, 43, 0xC8C8C8, Family::Hemi, 60, "Schwinn"};
}  // namespace splash_screen

}  // namespace ui::tokens
