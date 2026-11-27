#include "ui/theme.h"

#include <cstdlib>

#include "ui/fonts/fonts.h"

namespace ui::theme {

namespace {

struct Sized {
  int size;
  const lv_font_t* font;
};

const lv_font_t* nearest(const Sized* list, size_t n, int size) {
  const lv_font_t* best = list[0].font;
  int best_d = 1 << 30;
  for (size_t i = 0; i < n; ++i) {
    const int d = std::abs(list[i].size - size);
    if (d < best_d) {
      best_d = d;
      best = list[i].font;
    }
  }
  return best;
}

}  // namespace

const lv_font_t* digit(int size_px) {
  static const Sized list[] = {{36, &font_digit_36}, {55, &font_digit_55}, {100, &font_digit_100}};
  return nearest(list, sizeof list / sizeof list[0], size_px);
}

const lv_font_t* hemi(int size_px) {
#if IC800_HAS_HEMIHEAD
  static const Sized list[] = {
      {24, &font_hemi_24}, {30, &font_hemi_30}, {36, &font_hemi_36},
      {60, &font_hemi_60}, {100, &font_hemi_100}};
#else
  static const Sized list[] = {{20, &lv_font_montserrat_20},
                               {28, &lv_font_montserrat_28},
                               {48, &lv_font_montserrat_48}};
#endif
  return nearest(list, sizeof list / sizeof list[0], size_px);
}

const lv_font_t* font(tokens::Family family, int size_px) {
  switch (family) {
    case tokens::Family::Digit:
      return digit(size_px);
    case tokens::Family::Hemi:
      return hemi(size_px);
    default:
      return body();
  }
}

const lv_font_t* small() { return &lv_font_montserrat_14; }
const lv_font_t* body() { return &lv_font_montserrat_20; }

void screenStyle(lv_obj_t* scr, uint32_t bg) {
  lv_obj_set_style_bg_color(scr, c(bg), 0);
  lv_obj_set_style_bg_opa(scr, LV_OPA_COVER, 0);
  lv_obj_set_style_pad_all(scr, 0, 0);
  lv_obj_set_style_border_width(scr, 0, 0);
  lv_obj_set_scrollable(scr, false);
}

lv_obj_t* plainBox(lv_obj_t* parent) {
  lv_obj_t* o = lv_obj_create(parent);
  lv_obj_set_style_bg_opa(o, LV_OPA_TRANSP, 0);
  lv_obj_set_style_border_width(o, 0, 0);
  lv_obj_set_style_pad_all(o, 0, 0);
  lv_obj_set_style_radius(o, 0, 0);
  lv_obj_set_scrollable(o, false);
  return o;
}

}  // namespace ui::theme
