#include "ui/text.h"

#include <climits>
#include <cstring>

#include "ui/theme.h"

namespace ui {

Ink measureInk(const lv_font_t* font, const char* text, int32_t letter_space) {
  Ink ink;
  if (font == nullptr || text == nullptr || *text == 0) return ink;
  const int32_t line_h = lv_font_get_line_height(font);
  const int32_t base = line_h - font->base_line;  // y de la ligne de base depuis le haut
  int32_t x = 0;
  int32_t left = INT32_MAX, right = INT32_MIN, top = INT32_MAX, bottom = INT32_MIN;
  for (const char* p = text; *p; ++p) {
    const uint32_t letter = static_cast<uint8_t>(*p);
    const uint32_t next = static_cast<uint8_t>(p[1]);
    lv_font_glyph_dsc_t g;
    if (!lv_font_get_glyph_dsc(font, &g, letter, next)) continue;
    if (g.box_w > 0 && g.box_h > 0) {
      left = LV_MIN(left, x + g.ofs_x);
      right = LV_MAX(right, x + g.ofs_x + g.box_w);
      top = LV_MIN(top, base - (g.ofs_y + g.box_h));
      bottom = LV_MAX(bottom, base - g.ofs_y);
    }
    x += g.adv_w;
    if (p[1]) x += letter_space;
  }
  ink.advance = x;
  if (left == INT32_MAX) return ink;
  ink.left = left;
  ink.right = right;
  ink.top = top;
  ink.bottom = bottom;
  return ink;
}

lv_obj_t* TokenLabel::create(lv_obj_t* parent, const tokens::Token& tok, HAlign align,
                             const lv_font_t* font, int64_t color) {
  tok_ = &tok;
  align_ = align;
  font_ = font ? font : theme::font(tok.family, tok.size);
  label_ = lv_label_create(parent);
  lv_obj_set_style_text_font(label_, font_, 0);
  lv_obj_set_style_text_color(label_, theme::c(color >= 0 ? static_cast<uint32_t>(color) : tok.color), 0);
  lv_obj_set_style_pad_all(label_, 0, 0);
  lv_label_set_long_mode(label_, LV_LABEL_LONG_MODE_CLIP);
  // Calage sur le texte de la maquette : vertical (haut de l'encre) et
  // espacement des lettres (largeur de l'encre).
  const char* ref_text = tok.text[0] ? tok.text : "0";
  const Ink ref = measureInk(font_, ref_text);
  const int32_t gaps = static_cast<int32_t>(std::strlen(ref_text)) - 1;
  if (font == nullptr && gaps > 0 && tok.w > 0) {
    const int32_t diff = tok.w - (ref.right - ref.left);
    letter_space_ = LV_CLAMP(-8, (diff + (diff >= 0 ? gaps / 2 : -gaps / 2)) / gaps, 8);
    lv_obj_set_style_text_letter_space(label_, letter_space_, 0);
  }
  y_ = tok.y - ref.top;
  set(tok.text);
  return label_;
}

void TokenLabel::set(const char* text) {
  if (label_ == nullptr || text == nullptr) return;
  if (std::strncmp(text, text_, sizeof text_) == 0 && text_[0] != 0) return;
  std::strncpy(text_, text, sizeof text_ - 1);
  lv_label_set_text(label_, text_);
  const Ink ink = measureInk(font_, text_, letter_space_);
  int32_t x;
  // Texte identique à la maquette : encre centrée dans la boîte du PSD (l'écart
  // d'arrondi de l'espacement se répartit des deux côtés).
  const HAlign align = std::strcmp(text_, tok_->text) == 0 ? HAlign::Center : align_;
  switch (align) {
    case HAlign::Right:
      x = tok_->x + tok_->w - ink.right;
      break;
    case HAlign::Center:
      x = tok_->x + tok_->w / 2 - (ink.left + ink.right) / 2;
      break;
    default:
      x = tok_->x - ink.left;
      break;
  }
  // Polices italiques : l'encre déborde de la chasse (à droite du dernier
  // glyphe, parfois à gauche du premier). LVGL coupe le texte au cadre du
  // label : on l'élargit d'autant, avec une marge à gauche si besoin.
  const int32_t pad_left = ink.left < 0 ? -ink.left : 0;
  lv_obj_set_style_pad_left(label_, pad_left, 0);
  lv_obj_set_size(label_, pad_left + LV_MAX(ink.advance, ink.right) + 2,
                  lv_font_get_line_height(font_));
  lv_obj_set_pos(label_, x - pad_left, y_);
}

// ---------------------------------------------------------------------------
// SegmentLabel

namespace {

int32_t glyphAdvance(const lv_font_t* font, char ch) {
  lv_font_glyph_dsc_t g;
  if (!lv_font_get_glyph_dsc(font, &g, static_cast<uint8_t>(ch), 0)) return 0;
  return g.adv_w;
}

// Label d'un ou plusieurs caractères dont l'origine est en x : cadre élargi à
// l'encre qui déborde de la chasse (police italique), comme TokenLabel.
void placeText(lv_obj_t* label, const lv_font_t* font, const char* text, int32_t letter_space,
               int32_t x, int32_t y) {
  const Ink ink = measureInk(font, text, letter_space);
  const int32_t pad_left = ink.left < 0 ? -ink.left : 0;
  lv_obj_set_style_pad_left(label, pad_left, 0);
  lv_obj_set_size(label, pad_left + LV_MAX(ink.advance, ink.right) + 2,
                  lv_font_get_line_height(font));
  lv_obj_set_pos(label, x - pad_left, y);
}

lv_obj_t* digitLabel(lv_obj_t* parent, const lv_font_t* font, uint32_t color) {
  lv_obj_t* l = lv_label_create(parent);
  lv_obj_set_style_text_font(l, font, 0);
  lv_obj_set_style_text_color(l, theme::c(color), 0);
  lv_obj_set_style_pad_all(l, 0, 0);
  lv_label_set_long_mode(l, LV_LABEL_LONG_MODE_CLIP);
  return l;
}

}  // namespace

void SegmentLabel::create(lv_obj_t* parent, const tokens::Token& tok) {
  font_ = theme::font(tok.family, tok.size);
  const char* ref = tok.text[0] ? tok.text : "888";
  cells_n_ = LV_MIN(static_cast<int>(std::strlen(ref)), kMaxCells);

  // Motif des segments éteints : chiffres -> « 8 », le reste tel quel.
  char pattern[kMaxCells + 1] = {};
  for (int i = 0; i < cells_n_; ++i) {
    pattern[i] = (ref[i] >= '0' && ref[i] <= '9') ? '8' : ref[i];
  }

  // Espacement des lettres calé sur la largeur de la maquette, comme TokenLabel.
  int32_t letter_space = 0;
  const Ink ref_ink = measureInk(font_, ref);
  if (cells_n_ > 1 && tok.w > 0) {
    const int32_t gaps = cells_n_ - 1;
    const int32_t diff = tok.w - (ref_ink.right - ref_ink.left);
    letter_space = LV_CLAMP(-8, (diff + (diff >= 0 ? gaps / 2 : -gaps / 2)) / gaps, 8);
  }
  // Origine : le texte de la maquette, posé dans les cases, tombe dans sa boîte.
  const Ink ink = measureInk(font_, ref, letter_space);
  const int32_t x0 = tok.x - ink.left;
  y_ = tok.y - ref_ink.top;

  // Cases de la maquette, puis cases de débordement à gauche (chasse d'un chiffre).
  int32_t x = x0;
  for (int i = 0; i < cells_n_; ++i) {
    Cell& c = cells_[kOverflow + i];
    c.x = x;
    c.adv = glyphAdvance(font_, pattern[i]);
    x += c.adv + letter_space;
  }
  const int32_t digit_adv = glyphAdvance(font_, '8');
  for (int i = kOverflow - 1; i >= 0; --i) {
    cells_[i].adv = digit_adv;
    cells_[i].x = cells_[i + 1].x - digit_adv - letter_space;
  }

  ghost_ = digitLabel(parent, font_, theme::kDigitGhost);
  lv_obj_set_style_text_letter_space(ghost_, letter_space, 0);
  lv_label_set_text(ghost_, pattern);
  placeText(ghost_, font_, pattern, letter_space, x0, y_);

  for (Cell& c : cells_) {
    c.label = digitLabel(parent, font_, tok.color);
    lv_obj_set_hidden(c.label, true);
  }
  set(tok.text);
}

void SegmentLabel::place(Cell& c, char ch) {
  if (c.ch == ch) return;
  c.ch = ch;
  if (ch == 0 || ch == ' ') {
    lv_obj_set_hidden(c.label, true);
    return;
  }
  const char s[2] = {ch, 0};
  lv_label_set_text(c.label, s);
  // Caractère centré dans sa case (« - » est plus étroit qu'un chiffre).
  const int32_t x = c.x + (c.adv - glyphAdvance(font_, ch)) / 2;
  placeText(c.label, font_, s, 0, x, y_);
  lv_obj_set_hidden(c.label, !visible_);
}

void SegmentLabel::set(const char* text) {
  if (ghost_ == nullptr || text == nullptr) return;
  if (std::strncmp(text, text_, sizeof text_) == 0 && text_[0] != 0) return;
  std::strncpy(text_, text, sizeof text_ - 1);
  const int total = kOverflow + cells_n_;
  const int n = LV_MIN(static_cast<int>(std::strlen(text_)), total);
  const char* tail = text_ + std::strlen(text_) - n;  // garde les derniers caractères
  for (int i = 0; i < total; ++i) {
    const int k = i - (total - n);
    place(cells_[i], k >= 0 ? tail[k] : 0);
  }
}

void SegmentLabel::show(bool visible) {
  if (ghost_ == nullptr) return;
  visible_ = visible;
  lv_obj_set_hidden(ghost_, !visible);
  for (Cell& c : cells_) {
    lv_obj_set_hidden(c.label, !visible || c.ch == 0 || c.ch == ' ');
  }
}

void SegmentLabel::setLitOpa(lv_opa_t opa) {
  for (Cell& c : cells_) {
    if (c.label) lv_obj_set_style_text_opa(c.label, opa, 0);
  }
}

void TokenLabel::setColor(uint32_t rgb) {
  if (label_) lv_obj_set_style_text_color(label_, theme::c(rgb), 0);
}

void TokenLabel::show(bool visible) {
  if (label_) lv_obj_set_hidden(label_, !visible);
}

}  // namespace ui
