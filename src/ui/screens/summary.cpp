// Résumé de fin de séance (groupe « Summary » du PSD encore vide : mise en
// page provisoire dans le style de la charte).
#include <cstdio>

#include "format.h"
#include "ui/theme.h"
#include "ui/ui.h"
#include "ui/widgets.h"
#include "workout.h"

namespace ui {

namespace {

using ic800::formatCountdown;
using ic800::formatHms;
using ic800::formatValue;

class SummaryScreen : public Screen {
 public:
  void build(lv_obj_t* scr) override {
    scr_ = scr;
    const app::SessionData& s = data().session;
    const bool training = s.kind == ic800::SessionKind::Training;
    label(scr, "Summary", theme::hemi(36), theme::kLabel, 16, 12);
    if (training && s.workout.index >= 0) {
      const auto& list = ic800::builtinWorkouts();
      if (static_cast<size_t>(s.workout.index) < list.size()) {
        label(scr, list[static_cast<size_t>(s.workout.index)].name, theme::hemi(24),
              theme::kDim, 16, 56);
      }
    }

    // Lignes dans une zone défilante (y 88 à 400).
    list_ = theme::plainBox(scr);
    lv_obj_set_pos(list_, 0, 88);
    lv_obj_set_size(list_, 320, 312);
    lv_obj_set_scrollable(list_, true);
    lv_obj_set_scroll_dir(list_, LV_DIR_VER);
    lv_obj_set_scrollbar_mode(list_, LV_SCROLLBAR_MODE_AUTO);

    char buf[24];
    formatHms(s.elapsed_s, buf, sizeof buf);
    row("Time", buf, "");
    formatValue(s.avg_cadence, 0, s.started, buf, sizeof buf);
    row("Avg cadence", buf, "RPM");
    formatValue(s.max_cadence, 0, s.started, buf, sizeof buf);
    row("Max cadence", buf, "RPM");
    formatValue(s.avg_intensity, 0, s.started, buf, sizeof buf);
    row("Avg intensity", buf, "%");
    if (s.max_hr > 0) {
      formatValue(s.avg_hr, 0, true, buf, sizeof buf);
      row("Avg heart rate", buf, "BPM");
      formatValue(s.max_hr, 0, true, buf, sizeof buf);
      row("Max heart rate", buf, "BPM");
    }
    formatValue(s.kcal, 0, true, buf, sizeof buf);
    row("Calories", buf, "kCal");
    if (training) {
      static const char* const kNames[ic800::kTargetMetricCount] = {"Cadence", "Intensity",
                                                                    "Power", "Heart-Rate"};
      bool header = false;
      for (size_t m = 0; m < ic800::kTargetMetricCount; ++m) {
        if (s.workout.compliance[m] < 0.0f) continue;
        if (!header) {
          label(list_, "Time on target", theme::hemi(24), theme::kDim, 16, y_ + 8);
          y_ += 40;
          header = true;
        }
        formatValue(s.workout.compliance[m], 0, true, buf, sizeof buf);
        row(kNames[m], buf, "%");
      }
      if (s.workout.compliance[static_cast<size_t>(ic800::TargetMetric::Power)] >= 0.0f) {
        formatValue(s.avg_power, 0, true, buf, sizeof buf);
        row("Avg power", buf, "W");
      }
    }
    bigButton(scr, "Done", theme::hemi(36), 60, 412, 200, 56, [](lv_event_t*) {
      send(app::Cmd::CloseSession);
      show(ScreenId::Home);
    });
  }

 private:
  void row(const char* title, const char* value, const char* unit) {
    label(list_, title, theme::hemi(24), theme::kLabel, 16, y_ + 6);
    label(list_, value, theme::digit(36), theme::kValue, 92, y_, 160, LV_TEXT_ALIGN_RIGHT);
    label(list_, unit, theme::hemi(24), theme::kLabel, 260, y_ + 6);
    y_ += 40;
  }

  lv_obj_t* scr_ = nullptr;
  lv_obj_t* list_ = nullptr;
  int32_t y_ = 0;
};

}  // namespace

std::unique_ptr<Screen> makeSummary() { return std::make_unique<SummaryScreen>(); }

}  // namespace ui
