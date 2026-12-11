#include "app/esp_app.h"

#include <Arduino.h>
#include <esp_ota_ops.h>
#include <freertos/FreeRTOS.h>
#include <freertos/semphr.h>

#include <cstdio>
#include <cstring>

#include "app/app_model.h"
#include "fw_version.h"
#include "app/esp_services.h"
#include "app/settings_store.h"
#include "app/sim_source.h"
#include "board/bringup.h"
#include "board/display.h"
#include "lvgl.h"
#include "ui/ui.h"

#ifndef IC800_SIM_SENSORS
#define IC800_SIM_SENSORS 1
#endif

namespace app {

namespace {

SemaphoreHandle_t g_mutex = nullptr;
EspServices g_services;
AppModel* g_model = nullptr;
SimSource g_sim;

void markImageValid() {
  const esp_partition_t* running = esp_ota_get_running_partition();
  esp_ota_img_states_t state;
  if (running && esp_ota_get_state_partition(running, &state) == ESP_OK &&
      state == ESP_OTA_IMG_PENDING_VERIFY) {
    esp_ota_mark_app_valid_cancel_rollback();
    Serial.println("OTA : nouvelle image validee");
  }
}

class Lock {
 public:
  Lock() { xSemaphoreTake(g_mutex, portMAX_DELAY); }
  ~Lock() { xSemaphoreGive(g_mutex); }
};

class EspBackend : public Backend {
 public:
  void snapshot(LiveData* out) override {
    Lock l;
    g_model->snapshot(out);
  }
  void histories(Histories* out) override {
    Lock l;
    g_model->histories(out);
  }
  void send(const UiCommand& c) override {
    Lock l;
    g_model->handle(c);
  }
} g_backend;

void appTask(void*) {
  TickType_t last = xTaskGetTickCount();
  for (;;) {
    const uint64_t now = esp_timer_get_time();
    {
      Lock l;
#if IC800_SIM_SENSORS
      g_sim.step(*g_model, now);
#endif
      g_model->update(now);
      g_services.poll(*g_model);
    }
    vTaskDelayUntil(&last, pdMS_TO_TICKS(10));
  }
}

// Mise en veille hors séance, réveil au toucher ou au pédalage.
void manageSleep(const LiveData& d, uint8_t* applied_brightness) {
  const bool active_session = d.session.state == ic800::SessionState::Running ||
                              d.session.state == ic800::SessionState::Paused;
  const bool touched = board::takeTouchActivity();
  if (board::dimmed()) {
    if (touched || d.sensors.pedaling || active_session) {
      board::setDimmed(false, d.settings.brightness);
      lv_display_trigger_activity(nullptr);
    }
  } else if (!active_session && !d.sensors.pedaling && d.settings.sleep_s > 0 &&
             lv_display_get_inactive_time(nullptr) > d.settings.sleep_s * 1000u) {
    board::setDimmed(true, d.settings.brightness);
  }
  if (d.sensors.pedaling) lv_display_trigger_activity(nullptr);
  if (!board::dimmed() && *applied_brightness != d.settings.brightness) {
    *applied_brightness = d.settings.brightness;
    board::setBrightness(d.settings.brightness);
  }
}

void uiTask(void*) {
  if (!board::displayInit()) {
    Serial.println("Ecran : echec d'initialisation");
    vTaskDelete(nullptr);
    return;
  }
  board::bringup::report();
#if IC800_DISPLAY_TEST
  board::bringup::displayTest();
#endif
  ui::init(&g_backend);
  uint8_t brightness = 0;
  uint32_t last_sleep_check = 0;
  const uint32_t started = millis();
  bool validated = false;
  for (;;) {
    if (!validated && millis() - started > 3000) {  // interface affichée depuis 3 s
      validated = true;
      markImageValid();
    }
    lv_timer_handler();
    ui::tick();
    if (millis() - last_sleep_check >= 250) {
      last_sleep_check = millis();
      manageSleep(ui::data(), &brightness);
    }
    vTaskDelay(pdMS_TO_TICKS(5));
  }
}

}  // namespace

void start() {
  Serial.printf("Schwinn IC8 console %s\n", FW_VERSION);
  g_mutex = xSemaphoreCreateMutex();

  Settings settings;
  const bool stored = SettingsStore::load(&settings);
#if IC800_SIM_SENSORS
  if (!settings.intensity_cal.valid()) {
    settings.intensity_cal.raw_loose = SimSource::kRawLoose;
    settings.intensity_cal.raw_tight = SimSource::kRawTight;
  }
  Serial.println("Capteurs simules (IC800_SIM_SENSORS=1)");
#endif
  Serial.printf("Reglages %s\n", stored ? "lus en NVS" : "par defaut");

  static AppModel model(&g_services);
  g_model = &model;
  model.loadSettings(settings);
  g_services.begin();

  xTaskCreatePinnedToCore(appTask, "app", 8192, nullptr, 5, nullptr, 0);
  xTaskCreatePinnedToCore(uiTask, "ui", 16384, nullptr, 3, nullptr, 1);
}

}  // namespace app

// Validation d'une nouvelle image après une mise à jour OTA. Le core Arduino
// la ferait avant setup() ; on la reporte (verifyRollbackLater) et l'image
// n'est validée qu'une fois l'interface affichée (voir markImageValid). Si la
// nouvelle image plante avant, le bootloader revient à l'ancienne au
// redémarrage suivant (CONFIG_BOOTLOADER_APP_ROLLBACK_ENABLE).
extern "C" bool verifyRollbackLater() { return true; }
