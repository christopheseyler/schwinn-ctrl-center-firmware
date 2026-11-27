// Services de la plate-forme ESP32 pour AppModel : Bluetooth, Wi-Fi, mise à
// jour OTA et stockage NVS des réglages.
#pragma once

#include "app/app_model.h"
#include "app/settings_store.h"
#include "ble/ble_manager.h"
#include "net/ota_updater.h"
#include "net/wifi_manager.h"

namespace app {

class EspServices : public Services {
 public:
  void begin();
  // Appelé par la tâche « app » (100 Hz), mutex de l'application pris.
  void poll(const AppModel& model);

  void handle(const UiCommand& cmd) override;
  void fill(LiveData& d) override;
  uint8_t heartRate() override { return ble_.heartRate(); }
  void saveSettings(const Settings& s) override { SettingsStore::save(s); }

 private:
  ServiceSettings cfg_;
  net::WifiManager wifi_;
  net::OtaUpdater ota_;
  ble::BleManager ble_;
  uint32_t last_wifi_poll_ms_ = 0;
  uint32_t last_publish_ms_ = 0;
  bool auto_checked_ = false;
};

}  // namespace app
