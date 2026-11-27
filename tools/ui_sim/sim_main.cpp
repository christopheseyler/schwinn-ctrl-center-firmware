// Simulateur d'interface sans fenêtre : LVGL sur un écran virtuel 320 x 480,
// AppModel (le vrai cœur de l'application) avec des capteurs simulés, des
// touchers scriptés, et des captures PNG de chaque étape.
//
//   tools\ui_sim\run_ui_sim.ps1   (compile et lance ; captures dans docs/ui/)
#include <cmath>
#include <functional>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

#include "app/app_model.h"
#include "fake_services.h"
#include "lvgl.h"
#include "png_writer.h"
#include "ui/ui.h"

namespace {

constexpr int kW = 320;
constexpr int kH = 480;

uint16_t g_fb[kW * kH];
uint32_t g_ms = 0;
bool g_pressed = false;
int32_t g_px = 0, g_py = 0;
std::string g_out = "docs/ui";
int g_shots = 0;
int g_failures = 0;

sim::FakeServices g_services;
app::AppModel g_model(&g_services);

class SimBackend : public app::Backend {
 public:
  // Permet d'imposer des valeurs (capture « maquette » avec les valeurs du PSD).
  std::function<void(app::LiveData&)> override_;
  void snapshot(app::LiveData* out) override {
    g_model.snapshot(out);
    if (override_) override_(*out);
  }
  void histories(app::Histories* out) override { g_model.histories(out); }
  void send(const app::UiCommand& c) override { g_model.handle(c); }
} g_backend;

// Capteurs simulés : cadence (rpm), intensité (%) -> impulsions du reed et
// angle brut, avec la calibration par défaut du simulateur (1000 -> 3000).
float g_cadence = 0.0f;
float g_intensity = 0.0f;
uint64_t g_next_pulse_us = 0;

void flushCb(lv_display_t* disp, const lv_area_t* area, uint8_t* px) {
  const int32_t w = lv_area_get_width(area);
  const uint16_t* src = reinterpret_cast<const uint16_t*>(px);
  for (int32_t y = area->y1; y <= area->y2; ++y) {
    std::memcpy(&g_fb[y * kW + area->x1], src, static_cast<size_t>(w) * 2);
    src += w;
  }
  lv_display_flush_ready(disp);
}

void readCb(lv_indev_t*, lv_indev_data_t* data) {
  data->point.x = g_px;
  data->point.y = g_py;
  data->state = g_pressed ? LV_INDEV_STATE_PRESSED : LV_INDEV_STATE_RELEASED;
}

void sensors(uint64_t now_us) {
  if (g_cadence > 1.0f) {
    const float ppr = g_model.settings().pulses_per_rev;
    const uint64_t period = static_cast<uint64_t>(60e6 / (g_cadence * ppr));
    if (g_next_pulse_us == 0) g_next_pulse_us = now_us;
    while (g_next_pulse_us <= now_us) {
      g_model.onPulse(g_next_pulse_us);
      g_next_pulse_us += period;
    }
  } else {
    g_next_pulse_us = 0;
  }
  g_model.onAngle(1000.0f + 20.0f * g_intensity);
}

// Avance le temps simulé par pas de 5 ms.
void step(uint32_t ms) {
  for (uint32_t t = 0; t < ms; t += 5) {
    g_ms += 5;
    const uint64_t now_us = static_cast<uint64_t>(g_ms) * 1000;
    sensors(now_us);
    g_model.update(now_us);
    lv_timer_handler();
    ui::tick();
  }
}

void shot(const char* name) {
  step(20);
  lv_refr_now(nullptr);
  std::vector<uint8_t> rgb(static_cast<size_t>(kW) * kH * 3);
  for (int i = 0; i < kW * kH; ++i) {
    const uint16_t c = g_fb[i];
    rgb[i * 3 + 0] = static_cast<uint8_t>(((c >> 11) & 0x1F) * 255 / 31);
    rgb[i * 3 + 1] = static_cast<uint8_t>(((c >> 5) & 0x3F) * 255 / 63);
    rgb[i * 3 + 2] = static_cast<uint8_t>((c & 0x1F) * 255 / 31);
  }
  const std::string path = g_out + "/" + name + ".png";
  if (sim::writePng(path.c_str(), kW, kH, rgb)) {
    std::printf("  capture %s\n", path.c_str());
    ++g_shots;
  } else {
    std::printf("  ECHEC ecriture %s\n", path.c_str());
    ++g_failures;
  }
}

void tap(int32_t x, int32_t y) {
  g_px = x;
  g_py = y;
  g_pressed = true;
  step(80);
  g_pressed = false;
  step(250);  // laisse passer la navigation et le fondu
}

void hold(int32_t x, int32_t y, uint32_t ms, const char* shot_name = nullptr) {
  g_px = x;
  g_py = y;
  g_pressed = true;
  step(ms);
  if (shot_name) shot(shot_name);
  g_pressed = false;
  step(250);
}

void swipe(int32_t x0, int32_t y0, int32_t x1, int32_t y1, uint32_t ms = 150) {
  g_px = x0;
  g_py = y0;
  g_pressed = true;
  step(20);
  const int steps = static_cast<int>(ms / 10);
  for (int i = 1; i <= steps; ++i) {
    g_px = x0 + (x1 - x0) * i / steps;
    g_py = y0 + (y1 - y0) * i / steps;
    step(10);
  }
  g_pressed = false;
  step(400);
}

void expect(bool cond, const char* what) {
  if (!cond) {
    std::printf("  ECHEC : %s\n", what);
    ++g_failures;
  }
}

app::LiveData live() {
  app::LiveData d;
  g_model.snapshot(&d);
  return d;
}

// ------------------------------------------------------------------ scénarios

void scenarioSplashHome() {
  std::puts("Splash -> Home");
  shot("01_splash");
  step(1700);
  expect(ui::current() == ui::ScreenId::Home, "Home apres le splash");
  g_cadence = 82.0f;
  g_intensity = 35.0f;
  step(1500);
  shot("02_home");
}

void scenarioMaquette() {
  std::puts("Ecran de seance avec les valeurs de la maquette");
  g_backend.override_ = [](app::LiveData& d) {
    d.session.state = ic800::SessionState::Running;
    d.session.kind = ic800::SessionKind::Free;
    d.session.started = true;
    d.session.auto_paused = false;
    d.session.elapsed_s = 2733.5f;
    d.session.kcal = 800.0f;
    d.sensors.cadence_rpm = 125.0f;
    d.sensors.intensity_pct = 100.0f;
    d.sensors.intensity_shown = 100;
    d.sensors.hr_bpm = 100;
    d.ble.hr_connected = true;
  };
  ui::show(ui::ScreenId::Session);
  step(400);
  shot("10_session_maquette");
  g_backend.override_ = nullptr;
  ui::show(ui::ScreenId::Home);
  step(400);
}

void scenarioRpmSession() {
  std::puts("RPM Session");
  tap(160, 116);  // Start RPM Session
  expect(ui::current() == ui::ScreenId::RpmReady, "ecran pret");
  shot("03_rpm_ready");
  tap(160, 366);  // START
  expect(ui::current() == ui::ScreenId::Session, "ecran de seance");
  g_cadence = 88.0f;
  g_intensity = 42.0f;
  step(6000);
  shot("04_session");
  g_services.hr_connected = true;
  g_services.hr = 132;
  step(2000);
  shot("05_session_hr");
  for (int i = 0; i < 90; ++i) {  // 90 s de pédalage varié pour les graphiques
    g_cadence = 85.0f + 15.0f * std::sin(i / 9.0f);
    g_intensity = 40.0f + 20.0f * std::sin(i / 23.0f);
    g_services.hr = static_cast<uint8_t>(125 + 15 * std::sin(i / 30.0f));
    step(1000);
  }
  g_cadence = 0.0f;
  step(7000);  // 3 s pour que la cadence tombe à 0, puis 3 s de grâce
  expect(live().session.auto_paused, "pause automatique");
  shot("06_session_autopause");
  g_cadence = 90.0f;
  step(3000);

  swipe(160, 60, 160, 320);  // vers le bas : volet
  shot("07_overlay");
  tap(160, 322);  // Pause
  expect(live().session.state == ic800::SessionState::Paused, "pause manuelle");
  shot("08_overlay_paused");
  tap(160, 322);  // Play
  expect(live().session.state == ic800::SessionState::Running, "reprise");
  hold(160, 131, 2000, "09_stop_hold_2s");  // relâché avant 4 s
  expect(ui::current() == ui::ScreenId::Session, "stop relache a 2 s : seance continue");
  swipe(160, 400, 160, 120);  // vers le haut : fermeture
  shot("09b_overlay_closed");

  swipe(300, 240, 20, 240, 200);  // vers la gauche : graphiques
  step(1200);
  shot("11_graphs");
  swipe(20, 240, 300, 240, 200);  // retour aux données
  step(500);

  swipe(160, 60, 160, 320);
  hold(160, 131, 4300);  // Stop maintenu 4 s
  step(400);
  expect(ui::current() == ui::ScreenId::Summary, "resume apres stop");
  shot("12_summary");
  tap(160, 440);  // Done
  expect(ui::current() == ui::ScreenId::Home, "retour accueil");
  g_cadence = 0.0f;
  g_services.hr_connected = false;
  step(500);
}

void scenarioTraining() {
  std::puts("Training Session");
  tap(160, 246);  // Training Session
  expect(ui::current() == ui::ScreenId::TrainingList, "liste des programmes");
  shot("20_training_list");
  tap(160, 284);  // 30/30 Intervals
  expect(ui::current() == ui::ScreenId::TrainingDetail, "detail du programme");
  shot("21_training_detail");
  tap(160, 432);  // START
  expect(ui::current() == ui::ScreenId::Session, "entrainement en cours");
  g_cadence = 90.0f;
  g_intensity = 20.0f;
  step(12000);
  shot("22_training_in_range");
  g_cadence = 72.0f;
  g_intensity = 50.0f;
  step(8000);
  shot("23_training_out_of_range");
  swipe(160, 60, 160, 320);
  shot("24_training_overlay");
  tap(234, 312);  // Skip : bloc « Work »
  swipe(160, 400, 160, 120);
  g_cadence = 105.0f;
  g_intensity = 64.0f;
  step(5000);
  shot("25_training_work");
  step(22300);  // vers la fin du bloc de 30 s
  shot("26_training_countdown");
  step(3000);
  swipe(160, 60, 160, 320);
  hold(160, 131, 4300);
  step(400);
  expect(ui::current() == ui::ScreenId::Summary, "resume de l'entrainement");
  shot("27_training_summary");
  tap(160, 440);
  g_cadence = 0.0f;
  step(500);
}

void scenarioSettings() {
  std::puts("Settings");
  tap(160, 376);  // Settings
  expect(ui::current() == ui::ScreenId::Settings, "reglages");
  shot("30_settings_profile");
  tap(40, 120);  // Bluetooth
  shot("31_settings_bluetooth");
  tap(144, 152);  // Scan
  step(300);
  tap(200, 199);  // premier capteur
  step(300);
  shot("32_settings_bluetooth_paired");
  tap(40, 202);  // Network
  tap(282, 76);  // Wi-Fi activé
  tap(144, 178);  // Scan
  step(300);
  shot("33_settings_network");
  tap(200, 223);  // « Maison » : mot de passe
  expect(ui::current() == ui::ScreenId::WifiPassword, "saisie du mot de passe");
  shot("34_wifi_password");
  app::UiCommand c;
  c.type = app::Cmd::WifiConnect;
  std::snprintf(c.s1, sizeof c.s1, "Maison");
  g_model.handle(c);
  ui::show(ui::ScreenId::Settings, 2);
  step(400);
  shot("35_settings_network_connected");
  tap(40, 280);  // Calibration
  shot("36_settings_calibration");
  tap(200, 156);  // Calibrate resistance
  expect(ui::current() == ui::ScreenId::IntensityCalibration, "assistant de calibration");
  g_intensity = 0.0f;
  step(1500);
  shot("37_calibration_loose");
  tap(160, 378);  // Confirm (desserré)
  g_intensity = 100.0f;
  step(1500);
  tap(160, 378);  // Confirm (serré)
  step(300);
  shot("38_calibration_done");
  tap(160, 378);  // Save
  expect(ui::current() == ui::ScreenId::Settings, "retour aux reglages");
  expect(g_services.saves > 0, "reglages enregistres");
  tap(40, 357);  // Update
  shot("39_settings_update");
  tap(200, 190);  // Check for updates
  step(300);
  shot("40_settings_update_available");
  tap(200, 238);  // Install
  step(300);
  shot("41_settings_update_downloading");
  tap(40, 434);  // retour
  expect(ui::current() == ui::ScreenId::Home, "retour accueil depuis les reglages");
}

}  // namespace

int main(int argc, char** argv) {
  if (argc > 1) g_out = argv[1];

  lv_init();
  lv_tick_set_cb([]() -> uint32_t { return g_ms; });
  lv_display_t* disp = lv_display_create(kW, kH);
  static uint8_t buf[kW * kH * 2];
  lv_display_set_buffers(disp, buf, nullptr, sizeof buf, LV_DISPLAY_RENDER_MODE_PARTIAL);
  lv_display_set_flush_cb(disp, flushCb);
  lv_indev_t* indev = lv_indev_create();
  lv_indev_set_type(indev, LV_INDEV_TYPE_POINTER);
  lv_indev_set_read_cb(indev, readCb);

  app::Settings s;
  s.intensity_cal.raw_loose = 1000.0f;
  s.intensity_cal.raw_tight = 3000.0f;
  s.profile.age = 40;
  g_model.loadSettings(s);

  ui::init(&g_backend);
  scenarioSplashHome();
  scenarioMaquette();
  scenarioRpmSession();
  scenarioTraining();
  scenarioSettings();

  std::printf("\n%d captures, %d echec(s)\n", g_shots, g_failures);
  return g_failures == 0 ? 0 : 1;
}
