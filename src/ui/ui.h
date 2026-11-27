// Interface de la console (LVGL 9, portrait 320 x 480, textes en anglais).
//
// Utilisation, dans la tâche LVGL :
//   ui::init(&backend);
//   boucle : lv_timer_handler(); ui::tick();
#pragma once

#include <cstdint>
#include <memory>

#include "app/live_data.h"
#include "lvgl.h"

namespace ui {

enum class ScreenId : uint8_t {
  Splash,
  Home,
  RpmReady,
  Session,       // séance en cours (RPM ou entraînement)
  TrainingList,
  TrainingDetail,
  Summary,
  Settings,
  IntensityCalibration,
  WifiPassword,
};

class Screen {
 public:
  virtual ~Screen() = default;
  virtual void build(lv_obj_t* scr) = 0;
  // Appelé à 10 Hz avec le dernier instantané.
  virtual void update(const app::LiveData& d) { (void)d; }
  // Historiques des graphiques, à 1 Hz, si wantsHistories().
  virtual bool wantsHistories() const { return false; }
  virtual void onHistories(const app::Histories& h) { (void)h; }
};

void init(app::Backend* backend);
void tick();

// Navigation différée : l'écran change au prochain tick (on peut l'appeler
// depuis un événement de l'écran courant).
void show(ScreenId id, int arg = 0);
ScreenId current();

const app::LiveData& data();
void send(const app::UiCommand& cmd);
void send(app::Cmd type, int32_t i = 0);

// Fabriques des écrans (screens/*.cpp).
std::unique_ptr<Screen> makeSplash();
std::unique_ptr<Screen> makeHome();
std::unique_ptr<Screen> makeRpmReady();
std::unique_ptr<Screen> makeRpmSession();
std::unique_ptr<Screen> makeTrainingRun();
std::unique_ptr<Screen> makeTrainingList();
std::unique_ptr<Screen> makeTrainingDetail(int workout_index);
std::unique_ptr<Screen> makeSummary();
std::unique_ptr<Screen> makeSettings(int tab);
std::unique_ptr<Screen> makeIntensityCalibration();
std::unique_ptr<Screen> makeWifiPassword(int network_index);

}  // namespace ui
