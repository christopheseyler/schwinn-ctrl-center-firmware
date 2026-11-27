#include "net/wifi_manager.h"

#include <WiFi.h>

#include <cstdio>
#include <cstring>

#include "app/settings_store.h"

namespace net {

namespace {

constexpr uint32_t kConnectTimeoutMs = 15000;
constexpr uint32_t kRetryMs = 30000;

}  // namespace

void WifiManager::begin(app::ServiceSettings* cfg) {
  cfg_ = cfg;
  mutex_ = xSemaphoreCreateMutex();
  WiFi.persistent(false);   // identifiants gardés dans nos propres réglages NVS
  WiFi.setAutoReconnect(true);
  setEnabled(cfg_->wifi_enabled);
}

void WifiManager::setEnabled(bool on) {
  cfg_->wifi_enabled = on;
  app::SettingsStore::saveServices(*cfg_);
  if (on) {
    WiFi.mode(WIFI_STA);
    WiFi.setSleep(true);  // économie radio, partage avec le Bluetooth
    state_ = app::WifiState::Disconnected;
    if (cfg_->wifi_ssid[0]) startConnect();
  } else {
    WiFi.disconnect(true);
    WiFi.mode(WIFI_OFF);
    state_ = app::WifiState::Off;
    lock();
    n_found_ = 0;
    scanning_ = false;
    unlock();
  }
}

void WifiManager::scan() {
  if (state_ == app::WifiState::Off) return;
  if (WiFi.scanNetworks(true /* asynchrone */) == WIFI_SCAN_FAILED) return;
  lock();
  scanning_ = true;
  unlock();
}

void WifiManager::connect(const char* ssid, const char* pass) {
  std::snprintf(cfg_->wifi_ssid, sizeof cfg_->wifi_ssid, "%s", ssid ? ssid : "");
  std::snprintf(cfg_->wifi_pass, sizeof cfg_->wifi_pass, "%s", pass ? pass : "");
  app::SettingsStore::saveServices(*cfg_);
  if (state_ == app::WifiState::Off) {
    setEnabled(true);
  } else {
    startConnect();
  }
}

void WifiManager::forget() {
  cfg_->wifi_ssid[0] = 0;
  cfg_->wifi_pass[0] = 0;
  app::SettingsStore::saveServices(*cfg_);
  if (state_ != app::WifiState::Off) {
    WiFi.disconnect(false, true);
    state_ = app::WifiState::Disconnected;
  }
}

void WifiManager::startConnect() {
  WiFi.disconnect(false);
  WiFi.begin(cfg_->wifi_ssid, cfg_->wifi_pass);
  state_ = app::WifiState::Connecting;
  connect_started_ms_ = millis();
  last_retry_ms_ = connect_started_ms_;
}

void WifiManager::poll() {
  if (state_ == app::WifiState::Off) return;
  // Fin du scan asynchrone.
  if (scanning_) {
    const int16_t n = WiFi.scanComplete();
    if (n >= 0 || n == WIFI_SCAN_FAILED) {
      lock();
      n_found_ = 0;
      for (int16_t i = 0; i < n && n_found_ < app::WifiData::kMaxFound; ++i) {
        const String ssid = WiFi.SSID(i);
        if (ssid.length() == 0) continue;  // réseau masqué
        bool dup = false;
        for (uint8_t k = 0; k < n_found_; ++k) dup |= std::strcmp(found_[k].ssid, ssid.c_str()) == 0;
        if (dup) continue;
        app::WifiNetwork& w = found_[n_found_++];
        std::snprintf(w.ssid, sizeof w.ssid, "%s", ssid.c_str());
        w.rssi = static_cast<int8_t>(WiFi.RSSI(i));
        w.secure = WiFi.encryptionType(i) != WIFI_AUTH_OPEN;
      }
      scanning_ = false;
      unlock();
      WiFi.scanDelete();
    }
  }
  // État de la connexion.
  const wl_status_t st = WiFi.status();
  if (st == WL_CONNECTED) {
    state_ = app::WifiState::Connected;
  } else if (state_ == app::WifiState::Connected) {
    state_ = app::WifiState::Disconnected;  // perdue : reconnexion auto du pilote
    last_retry_ms_ = millis();
  } else if (state_ == app::WifiState::Connecting) {
    if (st == WL_CONNECT_FAILED || st == WL_NO_SSID_AVAIL ||
        millis() - connect_started_ms_ > kConnectTimeoutMs) {
      state_ = app::WifiState::Failed;
      last_retry_ms_ = millis();
    }
  } else if (cfg_->wifi_ssid[0] && millis() - last_retry_ms_ > kRetryMs) {
    startConnect();  // nouvel essai périodique
  }
}

void WifiManager::fill(app::WifiData& out) {
  out.enabled = state_ != app::WifiState::Off;
  out.state = state_;
  std::snprintf(out.ssid, sizeof out.ssid, "%s", cfg_ ? cfg_->wifi_ssid : "");
  if (state_ == app::WifiState::Connected) {
    std::snprintf(out.ip, sizeof out.ip, "%s", WiFi.localIP().toString().c_str());
    out.rssi = static_cast<int8_t>(WiFi.RSSI());
  } else {
    out.ip[0] = 0;
    out.rssi = 0;
  }
  lock();
  out.scanning = scanning_;
  out.n_found = n_found_;
  for (uint8_t i = 0; i < n_found_; ++i) out.found[i] = found_[i];
  unlock();
}

}  // namespace net
