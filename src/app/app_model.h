// Cœur de l'application, sans matériel : capteurs -> cadence, intensité et
// puissance ; séance ; commandes de l'interface ; réglages ; assistant de
// calibration de l'intensité. Partagé par le firmware et le simulateur PC.
//
// Les parties propres à la plate-forme (Bluetooth, Wi-Fi, OTA, stockage NVS)
// passent par l'interface Services.
#pragma once

#include <cstdint>

#include "app/live_data.h"
#include "cadence.h"
#include "intensity.h"
#include "power_model.h"
#include "session.h"

namespace app {

class Services {
 public:
  virtual ~Services() = default;
  // Commandes Bluetooth, Wi-Fi et mise à jour.
  virtual void handle(const UiCommand& cmd) = 0;
  // Remplit d.ble, d.wifi et d.ota.
  virtual void fill(LiveData& d) = 0;
  // FC du capteur connecté, 0 s'il n'y en a pas.
  virtual uint8_t heartRate() = 0;
  virtual void saveSettings(const Settings& s) { (void)s; }
};

class AppModel {
 public:
  static constexpr float kSessionPeriodS = 0.25f;  // séance mise à jour à 4 Hz

  explicit AppModel(Services* services);

  void loadSettings(const Settings& s);
  const Settings& settings() const { return settings_; }

  // Tâche capteurs.
  void onPulse(uint64_t t_us);  // horodatage d'une fermeture du reed
  void onAngle(float raw);      // angle brut déroulé (~50 Hz)
  void setSensorStatus(bool ok, uint32_t i2c_errors);
  void update(uint64_t now_us);

  void handle(const UiCommand& cmd);
  void snapshot(LiveData* out) const;
  void histories(Histories* out) const;

  bool sessionActive() const;
  float powerW() const { return power_w_; }
  float cadenceRpm() const { return cadence_rpm_; }
  float intensityPct() const { return intensity_pct_; }
  const ic800::CadenceCalculator& cadence() const { return cadence_; }
  const ic800::SessionController& session() const { return session_; }

 private:
  void applySettings();
  void fillSession(LiveData& d) const;

  Services* services_;
  Settings settings_;
  ic800::CadenceCalculator cadence_;
  ic800::IntensityFilter filter_;
  ic800::IntensityDisplay display_;
  ic800::PowerModel power_;
  ic800::SessionController session_;
  CalibrationData calib_;
  int workout_index_ = -1;

  uint64_t last_us_ = 0;
  bool has_last_ = false;
  float session_accum_s_ = 0.0f;
  float cadence_rpm_ = 0.0f;
  float intensity_pct_ = -1.0f;
  float power_w_ = 0.0f;
  bool pedaling_ = false;
  bool sensor_ok_ = false;
  uint32_t i2c_errors_ = 0;
  uint32_t seq_ = 0;
};

}  // namespace app
