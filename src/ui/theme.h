// Palette et polices de la charte graphique (resources/Screens.psd).
#pragma once

#include <cstdint>

#include "lvgl.h"
#include "ui/design_tokens.h"

namespace ui::theme {

// Couleurs relevées dans le PSD.
constexpr uint32_t kBackground = tokens::kBackground;                    // fond noir
constexpr uint32_t kLabel = tokens::session::cadence::label.color;       // libellés, unités : rouge
constexpr uint32_t kValue = tokens::session::cadence::value.color;       // valeurs : blanc
constexpr uint32_t kSplash = tokens::splash_screen::schwinn.color;       // splash : gris clair
constexpr uint32_t kStop = tokens::pause_stop::ellipse_1.color;          // bouton Stop : rouge
constexpr uint32_t kStopRing = 0xCCCCCC;                                 // anneau du bouton Stop
constexpr uint32_t kPanel = tokens::settings::background::settings_screen_bg.color;   // fond clair des réglages
constexpr uint32_t kIconBar = tokens::settings::background::settings_icones_bg.color; // barre d'icônes
constexpr uint32_t kIconOff = tokens::settings::icone_wifi.color;        // icône inactive
constexpr uint32_t kIconOn = tokens::settings::icone_bluetooth.color;    // icône active
constexpr uint32_t kIconBack = tokens::settings::icone_back.color;       // icône retour

// Compléments pour les écrans pas encore dessinés (même esprit).
constexpr uint32_t kButton = 0x1A1A1A;
constexpr uint32_t kButtonPressed = 0x333333;
constexpr uint32_t kDim = 0x8A8A8A;
constexpr uint32_t kDigitGhost = 0x3A3A3A; // « 8 » éteint sous les chiffres (effet afficheur LCD)
constexpr uint32_t kInk = 0x202020;        // texte sur fond clair
constexpr uint32_t kInRange = 0x2ECC40;    // consigne tenue
constexpr uint32_t kBelow = 0x3D9BFF;      // en dessous
constexpr uint32_t kAbove = 0xFF8C00;      // au-dessus

inline lv_color_t c(uint32_t rgb) { return lv_color_hex(rgb); }

// Polices générées les plus proches de la taille demandée (px).
const lv_font_t* digit(int size_px);
const lv_font_t* hemi(int size_px);
const lv_font_t* font(tokens::Family family, int size_px);
const lv_font_t* small();  // Montserrat 14
const lv_font_t* body();   // Montserrat 20

// Écran noir sans défilement ni bordure.
void screenStyle(lv_obj_t* scr, uint32_t bg = kBackground);
// Conteneur transparent sans marge, sans bordure et sans défilement.
lv_obj_t* plainBox(lv_obj_t* parent);

}  // namespace ui::theme
