#include "ui/widgets.h"

#include <cstdio>
#include <cstring>

#include "ui/design_tokens.h"
#include "ui/theme.h"
#include "ui/ui.h"

namespace ui {

lv_obj_t* bigButton(lv_obj_t* parent, const char* text, const lv_font_t* font, int32_t x,
                    int32_t y, int32_t w, int32_t h, lv_event_cb_t cb, void* user, uint32_t bg,
                    uint32_t fg) {
  lv_obj_t* b = lv_button_create(parent);
  lv_obj_set_pos(b, x, y);
  lv_obj_set_size(b, w, h);
  lv_obj_set_style_bg_color(b, theme::c(bg), 0);
  lv_obj_set_style_bg_color(b, theme::c(theme::kButtonPressed), LV_STATE_PRESSED);
  lv_obj_set_style_radius(b, 14, 0);
  lv_obj_set_style_shadow_width(b, 0, 0);
  lv_obj_set_style_border_width(b, 0, 0);
  lv_obj_t* l = lv_label_create(b);
  lv_label_set_text(l, text);
  lv_obj_set_style_text_font(l, font, 0);
  lv_obj_set_style_text_color(l, theme::c(fg), 0);
  lv_obj_set_style_text_align(l, LV_TEXT_ALIGN_CENTER, 0);
  lv_label_set_long_mode(l, LV_LABEL_LONG_MODE_WRAP);
  lv_obj_set_width(l, w - 24);
  lv_obj_center(l);
  if (cb) lv_obj_add_event_cb(b, cb, LV_EVENT_CLICKED, user);
  return b;
}

lv_obj_t* label(lv_obj_t* parent, const char* text, const lv_font_t* font, uint32_t color,
                int32_t x, int32_t y, int32_t w, lv_text_align_t align) {
  lv_obj_t* l = lv_label_create(parent);
  lv_label_set_text(l, text);
  lv_obj_set_style_text_font(l, font, 0);
  lv_obj_set_style_text_color(l, theme::c(color), 0);
  lv_obj_set_style_text_align(l, align, 0);
  if (w != LV_SIZE_CONTENT) {
    lv_obj_set_width(l, w);
    lv_label_set_long_mode(l, LV_LABEL_LONG_MODE_WRAP);
  }
  lv_obj_set_pos(l, x, y);
  return l;
}

// ------------------------------------------------------------------ StatusBar

void StatusBar::create(lv_obj_t* parent, const char* title, bool back, lv_event_cb_t on_back) {
  lv_obj_t* bar = theme::plainBox(parent);
  lv_obj_set_size(bar, 320, kHeight);
  lv_obj_set_pos(bar, 0, 0);
  int32_t x = 10;
  if (back) {
    lv_obj_t* b = lv_button_create(bar);
    lv_obj_set_size(b, 56, kHeight);
    lv_obj_set_pos(b, 0, 0);
    lv_obj_set_style_bg_opa(b, LV_OPA_TRANSP, 0);
    lv_obj_set_style_shadow_width(b, 0, 0);
    lv_obj_t* l = lv_label_create(b);
    lv_label_set_text(l, LV_SYMBOL_LEFT);
    lv_obj_set_style_text_color(l, theme::c(theme::kLabel), 0);
    lv_obj_set_style_text_font(l, theme::body(), 0);
    lv_obj_center(l);
    if (on_back) lv_obj_add_event_cb(b, on_back, LV_EVENT_CLICKED, nullptr);
    x = 52;
  }
  lv_obj_t* t = label(bar, title, theme::hemi(24), theme::kLabel, x, 6);
  (void)t;
  icons_ = label(bar, "", theme::body(), theme::kDim, 120, 7, 190, LV_TEXT_ALIGN_RIGHT);
  lv_label_set_recolor(icons_, true);
}

void StatusBar::update(const app::LiveData& d) {
  if (icons_ == nullptr) return;
  char buf[96];
  size_t n = 0;
  auto add = [&](const char* s) {
    const size_t len = std::strlen(s);
    if (n + len < sizeof buf) {
      std::memcpy(buf + n, s, len);
      n += len;
    }
  };
  if (!d.settings.power_calibrated) add("#FF8C00 " LV_SYMBOL_WARNING "#  ");
  if (d.ble.hr_connected) {
    char hr[32];
    std::snprintf(hr, sizeof hr, "#FF0000 %u# ", static_cast<unsigned>(d.sensors.hr_bpm));
    add(hr);
  }
  add(d.ble.n_centrals > 0 ? "#FF0000 " LV_SYMBOL_BLUETOOTH "# " : LV_SYMBOL_BLUETOOTH " ");
  if (d.wifi.state == app::WifiState::Connected) add("#FFFFFF " LV_SYMBOL_WIFI "#");
  buf[n] = 0;
  if (std::strcmp(buf, last_) != 0) {
    std::strncpy(last_, buf, sizeof last_ - 1);
    lv_label_set_text(icons_, buf);
  }
}

// ----------------------------------------------------------------- HoldButton

lv_obj_t* HoldButton::create(lv_obj_t* parent, const char* text, int32_t x, int32_t y,
                             int32_t diameter, uint32_t hold_ms, void (*on_done)(void*),
                             void* user) {
  hold_ms_ = hold_ms;
  on_done_ = on_done;
  user_ = user;
  root_ = theme::plainBox(parent);
  lv_obj_set_pos(root_, x, y);
  lv_obj_set_size(root_, diameter, diameter);
  lv_obj_set_clickable(root_, true);

  // Disque rouge et anneau gris, comme le calque « Ellipse 1 » du PSD.
  const int32_t ring = diameter / 16;
  disc_ = lv_obj_create(root_);
  lv_obj_set_size(disc_, diameter, diameter);
  lv_obj_center(disc_);
  lv_obj_set_style_radius(disc_, LV_RADIUS_CIRCLE, 0);
  lv_obj_set_style_bg_color(disc_, theme::c(theme::kStop), 0);
  lv_obj_set_style_border_color(disc_, theme::c(theme::kStopRing), 0);
  lv_obj_set_style_border_width(disc_, ring, 0);
  lv_obj_set_clickable(disc_, false);
  lv_obj_set_scrollable(disc_, false);

  // Arc de progression, posé sur l'anneau.
  arc_ = lv_arc_create(root_);
  lv_obj_set_size(arc_, diameter, diameter);
  lv_obj_center(arc_);
  lv_arc_set_rotation(arc_, 270);
  lv_arc_set_bg_angles(arc_, 0, 360);
  lv_arc_set_range(arc_, 0, 1000);
  lv_arc_set_value(arc_, 0);
  lv_obj_remove_style(arc_, nullptr, LV_PART_KNOB);
  lv_obj_set_style_arc_opa(arc_, LV_OPA_TRANSP, LV_PART_MAIN);
  lv_obj_set_style_arc_width(arc_, ring, LV_PART_INDICATOR);
  lv_obj_set_style_arc_color(arc_, theme::c(theme::kValue), LV_PART_INDICATOR);
  lv_obj_set_style_arc_rounded(arc_, true, LV_PART_INDICATOR);
  lv_obj_set_clickable(arc_, false);
  lv_obj_set_scrollable(arc_, false);

  lv_obj_t* l = lv_label_create(root_);
  lv_label_set_text(l, text);
  lv_obj_set_style_text_font(l, theme::hemi(36), 0);
  lv_obj_set_style_text_color(l, theme::c(theme::kValue), 0);
  lv_obj_center(l);

  lv_obj_add_event_cb(root_, onEvent, LV_EVENT_ALL, this);
  timer_ = lv_timer_create(onTimer, 20, this);  // arc fluide (50 i/s)
  return root_;
}

void HoldButton::onEvent(lv_event_t* e) {
  auto* self = static_cast<HoldButton*>(lv_event_get_user_data(e));
  const lv_event_code_t code = lv_event_get_code(e);
  if (code == LV_EVENT_PRESSED) {
    self->pressed_ = true;
    self->done_ = false;
    self->pressed_at_ = lv_tick_get();
  } else if (code == LV_EVENT_DELETE) {
    if (self->timer_) lv_timer_delete(self->timer_);
    self->timer_ = nullptr;
    self->root_ = nullptr;
  } else if (code == LV_EVENT_RELEASED || code == LV_EVENT_PRESS_LOST) {
    self->pressed_ = false;
    if (!self->done_) {
      self->progress_ = 0.0f;
      lv_arc_set_value(self->arc_, 0);
    }
  }
}

void HoldButton::onTimer(lv_timer_t* t) {
  static_cast<HoldButton*>(lv_timer_get_user_data(t))->tick();
}

void HoldButton::tick() {
  if (root_ == nullptr || !pressed_ || done_) return;
  const uint32_t held = lv_tick_elaps(pressed_at_);
  progress_ = held >= hold_ms_ ? 1.0f : static_cast<float>(held) / hold_ms_;
  lv_arc_set_value(arc_, static_cast<int32_t>(progress_ * 1000));
  if (progress_ >= 1.0f) {
    done_ = true;
    lv_obj_set_style_bg_color(disc_, theme::c(theme::kValue), 0);  // flash
    if (on_done_) on_done_(user_);
  }
}

// ------------------------------------------------------------- ControlOverlay

namespace {

constexpr int32_t kPanelH = 480;
constexpr uint32_t kSlideMs = 220;

lv_obj_t* roundButton(lv_obj_t* parent, int32_t x, int32_t y, int32_t d, lv_event_cb_t cb,
                      void* user) {
  lv_obj_t* b = lv_button_create(parent);
  lv_obj_set_pos(b, x, y);
  lv_obj_set_size(b, d, d);
  lv_obj_set_style_radius(b, LV_RADIUS_CIRCLE, 0);
  lv_obj_set_style_bg_color(b, theme::c(theme::kButton), 0);
  lv_obj_set_style_bg_color(b, theme::c(theme::kButtonPressed), LV_STATE_PRESSED);
  lv_obj_set_style_border_color(b, theme::c(theme::kStopRing), 0);
  lv_obj_set_style_border_width(b, d / 16, 0);
  lv_obj_set_style_shadow_width(b, 0, 0);
  lv_obj_add_event_cb(b, cb, LV_EVENT_CLICKED, user);
  return b;
}

}  // namespace

void ControlOverlay::create(lv_obj_t* scr, bool with_skip) {
  panel_ = theme::plainBox(scr);
  lv_obj_set_size(panel_, 320, kPanelH);
  lv_obj_set_pos(panel_, 0, -kPanelH);
  lv_obj_set_style_bg_color(panel_, theme::c(theme::kBackground), 0);
  lv_obj_set_style_bg_opa(panel_, LV_OPA_80, 0);
  lv_obj_set_clickable(panel_, true);  // absorbe les tapotements
  lv_obj_set_hidden(panel_, true);

  // Stop : position et taille du disque « Ellipse 1 » du PSD.
  const tokens::Token& e = tokens::pause_stop::ellipse_1;
  stop_.create(panel_, "STOP", e.x, e.y, e.w, 4000, onStop, this);

  // Pause / Play, sous le Stop (pas encore dessiné dans le PSD).
  const int32_t d = with_skip ? 120 : 140;
  const int32_t y = e.y + e.h + 40;
  const int32_t x = with_skip ? 160 - d - 14 : 160 - d / 2;
  lv_obj_t* p = roundButton(panel_, x, y, d,
                            [](lv_event_t*) { send(app::Cmd::TogglePause); }, nullptr);
  pause_icon_ = lv_label_create(p);
  lv_obj_set_style_text_font(pause_icon_, &lv_font_montserrat_48, 0);
  lv_obj_set_style_text_color(pause_icon_, theme::c(theme::kValue), 0);
  lv_label_set_text(pause_icon_, LV_SYMBOL_PAUSE);
  lv_obj_center(pause_icon_);
  if (with_skip) {
    lv_obj_t* s = roundButton(panel_, 174, y, d, [](lv_event_t*) { send(app::Cmd::SkipBlock); },
                              nullptr);
    lv_obj_t* l = lv_label_create(s);
    lv_obj_set_style_text_font(l, &lv_font_montserrat_48, 0);
    lv_obj_set_style_text_color(l, theme::c(theme::kValue), 0);
    lv_label_set_text(l, LV_SYMBOL_NEXT);
    lv_obj_center(l);
  }
  label(panel_, "Hold STOP 4 s to end the session", theme::small(), theme::kDim, 0, y + d + 24,
        320, LV_TEXT_ALIGN_CENTER);
  label(panel_, LV_SYMBOL_UP "  swipe up to close", theme::small(), theme::kDim, 0, 448, 320,
        LV_TEXT_ALIGN_CENTER);

  lv_obj_add_event_cb(scr, onGesture, LV_EVENT_GESTURE, this);
}

void ControlOverlay::onGesture(lv_event_t* e) {
  auto* self = static_cast<ControlOverlay*>(lv_event_get_user_data(e));
  lv_indev_t* indev = lv_indev_active();
  if (indev == nullptr) return;
  const lv_dir_t dir = lv_indev_get_gesture_dir(indev);
  if (dir == LV_DIR_BOTTOM && !self->open_) {
    self->open();
    lv_indev_wait_release(indev);
  } else if (dir == LV_DIR_TOP && self->open_) {
    self->close();
    lv_indev_wait_release(indev);
  }
}

void ControlOverlay::onStop(void* user) {
  (void)user;
  send(app::Cmd::Stop);
  show(ScreenId::Summary);
}

void ControlOverlay::animateTo(int32_t y, bool hide_at_end) {
  lv_anim_t a;
  lv_anim_init(&a);
  lv_anim_set_var(&a, panel_);
  lv_anim_set_values(&a, lv_obj_get_y(panel_), y);
  lv_anim_set_duration(&a, kSlideMs);
  lv_anim_set_path_cb(&a, lv_anim_path_ease_out);
  lv_anim_set_exec_cb(&a, [](void* obj, int32_t v) { lv_obj_set_y(static_cast<lv_obj_t*>(obj), v); });
  if (hide_at_end) {
    lv_anim_set_user_data(&a, panel_);
    lv_anim_set_completed_cb(&a, [](lv_anim_t* an) {
      lv_obj_set_hidden(static_cast<lv_obj_t*>(lv_anim_get_user_data(an)), true);
    });
  }
  lv_anim_start(&a);
}

void ControlOverlay::open() {
  if (panel_ == nullptr) return;
  open_ = true;
  lv_obj_set_hidden(panel_, false);
  lv_obj_move_foreground(panel_);
  animateTo(0, false);
}

void ControlOverlay::close() {
  if (panel_ == nullptr) return;
  open_ = false;
  animateTo(-kPanelH, true);
}

void ControlOverlay::setPaused(bool paused) {
  if (pause_icon_ == nullptr || paused_ == static_cast<int>(paused)) return;
  paused_ = paused;
  lv_label_set_text(pause_icon_, paused ? LV_SYMBOL_PLAY : LV_SYMBOL_PAUSE);
}

}  // namespace ui
