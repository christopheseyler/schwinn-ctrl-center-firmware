// Training Session : liste des programmes, détail (profil des blocs) et écran
// d'entraînement en cours. Pas encore dessinés dans le PSD : mise en page
// provisoire dans le style de la charte (noir, rouge, blanc, HemiHead, Digit).
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>

#include "format.h"
#include "ui/theme.h"
#include "ui/ui.h"
#include "ui/widgets.h"
#include "workout.h"

namespace ui {

namespace {

using ic800::Block;
using ic800::BlockKind;
using ic800::Compliance;
using ic800::Target;
using ic800::TargetMetric;
using ic800::Workout;
using ic800::formatCountdown;

const Workout* workoutAt(int index) {
  const auto& list = ic800::builtinWorkouts();
  if (index < 0 || static_cast<size_t>(index) >= list.size()) return nullptr;
  return &list[static_cast<size_t>(index)];
}

const char* metricName(TargetMetric m) {
  switch (m) {
    case TargetMetric::Cadence:
      return "Cadence";
    case TargetMetric::Intensity:
      return "Intensity";
    case TargetMetric::Power:
      return "Power";
    default:
      return "Heart-Rate";
  }
}

const char* metricUnit(TargetMetric m) {
  switch (m) {
    case TargetMetric::Cadence:
      return "RPM";
    case TargetMetric::Intensity:
      return "%";
    case TargetMetric::Power:
      return "W";
    default:
      return "BPM";
  }
}

uint32_t kindColor(BlockKind k) {
  switch (k) {
    case BlockKind::Work:
      return theme::kLabel;
    case BlockKind::Recover:
      return 0x5A5A5A;
    case BlockKind::Steady:
      return 0xB0B0B0;
    default:
      return 0x8A8A8A;  // échauffement, retour au calme
  }
}

// Texte d'une consigne : « 85-95 rpm », « 20-30 % », « 190-210 W », « Zone 2 ».
void targetText(const Target& t, const ic800::Profile& p, char* buf, size_t cap) {
  switch (t.metric) {
    case TargetMetric::Cadence:
      std::snprintf(buf, cap, "%.0f-%.0f rpm", t.lo, t.hi);
      break;
    case TargetMetric::Intensity:
      if (t.lo != t.lo_end || t.hi != t.hi_end) {
        std::snprintf(buf, cap, "%.0f>%.0f %%", t.lo, t.hi_end);
      } else {
        std::snprintf(buf, cap, "%.0f-%.0f %%", t.lo, t.hi);
      }
      break;
    case TargetMetric::Power: {
      const float k = t.ftp_pct ? p.ftp_w / 100.0f : 1.0f;
      std::snprintf(buf, cap, "%.0f-%.0f W", t.lo * k, t.hi_end * k);
      break;
    }
    default:
      if (t.lo == t.hi) {
        std::snprintf(buf, cap, "Zone %.0f", t.lo);
      } else {
        std::snprintf(buf, cap, "Zone %.0f-%.0f", t.lo, t.hi);
      }
      break;
  }
}

// Hauteur relative d'un bloc dans le profil (0..1).
float blockLevel(const Block& b) {
  float level = 0.15f;
  for (size_t i = 0; i < b.n_targets; ++i) {
    const Target& t = b.targets[i];
    const float mid = (t.lo + t.hi_end) / 2.0f;
    float v = 0.0f;
    switch (t.metric) {
      case TargetMetric::Intensity:
        v = mid / 100.0f;
        break;
      case TargetMetric::Power:
        v = t.ftp_pct ? mid / 130.0f : mid / 400.0f;
        break;
      case TargetMetric::HeartRate:
        v = mid / 5.0f;
        break;
      case TargetMetric::Cadence:
        v = (mid - 50.0f) / 90.0f;
        break;
    }
    level = std::max(level, v);
  }
  return std::clamp(level, 0.1f, 1.0f);
}

void drawProfile(lv_obj_t* parent, const Workout& w, int32_t x, int32_t y, int32_t width,
                 int32_t height) {
  lv_obj_t* box = theme::plainBox(parent);
  lv_obj_set_pos(box, x, y);
  lv_obj_set_size(box, width, height);
  lv_obj_set_style_bg_color(box, theme::c(0x0C0C0C), 0);
  lv_obj_set_style_bg_opa(box, LV_OPA_COVER, 0);
  const float total = static_cast<float>(w.totalSeconds());
  float acc = 0.0f;
  for (const Block& b : w.blocks) {
    const int32_t x0 = static_cast<int32_t>(acc / total * width);
    acc += b.duration_s;
    const int32_t x1 = static_cast<int32_t>(acc / total * width);
    const int32_t h = static_cast<int32_t>(blockLevel(b) * (height - 6));
    lv_obj_t* bar = lv_obj_create(box);
    lv_obj_set_pos(bar, x0, height - h);
    lv_obj_set_size(bar, std::max<int32_t>(1, x1 - x0 - (x1 - x0 > 3 ? 1 : 0)), h);
    lv_obj_set_style_radius(bar, 0, 0);
    lv_obj_set_style_border_width(bar, 0, 0);
    lv_obj_set_style_bg_color(bar, theme::c(kindColor(b.kind)), 0);
    lv_obj_set_scrollable(bar, false);
    lv_obj_set_clickable(bar, false);
  }
}

void durationText(uint32_t seconds, char* buf, size_t cap) {
  std::snprintf(buf, cap, "%u min", static_cast<unsigned>((seconds + 30) / 60));
}

// ------------------------------------------------------------------- liste

class TrainingListScreen : public Screen {
 public:
  void build(lv_obj_t* scr) override {
    bar_.create(scr, "Training", true, [](lv_event_t*) { show(ScreenId::Home); });
    lv_obj_t* list = theme::plainBox(scr);
    lv_obj_set_pos(list, 0, StatusBar::kHeight);
    lv_obj_set_size(list, 320, 480 - StatusBar::kHeight);
    lv_obj_set_scrollable(list, true);
    lv_obj_set_scroll_dir(list, LV_DIR_VER);
    lv_obj_set_scrollbar_mode(list, LV_SCROLLBAR_MODE_OFF);
    const auto& all = ic800::builtinWorkouts();
    int32_t y = 8;
    for (size_t i = 0; i < all.size(); ++i) {
      const Workout& w = all[i];
      lv_obj_t* card = lv_button_create(list);
      lv_obj_set_pos(card, 10, y);
      lv_obj_set_size(card, 300, 88);
      lv_obj_set_style_bg_color(card, theme::c(theme::kButton), 0);
      lv_obj_set_style_bg_color(card, theme::c(theme::kButtonPressed), LV_STATE_PRESSED);
      lv_obj_set_style_radius(card, 12, 0);
      lv_obj_set_style_shadow_width(card, 0, 0);
      lv_obj_set_style_pad_all(card, 0, 0);
      lv_obj_add_event_cb(card, [](lv_event_t* e) {
        show(ScreenId::TrainingDetail,
             static_cast<int>(reinterpret_cast<intptr_t>(lv_event_get_user_data(e))));
      }, LV_EVENT_CLICKED, reinterpret_cast<void*>(static_cast<intptr_t>(i)));
      label(card, w.name, theme::hemi(30), theme::kLabel, 12, 8);
      char buf[64];
      durationText(w.totalSeconds(), buf, sizeof buf);
      label(card, buf, theme::hemi(24), theme::kValue, 12, 52);
      buf[0] = 0;
      for (size_t m = 0; m < ic800::kTargetMetricCount; ++m) {
        const auto metric = static_cast<TargetMetric>(m);
        if (!w.uses(metric)) continue;
        if (buf[0]) std::strncat(buf, "  -  ", sizeof buf - std::strlen(buf) - 1);
        std::strncat(buf, metric == TargetMetric::Intensity ? "Resistance" : metricName(metric),
                     sizeof buf - std::strlen(buf) - 1);
      }
      label(card, buf, theme::small(), theme::kDim, 112, 58, 180);
      y += 98;
    }
  }

  void update(const app::LiveData& d) override { bar_.update(d); }

 private:
  StatusBar bar_;
};

// ------------------------------------------------------------------ détail

class TrainingDetailScreen : public Screen {
 public:
  explicit TrainingDetailScreen(int index) : index_(index) {}

  void build(lv_obj_t* scr) override {
    const Workout* w = workoutAt(index_);
    if (w == nullptr) {
      show(ScreenId::TrainingList);
      return;
    }
    send(app::Cmd::PrepareTraining, index_);
    bar_.create(scr, w->name, true, [](lv_event_t*) {
      send(app::Cmd::CloseSession);
      show(ScreenId::TrainingList);
    });
    const app::LiveData& d = data();
    char buf[64];
    label(scr, w->description, theme::small(), theme::kDim, 12, 42, 296);
    durationText(w->totalSeconds(), buf, sizeof buf);
    label(scr, buf, theme::hemi(24), theme::kValue, 12, 78);
    std::snprintf(buf, sizeof buf, "%u blocks", static_cast<unsigned>(w->blocks.size()));
    label(scr, buf, theme::hemi(24), theme::kValue, 160, 78, 148, LV_TEXT_ALIGN_RIGHT);
    drawProfile(scr, *w, 10, 110, 300, 96);

    // Blocs (liste défilante, blocs consécutifs identiques regroupés).
    lv_obj_t* list = theme::plainBox(scr);
    lv_obj_set_pos(list, 10, 214);
    lv_obj_set_size(list, 300, 136);
    lv_obj_set_scrollable(list, true);
    lv_obj_set_scroll_dir(list, LV_DIR_VER);
    lv_obj_set_scrollbar_mode(list, LV_SCROLLBAR_MODE_AUTO);
    int32_t y = 0;
    for (size_t i = 0; i < w->blocks.size();) {
      size_t j = i + 1;
      while (j + 1 < w->blocks.size() && w->blocks[j].duration_s == w->blocks[i].duration_s &&
             std::strcmp(w->blocks[j].label, w->blocks[i].label) != 0 &&
             w->blocks[j + 1].duration_s == w->blocks[i].duration_s &&
             std::strcmp(w->blocks[j + 1].label, w->blocks[i].label) == 0) {
        j += 2;  // motif « travail / récupération » répété
      }
      const Block& b = w->blocks[i];
      char line[96];
      char t[32];
      line[0] = 0;
      for (size_t k = 0; k < b.n_targets; ++k) {
        targetText(b.targets[k], d.settings.profile, t, sizeof t);
        if (line[0]) std::strncat(line, "  ", sizeof line - std::strlen(line) - 1);
        std::strncat(line, t, sizeof line - std::strlen(line) - 1);
      }
      char head[48];
      char dur[16];
      formatCountdown(b.duration_s, dur, sizeof dur);
      const size_t reps = (j - i + 1) / 2;
      if (j > i + 1) {
        std::snprintf(head, sizeof head, "%u x %s %s", static_cast<unsigned>(reps), b.label, dur);
      } else {
        std::snprintf(head, sizeof head, "%s %s", b.label, dur);
      }
      lv_obj_t* dot = lv_obj_create(list);
      lv_obj_set_pos(dot, 0, y + 6);
      lv_obj_set_size(dot, 8, 8);
      lv_obj_set_style_radius(dot, 2, 0);
      lv_obj_set_style_border_width(dot, 0, 0);
      lv_obj_set_style_bg_color(dot, theme::c(kindColor(b.kind)), 0);
      label(list, head, theme::small(), theme::kValue, 14, y);
      label(list, line, theme::small(), theme::kDim, 14, y + 17, 280);
      y += 40;
      i = (j > i + 1) ? j : i + 1;
    }

    // Avertissements.
    char warn[96] = "";
    if (w->uses(TargetMetric::Power) && !d.settings.power_calibrated) {
      std::strncat(warn, LV_SYMBOL_WARNING " Power not calibrated: targets are approximate. ",
                   sizeof warn - std::strlen(warn) - 1);
    }
    if (w->uses(TargetMetric::HeartRate) && !d.ble.hr_connected) {
      std::strncat(warn, LV_SYMBOL_WARNING " No heart rate sensor connected.",
                   sizeof warn - std::strlen(warn) - 1);
    }
    if (warn[0]) label(scr, warn, theme::small(), theme::kAbove, 12, 352, 296);

    lv_obj_t* start = bigButton(scr, "START", theme::hemi(36), 70, 400, 180, 64,
                                [](lv_event_t*) {
                                  send(app::Cmd::Start);
                                  show(ScreenId::Session);
                                }, nullptr, theme::kStop, theme::kValue);
    (void)start;
  }

  void update(const app::LiveData& d) override { bar_.update(d); }

 private:
  int index_;
  StatusBar bar_;
};

// --------------------------------------------------------------- en cours

class TargetRow {
 public:
  static constexpr int32_t kH = 72;

  void create(lv_obj_t* parent, int32_t y) {
    root_ = theme::plainBox(parent);
    lv_obj_set_pos(root_, 0, y);
    lv_obj_set_size(root_, 320, kH);
    title_ = label(root_, "", theme::hemi(24), theme::kLabel, 12, 4);
    hint_ = label(root_, "", theme::small(), theme::kDim, 12, 34);
    value_ = label(root_, "", theme::digit(55), theme::kValue, 112, 0, 120, LV_TEXT_ALIGN_RIGHT);
    unit_ = label(root_, "", theme::hemi(24), theme::kLabel, 240, 4);
    range_ = label(root_, "", theme::small(), theme::kValue, 240, 34);
    band_ = lv_bar_create(root_);
    lv_obj_set_pos(band_, 12, kH - 12);
    lv_obj_set_size(band_, 296, 6);
    lv_bar_set_mode(band_, LV_BAR_MODE_RANGE);
    lv_obj_set_style_bg_color(band_, theme::c(0x262626), LV_PART_MAIN);
    lv_obj_set_style_bg_color(band_, theme::c(0x2E5E36), LV_PART_INDICATOR);
    marker_ = lv_obj_create(root_);
    lv_obj_set_size(marker_, 4, 14);
    lv_obj_set_style_radius(marker_, 1, 0);
    lv_obj_set_style_border_width(marker_, 0, 0);
    lv_obj_set_style_bg_color(marker_, theme::c(theme::kValue), 0);
    lv_obj_set_scrollable(marker_, false);
  }

  void show(bool on) { lv_obj_set_hidden(root_, !on); }

  void set(const ic800::TargetStatus& t) {
    lv_label_set_text(title_, metricName(t.metric));
    lv_label_set_text(unit_, metricUnit(t.metric));
    char buf[32];
    std::snprintf(buf, sizeof buf, "%.0f-%.0f", t.lo, t.hi);
    lv_label_set_text(range_, buf);
    uint32_t color = theme::kValue;
    const char* hint = "";
    switch (t.state) {
      case Compliance::In:
        color = theme::kInRange;
        hint = "on target";
        break;
      case Compliance::Below:
        color = theme::kBelow;
        hint = t.metric == TargetMetric::Intensity ? LV_SYMBOL_UP " tighten" : LV_SYMBOL_UP " more";
        break;
      case Compliance::Above:
        color = theme::kAbove;
        hint = t.metric == TargetMetric::Intensity ? LV_SYMBOL_DOWN " loosen" : LV_SYMBOL_DOWN " less";
        break;
      default:
        hint = t.metric == TargetMetric::HeartRate ? "no sensor" : "";
        break;
    }
    if (t.state == Compliance::NoData) {
      std::snprintf(buf, sizeof buf, "--");
    } else {
      std::snprintf(buf, sizeof buf, "%.0f", t.value);
    }
    lv_label_set_text(value_, buf);
    lv_obj_set_style_text_color(value_, theme::c(color), 0);
    lv_label_set_text(hint_, hint);
    lv_obj_set_style_text_color(hint_, theme::c(t.state == Compliance::NoData ? theme::kDim : color), 0);

    // Échelle : plage visée au milieu, avec de la marge de chaque côté.
    const float span = std::max(1.0f, t.hi - t.lo);
    const float lo = t.lo - span * 1.5f, hi = t.hi + span * 1.5f;
    lv_bar_set_range(band_, 0, 1000);
    auto pos = [&](float v) { return static_cast<int32_t>(std::clamp((v - lo) / (hi - lo), 0.0f, 1.0f) * 1000); };
    lv_bar_set_start_value(band_, pos(t.lo), LV_ANIM_OFF);
    lv_bar_set_value(band_, pos(t.hi), LV_ANIM_OFF);
    lv_obj_set_hidden(marker_, t.state == Compliance::NoData);
    lv_obj_set_pos(marker_, 12 + pos(t.value) * 296 / 1000 - 2, kH - 16);
    lv_obj_set_style_bg_color(marker_, theme::c(color), 0);
  }

 private:
  lv_obj_t* root_ = nullptr;
  lv_obj_t* title_ = nullptr;
  lv_obj_t* hint_ = nullptr;
  lv_obj_t* value_ = nullptr;
  lv_obj_t* unit_ = nullptr;
  lv_obj_t* range_ = nullptr;
  lv_obj_t* band_ = nullptr;
  lv_obj_t* marker_ = nullptr;
};

class TrainingRunScreen : public Screen {
 public:
  void build(lv_obj_t* scr) override {
    scr_ = scr;
    block_ = label(scr, "", theme::hemi(36), theme::kLabel, 12, 8, 220);
    index_ = label(scr, "", theme::small(), theme::kDim, 230, 20, 80, LV_TEXT_ALIGN_RIGHT);
    countdown_ = label(scr, "0:00", theme::digit(100), theme::kValue, 0, 54, 320, LV_TEXT_ALIGN_CENTER);
    progress_ = lv_bar_create(scr);
    lv_obj_set_pos(progress_, 12, 160);
    lv_obj_set_size(progress_, 296, 10);
    lv_bar_set_range(progress_, 0, 1000);
    lv_obj_set_style_bg_color(progress_, theme::c(0x262626), LV_PART_MAIN);
    lv_obj_set_style_bg_color(progress_, theme::c(theme::kLabel), LV_PART_INDICATOR);
    remaining_ = label(scr, "", theme::small(), theme::kDim, 12, 174, 296, LV_TEXT_ALIGN_RIGHT);
    for (size_t i = 0; i < ic800::Block::kMaxTargets; ++i) {
      rows_[i].create(scr, 196 + static_cast<int32_t>(i) * TargetRow::kH);
      rows_[i].show(false);
    }
    next_ = label(scr, "", theme::small(), theme::kDim, 12, 452, 296);
    overlay_.create(scr, true);
  }

  void update(const app::LiveData& d) override {
    const app::SessionData& s = d.session;
    if (s.state == ic800::SessionState::Finished) {
      if (!leaving_) show(ScreenId::Summary);
      leaving_ = true;
      return;
    }
    if (flashing_ && static_cast<int32_t>(lv_tick_get() - flash_until_) >= 0) {
      flashing_ = false;
      lv_obj_set_style_bg_color(scr_, theme::c(theme::kBackground), 0);
    }
    const app::WorkoutData& w = s.workout;
    if (!w.active) return;
    lv_label_set_text(block_, w.block_label);
    const Workout* wk = workoutAt(w.index);
    char buf[64];
    std::snprintf(buf, sizeof buf, "%u / %u", static_cast<unsigned>(w.block_index + 1),
                  static_cast<unsigned>(wk ? wk->blocks.size() : 0));
    lv_label_set_text(index_, buf);
    formatCountdown(w.block_remaining_s, buf, sizeof buf);
    lv_label_set_text(countdown_, buf);
    const bool stopped = s.state == ic800::SessionState::Paused || s.auto_paused || !s.started;
    lv_obj_set_style_text_opa(countdown_, stopped && (lv_tick_get() / 500) % 2 ? LV_OPA_30 : LV_OPA_COVER, 0);
    lv_bar_set_value(progress_, static_cast<int32_t>(w.progress * 1000), LV_ANIM_OFF);
    char rem[16];
    formatCountdown(w.total_remaining_s, rem, sizeof rem);
    std::snprintf(buf, sizeof buf, "%s left", rem);
    lv_label_set_text(remaining_, buf);
    for (size_t i = 0; i < ic800::Block::kMaxTargets; ++i) {
      rows_[i].show(i < w.n_targets);
      if (i < w.n_targets) rows_[i].set(w.targets[i]);
    }
    if (w.has_next) {
      char dur[16];
      formatCountdown(w.next_duration_s, dur, sizeof dur);
      std::snprintf(buf, sizeof buf, "Next: %s  %s", w.next_label, dur);
    } else {
      std::snprintf(buf, sizeof buf, "Last block");
    }
    lv_label_set_text(next_, buf);

    // Compte à rebours 3-2-1 : chrono du bloc en rouge et flash à chaque
    // seconde ; changement de bloc : flash plus vif.
    lv_obj_set_style_text_color(countdown_, theme::c(w.countdown > 0 ? theme::kLabel : theme::kValue), 0);
    if (w.countdown != last_countdown_) {
      last_countdown_ = w.countdown;
      if (w.countdown > 0) flash(0x3A0000);
    }
    if (w.block_changes != last_changes_) {
      if (last_changes_ != UINT32_MAX) flash(0x7A0000);
      last_changes_ = w.block_changes;
    }
    overlay_.setPaused(s.state == ic800::SessionState::Paused);
  }

 private:
  // Flash de fond, éteint par update() (pas de minuterie qui survivrait à l'écran).
  void flash(uint32_t color) {
    lv_obj_set_style_bg_color(scr_, theme::c(color), 0);
    flash_until_ = lv_tick_get() + 180;
    flashing_ = true;
  }

  lv_obj_t* scr_ = nullptr;
  lv_obj_t* block_ = nullptr;
  lv_obj_t* index_ = nullptr;
  lv_obj_t* countdown_ = nullptr;
  lv_obj_t* progress_ = nullptr;
  lv_obj_t* remaining_ = nullptr;
  lv_obj_t* next_ = nullptr;
  TargetRow rows_[ic800::Block::kMaxTargets];
  ControlOverlay overlay_;
  int last_countdown_ = 0;
  uint32_t last_changes_ = UINT32_MAX;
  uint32_t flash_until_ = 0;
  bool flashing_ = false;
  bool leaving_ = false;
};

}  // namespace

std::unique_ptr<Screen> makeTrainingList() { return std::make_unique<TrainingListScreen>(); }
std::unique_ptr<Screen> makeTrainingDetail(int index) {
  return std::make_unique<TrainingDetailScreen>(index);
}
std::unique_ptr<Screen> makeTrainingRun() { return std::make_unique<TrainingRunScreen>(); }

}  // namespace ui
