// Services factices du simulateur : Bluetooth, Wi-Fi et OTA scriptés.
#pragma once

#include <cstdio>
#include <cstring>

#include "app/app_model.h"

namespace sim {

class FakeServices : public app::Services {
 public:
  uint8_t hr = 0;           // FC simulée (0 = pas de capteur)
  bool hr_connected = false;
  app::BleData ble;
  app::WifiData wifi;
  app::OtaData ota;
  int saves = 0;

  FakeServices() {
    std::snprintf(ota.current, sizeof ota.current, "%s", FW_VERSION);
    std::snprintf(ota.build_date, sizeof ota.build_date, "%s", FW_BUILD_DATE);
    std::snprintf(ota.partition, sizeof ota.partition, "app0");
    ota.free_heap = 182000;
    ota.free_psram = 7900000;
  }

  void handle(const app::UiCommand& c) override {
    using app::Cmd;
    switch (c.type) {
      case Cmd::HrScan: {
        ble.hr_scanning = false;
        const char* names[] = {"Polar H10 A1B2C3", "Garmin HRM-Pro", "Wahoo TICKR"};
        const char* addrs[] = {"c4:7c:8d:6a:01:02", "e8:12:34:56:78:9a", "f0:aa:bb:cc:dd:ee"};
        const int8_t rssi[] = {-48, -63, -77};
        ble.n_hr_found = 3;
        for (int i = 0; i < 3; ++i) {
          std::snprintf(ble.hr_found[i].name, sizeof ble.hr_found[i].name, "%s", names[i]);
          std::snprintf(ble.hr_found[i].addr, sizeof ble.hr_found[i].addr, "%s", addrs[i]);
          ble.hr_found[i].rssi = rssi[i];
        }
        break;
      }
      case Cmd::HrPair:
        for (int i = 0; i < ble.n_hr_found; ++i) {
          if (std::strcmp(ble.hr_found[i].addr, c.s1) == 0) {
            std::snprintf(ble.hr_name, sizeof ble.hr_name, "%s", ble.hr_found[i].name);
            std::snprintf(ble.hr_addr, sizeof ble.hr_addr, "%s", c.s1);
          }
        }
        hr_connected = true;
        ble.hr_battery = 80;
        if (hr == 0) hr = 128;
        break;
      case Cmd::HrForget:
        ble.hr_name[0] = ble.hr_addr[0] = 0;
        hr_connected = false;
        hr = 0;
        break;
      case Cmd::BleSetName:
        std::snprintf(ble.adv_name, sizeof ble.adv_name, "%s", c.s1);
        break;
      case Cmd::BleSetOptions:
        ble.svc_ftms = c.i & app::ble_option::kFtms;
        ble.svc_cps = c.i & app::ble_option::kCps;
        ble.svc_csc = c.i & app::ble_option::kCsc;
        ble.send_cadence = c.i & app::ble_option::kCadence;
        ble.send_power = c.i & app::ble_option::kPower;
        ble.send_resistance = c.i & app::ble_option::kResistance;
        break;
      case Cmd::BleDisconnect:
        ble.n_centrals = 0;
        break;
      case Cmd::WifiEnable:
        wifi.enabled = c.i != 0;
        wifi.state = wifi.enabled ? app::WifiState::Disconnected : app::WifiState::Off;
        break;
      case Cmd::WifiScan: {
        const char* ssids[] = {"Maison", "Maison-5G", "Livebox-1234", "Guest"};
        const int8_t rssi[] = {-42, -55, -71, -80};
        const bool sec[] = {true, true, true, false};
        wifi.n_found = 4;
        for (int i = 0; i < 4; ++i) {
          std::snprintf(wifi.found[i].ssid, sizeof wifi.found[i].ssid, "%s", ssids[i]);
          wifi.found[i].rssi = rssi[i];
          wifi.found[i].secure = sec[i];
        }
        break;
      }
      case Cmd::WifiConnect:
        std::snprintf(wifi.ssid, sizeof wifi.ssid, "%s", c.s1);
        wifi.state = app::WifiState::Connected;
        std::snprintf(wifi.ip, sizeof wifi.ip, "192.168.1.42");
        wifi.rssi = -45;
        break;
      case Cmd::WifiForget:
        wifi.ssid[0] = 0;
        wifi.state = wifi.enabled ? app::WifiState::Disconnected : app::WifiState::Off;
        break;
      case Cmd::OtaCheck:
        ota.state = app::OtaState::Available;
        std::snprintf(ota.latest, sizeof ota.latest, "v0.2.0");
        std::snprintf(ota.notes, sizeof ota.notes,
                      "- New Training programs\n- Faster heart rate reconnection\n- Bug fixes");
        break;
      case Cmd::OtaInstall:
        ota.state = app::OtaState::Downloading;
        ota.progress = 40;
        break;
      case Cmd::OtaSetAutoCheck:
        ota.auto_check = c.i != 0;
        break;
      default:
        break;
    }
  }

  void fill(app::LiveData& d) override {
    d.ble = ble;
    d.ble.hr_connected = hr_connected;
    d.wifi = wifi;
    d.ota = ota;
  }

  uint8_t heartRate() override { return hr_connected ? hr : 0; }
  void saveSettings(const app::Settings&) override { ++saves; }
};

}  // namespace sim
