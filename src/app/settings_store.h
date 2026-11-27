// Réglages persistants en NVS (Preferences, espace « ic800 »).
#pragma once

#include <cstdint>

#include "app/live_data.h"

namespace app {

// Réglages propres aux services (Bluetooth, Wi-Fi, mise à jour).
struct ServiceSettings {
  char ble_name[24] = "Schwinn IC8";
  int32_t ble_options = ble_option::kFtms | ble_option::kCps | ble_option::kCsc |
                        ble_option::kCadence | ble_option::kPower | ble_option::kResistance;
  char hr_addr[18] = {};
  uint8_t hr_addr_type = 0;  // type d'adresse BLE (public / aléatoire)
  char hr_name[24] = {};
  bool wifi_enabled = false;
  char wifi_ssid[33] = {};
  char wifi_pass[65] = {};
  bool ota_auto_check = true;
};

class SettingsStore {
 public:
  static bool load(Settings* s);  // faux si rien d'enregistré (valeurs par défaut gardées)
  static void save(const Settings& s);
  static void loadServices(ServiceSettings* s);
  static void saveServices(const ServiceSettings& s);
};

}  // namespace app
