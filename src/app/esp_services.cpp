#include "app/esp_services.h"

#include <Arduino.h>
#include <esp_ota_ops.h>

#include <cstdio>

#include "fw_version.h"

namespace app {

void EspServices::begin() {
  SettingsStore::loadServices(&cfg_);
  ble_.begin(&cfg_);
  wifi_.begin(&cfg_);
  ota_.begin();
}

void EspServices::poll(const AppModel& model) {
  const uint32_t now = millis();
  if (now - last_wifi_poll_ms_ >= 100) {
    last_wifi_poll_ms_ = now;
    wifi_.poll();
    // Vérification automatique des mises à jour, une fois par démarrage.
    if (!auto_checked_ && cfg_.ota_auto_check && wifi_.connected()) {
      auto_checked_ = true;
      ota_.check();
    }
  }
  if (now - last_publish_ms_ >= 1000) {
    last_publish_ms_ = now;
    const ic800::SessionController& s = model.session();
    ble::Sample b;
    b.power_w = model.powerW();
    b.cadence_rpm = model.cadenceRpm();
    b.intensity_pct = model.intensityPct();
    b.speed_kmh = ic800::virtualSpeedKmh(b.power_w, model.settings().profile.weight_kg + 8.0f);
    b.distance_m = s.metrics().distanceM();
    b.kcal = s.metrics().kcal();
    b.elapsed_s = s.metrics().elapsedS();
    b.crank_revs = model.cadence().cumulativeCrankRevs();
    b.last_crank_event_1024 = model.cadence().lastCrankEventTime1024();
    b.hr_bpm = ble_.heartRate();
    ble_.publish(b);
  }
}

void EspServices::handle(const UiCommand& c) {
  switch (c.type) {
    case Cmd::HrScan:
      ble_.scanHr();
      break;
    case Cmd::HrPair:
      ble_.pairHr(c.s1);
      break;
    case Cmd::HrForget:
      ble_.forgetHr();
      break;
    case Cmd::BleDisconnect:
      ble_.disconnectAll();
      break;
    case Cmd::BleSetName:
      if (c.s1[0]) ble_.setName(c.s1);
      break;
    case Cmd::BleSetOptions:
      ble_.setOptions(c.i);
      break;
    case Cmd::WifiEnable:
      wifi_.setEnabled(c.i != 0);
      break;
    case Cmd::WifiScan:
      wifi_.scan();
      break;
    case Cmd::WifiConnect:
      wifi_.connect(c.s1, c.s2);
      break;
    case Cmd::WifiForget:
      wifi_.forget();
      break;
    case Cmd::OtaCheck:
      if (wifi_.connected()) ota_.check();
      break;
    case Cmd::OtaInstall:
      if (wifi_.connected()) ota_.install();
      break;
    case Cmd::OtaSetAutoCheck:
      cfg_.ota_auto_check = c.i != 0;
      SettingsStore::saveServices(cfg_);
      break;
    default:
      break;
  }
}

void EspServices::fill(LiveData& d) {
  ble_.fill(d.ble);
  wifi_.fill(d.wifi);
  ota_.fill(d.ota);
  std::snprintf(d.ota.current, sizeof d.ota.current, "%s", FW_VERSION);
  std::snprintf(d.ota.build_date, sizeof d.ota.build_date, "%s", FW_BUILD_DATE);
  d.ota.auto_check = cfg_.ota_auto_check;
  d.ota.free_heap = ESP.getFreeHeap();
  d.ota.free_psram = ESP.getFreePsram();
  d.ota.uptime_s = millis() / 1000;
  const esp_partition_t* running = esp_ota_get_running_partition();
  std::snprintf(d.ota.partition, sizeof d.ota.partition, "%s", running ? running->label : "?");
}

}  // namespace app
