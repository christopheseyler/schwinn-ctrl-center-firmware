// Données échangées entre l'application (capteurs, séance, BLE, Wi-Fi, OTA)
// et l'interface. L'interface ne touche jamais au matériel : elle lit un
// instantané LiveData et envoie des UiCommand. Le même code d'interface
// tourne ainsi sur l'ESP32 et dans le simulateur PC (tools/ui_sim).
#pragma once

#include <cstddef>
#include <cstdint>

#include "intensity.h"
#include "profile.h"
#include "session.h"
#include "workout.h"

namespace app {

struct SensorData {
  float cadence_rpm = 0.0f;     // lissée (1 s)
  float intensity_pct = 0.0f;   // 0..100, -1 si non calibrée
  int intensity_shown = 0;      // valeur entière affichée (hystérésis)
  float power_w = 0.0f;
  bool pedaling = false;
  float raw_angle = 0.0f;       // angle brut du capteur (points 12 bits, déroulé)
  float pulse_hz = 0.0f;
  uint32_t pulses = 0;
  uint32_t i2c_errors = 0;
  bool sensor_ok = false;
  uint8_t hr_bpm = 0;           // 0 = pas de capteur de FC
};

struct WorkoutData {
  bool active = false;
  int index = -1;               // dans builtinWorkouts()
  char block_label[24] = {};
  ic800::BlockKind block_kind = ic800::BlockKind::Steady;
  float block_remaining_s = 0.0f;
  float total_remaining_s = 0.0f;
  float progress = 0.0f;
  int countdown = 0;
  uint32_t block_changes = 0;
  size_t block_index = 0;
  size_t n_targets = 0;
  ic800::TargetStatus targets[ic800::Block::kMaxTargets];
  bool has_next = false;
  char next_label[24] = {};
  uint16_t next_duration_s = 0;
  float compliance[ic800::kTargetMetricCount] = {-1, -1, -1, -1};
};

struct SessionData {
  ic800::SessionState state = ic800::SessionState::Idle;
  ic800::SessionKind kind = ic800::SessionKind::Free;
  bool started = false;
  bool auto_paused = false;
  float elapsed_s = 0.0f;
  float kcal = 0.0f;
  float distance_m = 0.0f;
  float avg_cadence = 0.0f;
  float max_cadence = 0.0f;
  float avg_intensity = 0.0f;
  float avg_power = 0.0f;
  float max_power = 0.0f;
  uint8_t avg_hr = 0;
  uint8_t max_hr = 0;
  WorkoutData workout;
};

struct Histories {
  static constexpr size_t kCapacity = ic800::SessionController::kHistory;
  uint16_t size = 0;
  float cadence[kCapacity] = {};
  float intensity[kCapacity] = {};
  float hr[kCapacity] = {};
  float power[kCapacity] = {};
};

struct BleDevice {
  char name[24] = {};
  char addr[18] = {};
  int8_t rssi = 0;
};

struct BleData {
  static constexpr size_t kMaxFound = 8;
  static constexpr size_t kMaxCentrals = 3;
  bool hr_scanning = false;
  uint8_t n_hr_found = 0;
  BleDevice hr_found[kMaxFound];
  char hr_name[24] = {};        // capteur mémorisé ("" si aucun)
  char hr_addr[18] = {};
  bool hr_connected = false;
  uint8_t hr_battery = 0;       // %, 0 si inconnu
  char adv_name[24] = "Schwinn IC8";
  uint8_t n_centrals = 0;
  BleDevice centrals[kMaxCentrals];
  bool svc_ftms = true;
  bool svc_cps = true;
  bool svc_csc = true;
  bool send_cadence = true;
  bool send_power = true;
  bool send_resistance = true;
};

enum class WifiState : uint8_t { Off, Disconnected, Connecting, Connected, Failed };

struct WifiNetwork {
  char ssid[33] = {};
  int8_t rssi = 0;
  bool secure = false;
};

struct WifiData {
  static constexpr size_t kMaxFound = 12;
  bool enabled = false;
  bool scanning = false;
  uint8_t n_found = 0;
  WifiNetwork found[kMaxFound];
  WifiState state = WifiState::Off;
  char ssid[33] = {};
  char ip[16] = {};
  int8_t rssi = 0;
};

enum class OtaState : uint8_t { Idle, Checking, UpToDate, Available, Downloading, Verifying, Rebooting, Error };

struct OtaData {
  OtaState state = OtaState::Idle;
  char current[32] = {};
  char build_date[24] = {};
  char latest[32] = {};
  char notes[512] = {};
  uint8_t progress = 0;         // %
  char error[64] = {};
  bool auto_check = true;
  uint32_t free_heap = 0;
  uint32_t free_psram = 0;
  uint32_t uptime_s = 0;
  char partition[17] = {};
};

// Assistant de calibration de l'intensité.
struct CalibrationData {
  bool loose_captured = false;
  bool tight_captured = false;
  float raw_loose = 0.0f;
  float raw_tight = 0.0f;
  bool span_ok = false;         // écart suffisant (IntensityCalibration::kMinSpan)
};

struct Settings {
  ic800::Profile profile;
  uint8_t brightness = 80;      // %
  uint16_t sleep_s = 300;       // mise en veille hors séance, 0 = jamais
  float pulses_per_rev = 4.0f;
  float power_scale = 1.0f;
  ic800::IntensityCalibration intensity_cal;
  bool power_calibrated = false;
};

struct LiveData {
  uint32_t seq = 0;
  SensorData sensors;
  SessionData session;
  Settings settings;
  CalibrationData calibration;
  BleData ble;
  WifiData wifi;
  OtaData ota;
};

enum class Cmd : uint8_t {
  // Séance
  PrepareFree,
  PrepareTraining,   // i = index du programme
  Start,
  TogglePause,
  Stop,
  SkipBlock,
  CloseSession,
  // Réglages
  SetProfile,        // profile
  SetDisplay,        // i = luminosité %, j = veille (s)
  SetBike,           // f1 = impulsions/tour, f2 = facteur de puissance
  CalCaptureLoose,
  CalCaptureTight,
  CalSave,
  CalCancel,
  // Bluetooth
  HrScan,
  HrPair,            // s1 = adresse
  HrForget,
  BleDisconnect,     // s1 = adresse
  BleSetName,        // s1 = nom
  BleSetOptions,     // i = masque d'options (BleOption)
  // Wi-Fi
  WifiEnable,        // i = 0 / 1
  WifiScan,
  WifiConnect,       // s1 = SSID, s2 = mot de passe
  WifiForget,
  // Mise à jour
  OtaCheck,
  OtaInstall,
  OtaSetAutoCheck,   // i = 0 / 1
  // Divers
  Wake,
};

namespace ble_option {
constexpr int32_t kFtms = 1 << 0;
constexpr int32_t kCps = 1 << 1;
constexpr int32_t kCsc = 1 << 2;
constexpr int32_t kCadence = 1 << 3;
constexpr int32_t kPower = 1 << 4;
constexpr int32_t kResistance = 1 << 5;
}  // namespace ble_option

struct UiCommand {
  Cmd type = Cmd::Wake;
  int32_t i = 0;
  int32_t j = 0;
  float f1 = 0.0f;
  float f2 = 0.0f;
  ic800::Profile profile;
  char s1[33] = {};
  char s2[65] = {};
};

// Ce que l'interface attend de l'application (ESP32 ou simulateur).
class Backend {
 public:
  virtual ~Backend() = default;
  virtual void snapshot(LiveData* out) = 0;
  virtual void histories(Histories* out) = 0;
  virtual void send(const UiCommand& cmd) = 0;
};

}  // namespace app
