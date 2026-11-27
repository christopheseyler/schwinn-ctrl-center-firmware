// RPM Session : écran prêt (pas encore dessiné : provisoire), écran de séance
// (PSD « RPM Session / Session ») et page des graphiques, avec le volet de
// commandes ouvert par un balayage vers le bas.
#include <algorithm>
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
  TokenLabel label, value, unit;
  void create(lv_obj_t* parent, const tokens::Token& l, const tokens::Token& v,
              const tokens::Token& u) {
    label.create(parent, l, HAlign::Left);
    value.create(parent, v, HAlign::Right);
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

class Graph {
 public:
  void create(lv_obj_t* parent, int32_t y, const char* title, const char* unit,
              int32_t min, int32_t max) {
    min_ = min;
    max_ = max;
    label(parent, title, theme::hemi(24), theme::kLabel, 14, y);
    value_ = label(parent, "--", theme::digit(36), theme::kValue, 160, y - 6, 110,
                   LV_TEXT_ALIGN_RIGHT);
    label(parent, unit, theme::hemi(24), theme::kLabel, 276, y);
    chart_ = lv_chart_create(parent);
    lv_obj_set_pos(chart_, 10, y + 34);
    lv_obj_set_size(chart_, 300, 104);
    lv_chart_set_type(chart_, LV_CHART_TYPE_LINE);
    lv_chart_set_point_count(chart_, app::Histories::kCapacity);
    lv_chart_set_div_line_count(chart_, 3, 0);
    lv_chart_set_axis_range(chart_, LV_CHART_AXIS_PRIMARY_Y, min, max);
    lv_obj_set_style_bg_color(chart_, theme::c(0x0C0C0C), 0);
    lv_obj_set_style_border_color(chart_, theme::c(0x2A2A2A), 0);
    lv_obj_set_style_line_color(chart_, theme::c(0x2A2A2A), LV_PART_MAIN);
    lv_obj_set_style_pad_all(chart_, 4, 0);
    lv_obj_set_style_radius(chart_, 6, 0);
    lv_obj_set_style_width(chart_, 0, LV_PART_INDICATOR);   // pas de points
    lv_obj_set_style_height(chart_, 0, LV_PART_INDICATOR);
    lv_obj_set_style_line_width(chart_, 2, LV_PART_ITEMS);
    series_ = lv_chart_add_series(chart_, theme::c(theme::kValue), LV_CHART_AXIS_PRIMARY_Y);
    lv_chart_set_all_values(chart_, series_, LV_CHART_POINT_NONE);
  }

  // zero_is_none : 0 = pas de mesure (FC).
  void set(const float* values, size_t n, bool zero_is_none, int32_t pad) {
    const size_t cap = app::Histories::kCapacity;
    int32_t* y = lv_chart_get_series_y_array(chart_, series_);
    int32_t lo = INT32_MAX, hi = INT32_MIN;
    for (size_t i = 0; i < cap; ++i) {
      const size_t k = i + n;  // les n dernières valeurs à droite
      if (k < cap || (zero_is_none && values[k - cap] <= 0.0f)) {
        y[i] = LV_CHART_POINT_NONE;
        continue;
      }
      y[i] = static_cast<int32_t>(values[k - cap] + 0.5f);
      lo = std::min(lo, y[i]);
      hi = std::max(hi, y[i]);
    }
    if (lo <= hi) {
      lv_chart_set_axis_range(chart_, LV_CHART_AXIS_PRIMARY_Y, std::min(min_, lo - pad),
                              std::max(max_, hi + pad));
    }
    lv_chart_refresh(chart_);
    char buf[16];
    if (n > 0 && !(zero_is_none && values[n - 1] <= 0.0f)) {
      std::snprintf(buf, sizeof buf, "%.0f", values[n - 1]);
    } else {
      std::snprintf(buf, sizeof buf, "--");
    }
    lv_label_set_text(value_, buf);
  }

 private:
  lv_obj_t* chart_ = nullptr;
  lv_chart_series_t* series_ = nullptr;
  lv_obj_t* value_ = nullptr;
  int32_t min_ = 0, max_ = 100;
};

class RpmSessionScreen : public Screen {
 public:
  void build(lv_obj_t* scr) override {
    tiles_ = lv_tileview_create(scr);
    lv_obj_set_size(tiles_, 320, 480);
    lv_obj_set_style_bg_opa(tiles_, LV_OPA_TRANSP, 0);
    lv_obj_set_scrollbar_mode(tiles_, LV_SCROLLBAR_MODE_OFF);
    lv_obj_t* data = lv_tileview_add_tile(tiles_, 0, 0, LV_DIR_RIGHT);
    lv_obj_t* graphs = lv_tileview_add_tile(tiles_, 1, 0, LV_DIR_LEFT);
    lv_obj_set_scrollbar_mode(data, LV_SCROLLBAR_MODE_OFF);
    lv_obj_set_scrollbar_mode(graphs, LV_SCROLLBAR_MODE_OFF);

    time_label_.create(data, S::time::label, HAlign::Left);
    time_.create(data, S::time::value, HAlign::Right);
    cadence_.create(data, S::cadence::label, S::cadence::value, S::cadence::unit);
    intensity_.create(data, S::intensity::label, S::intensity::value, S::intensity::unit);
    hr_.create(data, S::heart_rate::label, S::heart_rate::value, S::heart_rate::unit);
    kcal_.create(data, S::calories::label, S::calories::value, S::calories::unit);

    g_cadence_.create(graphs, 14, "Cadence", "RPM", 0, 120);
    g_intensity_.create(graphs, 168, "Intensity", "%", 0, 100);
    g_hr_.create(graphs, 322, "Heart-Rate", "BPM", 80, 160);

    for (int i = 0; i < 2; ++i) {
      dots_[i] = lv_obj_create(scr);
      lv_obj_set_size(dots_[i], 7, 7);
      lv_obj_set_pos(dots_[i], 150 + i * 14, 473);
      lv_obj_set_style_radius(dots_[i], LV_RADIUS_CIRCLE, 0);
      lv_obj_set_style_border_width(dots_[i], 0, 0);
      lv_obj_set_scrollable(dots_[i], false);
      lv_obj_set_clickable(dots_[i], false);
    }
    lv_obj_add_event_cb(tiles_, [](lv_event_t* e) {
      static_cast<RpmSessionScreen*>(lv_event_get_user_data(e))->markPage();
    }, LV_EVENT_VALUE_CHANGED, this);
    markPage();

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
    lv_obj_set_style_text_opa(time_.obj(), stopped && (lv_tick_get() / 500) % 2 ? LV_OPA_30 : LV_OPA_COVER, 0);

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

  bool wantsHistories() const override { return true; }

  void onHistories(const app::Histories& h) override {
    g_cadence_.set(h.cadence, h.size, false, 10);
    g_intensity_.set(h.intensity, h.size, false, 0);
    g_hr_.set(h.hr, h.size, true, 8);
  }

 private:
  void markPage() {
    lv_obj_t* active = lv_tileview_get_tile_active(tiles_);
    const int32_t page = active ? lv_obj_get_x(active) / 320 : 0;
    for (int i = 0; i < 2; ++i) {
      lv_obj_set_style_bg_color(dots_[i], theme::c(i == page ? theme::kValue : 0x444444), 0);
    }
  }

  lv_obj_t* tiles_ = nullptr;
  lv_obj_t* dots_[2] = {};
  TokenLabel time_label_, time_;
  Row cadence_, intensity_, hr_, kcal_;
  Graph g_cadence_, g_intensity_, g_hr_;
  ControlOverlay overlay_;
  bool leaving_ = false;
};

}  // namespace

std::unique_ptr<Screen> makeRpmReady() { return std::make_unique<RpmReadyScreen>(); }

std::unique_ptr<Screen> makeRpmSession() { return std::make_unique<RpmSessionScreen>(); }

}  // namespace ui
