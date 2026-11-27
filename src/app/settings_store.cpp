#include "app/settings_store.h"

#include <Preferences.h>

#include <cstring>

namespace app {

namespace {

constexpr const char* kNamespace = "ic800";
constexpr uint8_t kVersion = 1;

void getStr(Preferences& p, const char* key, char* dst, size_t cap) {
  const size_t n = p.getString(key, dst, cap);
  if (n == 0) return;
  dst[cap - 1] = 0;
}

}  // namespace

bool SettingsStore::load(Settings* s) {
  Preferences p;
  if (!p.begin(kNamespace, true)) return false;
  const bool present = p.getUChar("ver", 0) == kVersion;
  if (present) {
    s->profile.gender = p.getUChar("gender", 0) ? ic800::Gender::Female : ic800::Gender::Male;
    s->profile.weight_kg = p.getFloat("weight", s->profile.weight_kg);
    s->profile.height_cm = p.getFloat("height", s->profile.height_cm);
    s->profile.age = p.getUChar("age", s->profile.age);
    s->profile.hr_max = p.getUChar("hrmax", s->profile.hr_max);
    s->profile.ftp_w = p.getUShort("ftp", s->profile.ftp_w);
    s->brightness = p.getUChar("bright", s->brightness);
    s->sleep_s = p.getUShort("sleep", s->sleep_s);
    s->pulses_per_rev = p.getFloat("ppr", s->pulses_per_rev);
    s->power_scale = p.getFloat("pscale", s->power_scale);
    s->intensity_cal.raw_loose = p.getFloat("cal_lo", 0.0f);
    s->intensity_cal.raw_tight = p.getFloat("cal_hi", 0.0f);
  }
  p.end();
  return present;
}

void SettingsStore::save(const Settings& s) {
  Preferences p;
  if (!p.begin(kNamespace, false)) return;
  p.putUChar("ver", kVersion);
  p.putUChar("gender", s.profile.gender == ic800::Gender::Female ? 1 : 0);
  p.putFloat("weight", s.profile.weight_kg);
  p.putFloat("height", s.profile.height_cm);
  p.putUChar("age", s.profile.age);
  p.putUChar("hrmax", s.profile.hr_max);
  p.putUShort("ftp", s.profile.ftp_w);
  p.putUChar("bright", s.brightness);
  p.putUShort("sleep", s.sleep_s);
  p.putFloat("ppr", s.pulses_per_rev);
  p.putFloat("pscale", s.power_scale);
  p.putFloat("cal_lo", s.intensity_cal.raw_loose);
  p.putFloat("cal_hi", s.intensity_cal.raw_tight);
  p.end();
}

void SettingsStore::loadServices(ServiceSettings* s) {
  Preferences p;
  if (!p.begin(kNamespace, true)) return;
  getStr(p, "ble_name", s->ble_name, sizeof s->ble_name);
  s->ble_options = p.getInt("ble_opts", s->ble_options);
  getStr(p, "hr_addr", s->hr_addr, sizeof s->hr_addr);
  s->hr_addr_type = p.getUChar("hr_type", s->hr_addr_type);
  getStr(p, "hr_name", s->hr_name, sizeof s->hr_name);
  s->wifi_enabled = p.getBool("wifi_on", s->wifi_enabled);
  getStr(p, "wifi_ssid", s->wifi_ssid, sizeof s->wifi_ssid);
  getStr(p, "wifi_pass", s->wifi_pass, sizeof s->wifi_pass);
  s->ota_auto_check = p.getBool("ota_auto", s->ota_auto_check);
  p.end();
}

void SettingsStore::saveServices(const ServiceSettings& s) {
  Preferences p;
  if (!p.begin(kNamespace, false)) return;
  p.putString("ble_name", s.ble_name);
  p.putInt("ble_opts", s.ble_options);
  p.putString("hr_addr", s.hr_addr);
  p.putUChar("hr_type", s.hr_addr_type);
  p.putString("hr_name", s.hr_name);
  p.putBool("wifi_on", s.wifi_enabled);
  p.putString("wifi_ssid", s.wifi_ssid);
  p.putString("wifi_pass", s.wifi_pass);
  p.putBool("ota_auto", s.ota_auto_check);
  p.end();
}

}  // namespace app
