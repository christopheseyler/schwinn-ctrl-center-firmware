// Splash (PSD « Splash Screen ») et accueil (pas encore dessiné : mise en
// page provisoire dans le style de la charte).
#include <cstdio>

#include "ui/text.h"
#include "ui/theme.h"
#include "ui/ui.h"
#include "ui/widgets.h"
#include "fw_version.h"

namespace ui {

namespace {

namespace T = tokens::splash_screen;

class SplashScreen : public Screen {
 public:
  static constexpr uint32_t kMinMs = 1500;

  void build(lv_obj_t* scr) override {
    start_ = lv_tick_get();
    schwinn_.create(scr, T::schwinn, HAlign::Center);
    ic8_.create(scr, T::ic8, HAlign::Center);
    label(scr, "v" FW_VERSION, theme::small(), theme::kDim, 0, 452, 320, LV_TEXT_ALIGN_CENTER);
  }

  void update(const app::LiveData&) override {
    if (!left_ && lv_tick_elaps(start_) >= kMinMs) {
      left_ = true;
      show(ScreenId::Home);
    }
  }

 private:
  TokenLabel schwinn_;
  TokenLabel ic8_;
  uint32_t start_ = 0;
  bool left_ = false;
};

class HomeScreen : public Screen {
 public:
  void build(lv_obj_t* scr) override {
    bar_.create(scr, "Schwinn IC8", false);
    const lv_font_t* f = theme::hemi(36);
    const int32_t x = 16, w = 288, h = 112, gap = 18;
    int32_t y = StatusBar::kHeight + 24;
    bigButton(scr, "Start RPM Session", f, x, y, w, h,
              [](lv_event_t*) { show(ScreenId::RpmReady); });
    y += h + gap;
    bigButton(scr, "Training Session", f, x, y, w, h,
              [](lv_event_t*) { show(ScreenId::TrainingList); });
    y += h + gap;
    bigButton(scr, "Settings", f, x, y, w, h, [](lv_event_t*) { show(ScreenId::Settings, 0); });
    live_ = label(scr, "", theme::small(), theme::kDim, 0, 452, 320, LV_TEXT_ALIGN_CENTER);
  }

  void update(const app::LiveData& d) override {
    bar_.update(d);
    char buf[64];
    if (d.sensors.intensity_pct >= 0.0f) {
      std::snprintf(buf, sizeof buf, "Cadence %.0f rpm   Intensity %d %%", d.sensors.cadence_rpm,
                    d.sensors.intensity_shown);
    } else {
      std::snprintf(buf, sizeof buf, "Cadence %.0f rpm   Intensity not calibrated",
                    d.sensors.cadence_rpm);
    }
    lv_label_set_text(live_, buf);
  }

 private:
  StatusBar bar_;
  lv_obj_t* live_ = nullptr;
};

}  // namespace

std::unique_ptr<Screen> makeSplash() { return std::make_unique<SplashScreen>(); }
std::unique_ptr<Screen> makeHome() { return std::make_unique<HomeScreen>(); }

}  // namespace ui
