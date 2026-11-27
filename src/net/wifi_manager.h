// Wi-Fi en mode station : activation, scan, connexion, reconnexion, oubli.
// Les appels ne bloquent pas (scan asynchrone, connexion par événements).
#pragma once

#include <freertos/FreeRTOS.h>
#include <freertos/semphr.h>

#include "app/live_data.h"
#include "app/settings_store.h"

namespace net {

class WifiManager {
 public:
  void begin(app::ServiceSettings* cfg);  // cfg : identifiants mémorisés (modifiés ici)
  void setEnabled(bool on);
  void scan();
  void connect(const char* ssid, const char* pass);
  void forget();
  void poll();  // fin de scan, reconnexion
  void fill(app::WifiData& out);
  bool connected() const { return state_ == app::WifiState::Connected; }

 private:
  void startConnect();
  void lock() const { xSemaphoreTake(mutex_, portMAX_DELAY); }
  void unlock() const { xSemaphoreGive(mutex_); }

  app::ServiceSettings* cfg_ = nullptr;
  SemaphoreHandle_t mutex_ = nullptr;
  volatile app::WifiState state_ = app::WifiState::Off;
  bool scanning_ = false;
  uint8_t n_found_ = 0;
  app::WifiNetwork found_[app::WifiData::kMaxFound];
  uint32_t connect_started_ms_ = 0;
  uint32_t last_retry_ms_ = 0;
};

}  // namespace net
