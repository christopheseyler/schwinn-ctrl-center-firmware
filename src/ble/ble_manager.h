// Bluetooth (NimBLE, central et périphérique en même temps).
//
// Périphérique : la console se présente comme un vélo connecté et un capteur.
//  - FTMS 0x1826 (applis : Zwift, Rouvy…) : Indoor Bike Data, Feature,
//    Control Point (consignes acquittées, affichées seulement), Status, plages ;
//  - Cycling Power 0x1818 et CSC 0x1816 (montres) ;
//  - relais de la FC 0x180D, Device Information 0x180A.
//  Services et données envoyées selon l'onglet Bluetooth des réglages.
//  La pile NimBLE précompilée de l'Arduino accepte 3 connexions au total :
//  3 applis ou montres, ou 2 si une ceinture cardio est appairée.
// Central : ceinture cardio (scan 0x180D, connexion, notifications 0x2A37,
// batterie 0x2A19, reconnexion automatique au capteur mémorisé).
#pragma once

#include <freertos/FreeRTOS.h>
#include <freertos/semphr.h>

#include <cstdint>

#include "app/live_data.h"
#include "app/settings_store.h"
#include "ble_protocol.h"

namespace ble {

// Données publiées (1 Hz) vers les applis et montres.
struct Sample {
  float power_w = 0.0f;
  float cadence_rpm = 0.0f;
  float speed_kmh = 0.0f;
  float distance_m = 0.0f;
  float intensity_pct = -1.0f;  // -1 : non calibrée
  float kcal = 0.0f;
  float elapsed_s = 0.0f;
  uint32_t crank_revs = 0;
  uint16_t last_crank_event_1024 = 0;
  uint8_t hr_bpm = 0;
};

class BleManager {
 public:
  static constexpr int kMaxCentrals = 3;  // sans ceinture appairée

  void begin(app::ServiceSettings* cfg);
  void publish(const Sample& s);
  void poll();  // reconnexion du capteur de FC

  void scanHr();
  void pairHr(const char* addr);
  void forgetHr();
  void disconnectAll();
  void setName(const char* name);
  void setOptions(int32_t options);

  uint8_t heartRate() const { return hr_connected_ ? hr_bpm_ : 0; }
  void fill(app::BleData& out);
  const ic800::ble::FtmsHints& hints() const { return ftms_.hints(); }

  // Rappels NimBLE (classes internes).
  void onCentralConnected(uint16_t handle, const char* addr);
  void onCentralDisconnected(uint16_t handle);
  void onScanResult(const char* name, const char* addr, uint8_t addr_type, int8_t rssi);
  void onScanEnd();
  void onHrNotify(const uint8_t* data, size_t len);
  void onHrBattery(const uint8_t* data, size_t len);
  void onHrDisconnected();
  void onControlPoint(const uint8_t* data, size_t len);

 private:
  void buildServer();
  bool acceptMoreCentrals() const;  // une place reste réservée à la ceinture appairée
  void startAdvertising();
  void connectHrTask();
  void maintainHr();
  static void hrTask(void* self);
  void lock() const { xSemaphoreTake(mutex_, portMAX_DELAY); }
  void unlock() const { xSemaphoreGive(mutex_); }

  app::ServiceSettings* cfg_ = nullptr;
  SemaphoreHandle_t mutex_ = nullptr;
  ic800::ble::FtmsControlHandler ftms_;

  struct Central {
    uint16_t handle;
    char addr[18];
  };
  Central centrals_[kMaxCentrals] = {};
  int n_centrals_ = 0;

  bool scanning_ = false;
  uint8_t n_found_ = 0;
  app::BleDevice found_[app::BleData::kMaxFound];
  uint8_t found_type_[app::BleData::kMaxFound] = {};

  volatile bool hr_connected_ = false;
  volatile uint8_t hr_bpm_ = 0;
  volatile uint8_t hr_battery_ = 0;
  volatile bool hr_connect_requested_ = false;
  uint8_t hr_addr_type_ = 0;
  uint32_t last_hr_attempt_ms_ = 0;
  bool hr_task_running_ = false;
  volatile uint32_t hr_notify_count_ = 0;
  volatile uint32_t hr_last_notify_ms_ = 0;
  uint32_t last_battery_ms_ = 0;
  uint32_t last_hr_report_ms_ = 0;
};

}  // namespace ble
