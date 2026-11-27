// Orientation de l'écran de la console Schwinn 800IC.
//
// La console est montée en portrait (320 x 480), avec le port USB-A de
// recharge de la carte d'interface en haut. La prise USB-C de la carte écran
// se retrouve donc en bas. Le matériel ne change pas : seule l'orientation de
// l'affichage et du tactile en dépend.
#pragma once

#include <cstdint>

namespace ic800::display {

// Résolution logique vue par LVGL, en portrait.
constexpr int32_t kWidth = 320;
constexpr int32_t kHeight = 480;

// Rotation LovyanGFX (setRotation, 0 à 3) appliquée à l'écran et au tactile.
// En portrait, seules 0 et 2 conviennent. Valeur provisoire, à confirmer à la
// mise en route de la carte (phase 1) : le haut de l'image doit être du côté
// opposé à la prise USB-C. Afficher une flèche « haut » et un point sous le
// doigt ; si l'image est à l'envers, passer à 2. Si le point ne suit pas le
// doigt, corriger les bornes du tactile dans la configuration LovyanGFX.
constexpr uint8_t kLcdRotation = 0;

}  // namespace ic800::display
