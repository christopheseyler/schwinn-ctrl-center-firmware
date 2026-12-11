// RPM Session : écran prêt (pas encore dessiné : provisoire) et écran de séance
// (PSD « RPM Session / Session »), avec le volet de commandes ouvert par un
// balayage vers le bas. La page des graphiques a été retirée : trop lente à
// redessiner sur la carte (bus SPI de l'écran).
#include <cstdio>

#include "format.h"
#include "ui/text.h"
#include "ui/theme.h"
#include "ui/ui.h"
#include "ui/widgets.h"

namespace ui {

namespace {

using ic800::formatCountdown;
using ic800::formatHms;
using ic800::formatValue;

namespace S = tokens::session;

// Bouton rond rouge à anneau gris, dans le style du disque Stop du PSD.
lv_obj_t* discButton(lv_obj_t* parent, const char* text, int32_t x, int32_t y, int32_t d,
                     lv_event_cb_t cb) {
  lv_obj_t* b = lv_button_create(parent);
  lv_obj_set_pos(b, x, y);
  lv_obj_set_size(b, d, d);
  lv_obj_set_style_radius(b, LV_RADIUS_CIRCLE, 0);
  lv_obj_set_style_bg_color(b, theme::c(theme::kStop), 0);
  lv_obj_set_style_bg_color(b, theme::c(0xB00000), LV_STATE_PRESSED);
  lv_obj_set_style_border_color(b, theme::c(theme::kStopRing), 0);
  lv_obj_set_style_border_width(b, d / 16, 0);
  lv_obj_set_style_shadow_width(b, 0, 0);
  lv_obj_t* l = lv_label_create(b);
  lv_label_set_text(l, text);
  lv_obj_set_style_text_font(l, theme::hemi(36), 0);
  lv_obj_set_style_text_color(l, theme::c(theme::kValue), 0);
  lv_obj_center(l);
  lv_obj_add_event_cb(b, cb, LV_EVENT_CLICKED, nullptr);
  return b;
}

// Ligne « libellé / valeur / unité » du PSD.
struct Row {
  TokenLabel label, unit;
  SegmentLabel value;
  void create(lv_obj_t* parent, const tokens::Token& l, const tokens::Token& v,
              const tokens::Token& u) {
    label.create(parent, l, HAlign::Left);
    value.create(parent, v);
    unit.create(parent, u, HAlign::Left);
  }
  void show(bool on) {
    label.show(on);
    value.show(on);
    unit.show(on);
  }
};

void intensityText(const app::LiveData& d, char* buf, size_t cap) {
  if (d.sensors.intensity_pct < 0.0f) {
    std::snprintf(buf, cap, "--");
  } else {
    std::snprintf(buf, cap, "%d", d.sensors.intensity_shown);
  }
}

// ------------------------------------------------------------------- prêt

class RpmReadyScreen : public Screen {
 public:
  void build(lv_obj_t* scr) override {
    send(app::Cmd::PrepareFree);
    bar_.create(scr, "RPM Session", true, [](lv_event_t*) {
      send(app::Cmd::CloseSession);
      show(ScreenId::Home);
    });
    cadence_.create(scr, S::cadence::label, S::cadence::value, S::cadence::unit);
    intensity_.create(scr, S::intensity::label, S::intensity::value, S::intensity::unit);
    discButton(scr, "START", 90, 296, 140, [](lv_event_t*) {
      send(app::Cmd::Start);
      show(ScreenId::Session);
    });
    label(scr, "The timer starts with the first pedal stroke", theme::small(), theme::kDim, 0,
          452, 320, LV_TEXT_ALIGN_CENTER);
  }

  void update(const app::LiveData& d) override {
    bar_.update(d);
    char buf[16];
    formatValue(d.sensors.cadence_rpm, 0, true, buf, sizeof buf);
    cadence_.value.set(buf);
    intensityText(d, buf, sizeof buf);
    intensity_.value.set(buf);
  }

 private:
  StatusBar bar_;
  Row cadence_, intensity_;
};

// ---------------------------------------------------------------- séance

class RpmSessionScreen : public Screen {
 public:
  void build(lv_obj_t* scr) override {
    time_label_.create(scr, S::time::label, HAlign::Left);
    time_.create(scr, S::time::value);
    cadence_.create(scr, S::cadence::label, S::cadence::value, S::cadence::unit);
    intensity_.create(scr, S::intensity::label, S::intensity::value, S::intensity::unit);
    hr_.create(scr, S::heart_rate::label, S::heart_rate::value, S::heart_rate::unit);
    kcal_.create(scr, S::calories::label, S::calories::value, S::calories::unit);

    overlay_.create(scr, false);
  }

  void update(const app::LiveData& d) override {
    const app::SessionData& s = d.session;
    if (s.state == ic800::SessionState::Finished) {
      if (!leaving_) show(ScreenId::Summary);
      leaving_ = true;
      return;
    }
    char buf[16];
    formatHms(s.elapsed_s, buf, sizeof buf);
    time_.set(buf);
    const bool stopped = s.state == ic800::SessionState::Paused || s.auto_paused || !s.started;
    time_.setLitOpa(stopped && (lv_tick_get() / 500) % 2 ? LV_OPA_30 : LV_OPA_COVER);

    formatValue(d.sensors.cadence_rpm, 0, true, buf, sizeof buf);
    cadence_.value.set(buf);
    intensityText(d, buf, sizeof buf);
    intensity_.value.set(buf);
    hr_.show(d.ble.hr_connected);
    formatValue(d.sensors.hr_bpm, 0, d.sensors.hr_bpm > 0, buf, sizeof buf);
    hr_.value.set(buf);
    formatValue(s.kcal, 0, true, buf, sizeof buf);
    kcal_.value.set(buf);
    overlay_.setPaused(s.state == ic800::SessionState::Paused);
  }

 private:
  TokenLabel time_label_;
  SegmentLabel time_;
  Row cadence_, intensity_, hr_, kcal_;
  ControlOverlay overlay_;
  bool leaving_ = false;
};

}  // namespace

std::unique_ptr<Screen> makeRpmReady() { return std::make_unique<RpmReadyScreen>(); }

std::unique_ptr<Screen> makeRpmSession() { return std::make_unique<RpmSessionScreen>(); }

}  // namespace ui
