// Textes placés au pixel près sur les boîtes du PSD.
//
// Le PSD donne la boîte des pixels visibles de chaque texte. LVGL place un
// label par sa boîte de ligne. TokenLabel mesure l'encre réelle du texte
// (glyphes de la police) et décale le label pour que l'encre tombe dans la
// boîte de la maquette : alignée à gauche, à droite ou centrée, et calée en
// haut sur le texte de référence de la maquette (hauteur des chiffres ou des
// capitales), pour que la ligne ne bouge pas quand la valeur change.
//
// L'espacement des lettres est calé sur la largeur du texte de la maquette
// (Photoshop crénelle autrement que LVGL) et réutilisé pour les autres textes.
#pragma once

#include <cstdint>

#include "lvgl.h"
#include "ui/design_tokens.h"

namespace ui {

enum class HAlign : uint8_t { Left, Center, Right };

struct Ink {
  int32_t left = 0;    // depuis l'origine du label
  int32_t right = 0;
  int32_t top = 0;     // depuis le haut de la ligne
  int32_t bottom = 0;
  int32_t advance = 0;
};

// letter_space : espacement ajouté entre deux glyphes (px), comme le style LVGL.
Ink measureInk(const lv_font_t* font, const char* text, int32_t letter_space = 0);

class TokenLabel {
 public:
  // font / color : par défaut, ceux du jeton.
  lv_obj_t* create(lv_obj_t* parent, const tokens::Token& tok, HAlign align,
                   const lv_font_t* font = nullptr, int64_t color = -1);
  void set(const char* text);
  void setColor(uint32_t rgb);
  void show(bool visible);
  lv_obj_t* obj() const { return label_; }

 private:
  lv_obj_t* label_ = nullptr;
  const tokens::Token* tok_ = nullptr;
  const lv_font_t* font_ = nullptr;
  HAlign align_ = HAlign::Left;
  int32_t y_ = 0;
  int32_t letter_space_ = 0;
  char text_[32] = {};
};

// Afficheur à segments, pour les valeurs en police Digit.
//
// Chaque caractère du texte de la maquette donne une case fixe, avec dessous
// un « 8 » éteint (gris, kDigitGhost) ; les « : » restent des « : ». La
// valeur est alignée à droite sur les cases, chaque caractère centré dans la
// sienne : les chiffres ne bougent plus quand la valeur change, et l'ensemble
// imite un afficheur LCD (segments allumés en blanc sur segments éteints).
// Une valeur plus longue que la maquette déborde à gauche, sans case éteinte.
class SegmentLabel {
 public:
  void create(lv_obj_t* parent, const tokens::Token& tok);
  void set(const char* text);
  void show(bool visible);
  // Opacité des segments allumés (clignotement) ; les « 8 » éteints restent.
  void setLitOpa(lv_opa_t opa);

 private:
  static constexpr int kMaxCells = 8;
  static constexpr int kOverflow = 2;  // cases de débordement à gauche

  struct Cell {
    lv_obj_t* label = nullptr;
    int32_t x = 0;    // début de la case (origine du glyphe)
    int32_t adv = 0;  // largeur de la case
    char ch = 0;
  };

  void place(Cell& c, char ch);

  const lv_font_t* font_ = nullptr;
  lv_obj_t* ghost_ = nullptr;
  Cell cells_[kOverflow + kMaxCells];
  int cells_n_ = 0;  // cases de la maquette (sans le débordement)
  int32_t y_ = 0;
  bool visible_ = true;
  char text_[kOverflow + kMaxCells + 1] = {};
};

}  // namespace ui
