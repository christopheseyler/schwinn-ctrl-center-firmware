// Écran, tactile et LVGL sur la carte Waveshare.
#pragma once

#include <cstdint>

namespace board {

class Lgfx;

// Pilote LovyanGFX de l'écran (mise en route, diagnostics).
Lgfx& lcd();

// Reset de l'écran par l'extenseur, init LovyanGFX (rotation de
// display_config.h), affichage et pointeur LVGL, horloge LVGL.
bool displayInit();

// Luminosité du rétroéclairage, 0..100 %.
void setBrightness(uint8_t pct);

// Mise en veille : rétroéclairage réduit. Le premier toucher pendant la veille
// réveille l'écran sans être transmis à l'interface.
void setDimmed(bool dimmed, uint8_t normal_pct);
bool dimmed();
// Vrai si l'écran a été touché depuis le dernier appel (pour le réveil).
bool takeTouchActivity();

// Ampli audio (bips) via l'extenseur.
void setAmplifier(bool on);

}  // namespace board
