// Encodage / décodage des caractéristiques BLE (spécifications Bluetooth SIG)
// sans dépendance à la pile BLE, pour pouvoir les tester sur PC.
//
//  - FTMS 0x1826 : Indoor Bike Data 0x2AD2, Feature 0x2ACC, Control Point
//    0x2AD9, Status 0x2ADA, plages 0x2AD6 / 0x2AD8
//  - Cycling Power 0x1818 : Measurement 0x2A63, Feature 0x2A65
//  - CSC 0x1816 : Measurement 0x2A5B, Feature 0x2A5C
//  - Heart Rate 0x180D : Measurement 0x2A37
//
// Toutes les fonctions encode* retournent la taille écrite, ou 0 si le
// tampon est trop petit.
#pragma once

#include <cstddef>
#include <cstdint>

namespace ic800 {
namespace ble {

// Charge utile max d'une notification avec le MTU par défaut (23 - 3).
constexpr size_t kDefaultNotifyMax = 20;

// ---------------------------------------------------------------- FTMS

// Indoor Bike Data. Chaque champ n'est présent que si son has_* est vrai.
// La vitesse instantanée est présente quand le bit 0 ("More Data") vaut 0.
struct IndoorBikeData {
  bool has_speed = false;
  float speed_kmh = 0.0f;  // résolution 0,01 km/h
  bool has_avg_speed = false;
  float avg_speed_kmh = 0.0f;
  bool has_cadence = false;
  float cadence_rpm = 0.0f;  // résolution 0,5 rpm
  bool has_avg_cadence = false;
  float avg_cadence_rpm = 0.0f;
  bool has_distance = false;
  uint32_t distance_m = 0;  // 24 bits
  bool has_resistance = false;
  int16_t resistance_level = 0;
  bool has_power = false;
  int16_t power_w = 0;
  bool has_avg_power = false;
  int16_t avg_power_w = 0;
  bool has_energy = false;
  uint16_t energy_total_kcal = 0;
  uint16_t energy_per_hour_kcal = 0;
  uint8_t energy_per_minute_kcal = 0;
  bool has_hr = false;
  uint8_t hr_bpm = 0;
  bool has_met = false;
  float met = 0.0f;  // résolution 0,1
  bool has_elapsed = false;
  uint16_t elapsed_s = 0;
  bool has_remaining = false;
  uint16_t remaining_s = 0;
};

namespace ibd_flags {
constexpr uint16_t kMoreData = 1u << 0;
constexpr uint16_t kAvgSpeed = 1u << 1;
constexpr uint16_t kCadence = 1u << 2;
constexpr uint16_t kAvgCadence = 1u << 3;
constexpr uint16_t kDistance = 1u << 4;
constexpr uint16_t kResistance = 1u << 5;
constexpr uint16_t kPower = 1u << 6;
constexpr uint16_t kAvgPower = 1u << 7;
constexpr uint16_t kEnergy = 1u << 8;
constexpr uint16_t kHeartRate = 1u << 9;
constexpr uint16_t kMet = 1u << 10;
constexpr uint16_t kElapsed = 1u << 11;
constexpr uint16_t kRemaining = 1u << 12;
}  // namespace ibd_flags

size_t encodeIndoorBikeData(const IndoorBikeData& d, uint8_t* out, size_t cap);
bool decodeIndoorBikeData(const uint8_t* data, size_t len, IndoorBikeData* out);

// Fitness Machine Feature : deux mots de 32 bits.
namespace ftms_feature {
constexpr uint32_t kAvgSpeed = 1u << 0;
constexpr uint32_t kCadence = 1u << 1;
constexpr uint32_t kTotalDistance = 1u << 2;
constexpr uint32_t kResistanceLevel = 1u << 7;
constexpr uint32_t kExpendedEnergy = 1u << 9;
constexpr uint32_t kHeartRate = 1u << 10;
constexpr uint32_t kElapsedTime = 1u << 12;
constexpr uint32_t kPowerMeasurement = 1u << 14;
}  // namespace ftms_feature

namespace ftms_target {
constexpr uint32_t kResistance = 1u << 2;
constexpr uint32_t kPower = 1u << 3;
constexpr uint32_t kIndoorBikeSimulation = 1u << 13;
}  // namespace ftms_target

size_t encodeFtmsFeature(uint32_t machine, uint32_t target, uint8_t* out, size_t cap);

// Supported Resistance Level Range / Supported Power Range :
// min (sint16), max (sint16), incrément (uint16).
size_t encodeSupportedRange(int16_t min, int16_t max, uint16_t increment, uint8_t* out,
                            size_t cap);

enum class FtmsOp : uint8_t {
  RequestControl = 0x00,
  Reset = 0x01,
  SetTargetSpeed = 0x02,
  SetTargetInclination = 0x03,
  SetTargetResistance = 0x04,
  SetTargetPower = 0x05,
  SetTargetHeartRate = 0x06,
  StartOrResume = 0x07,
  StopOrPause = 0x08,
  SetIndoorBikeSimulation = 0x11,
  SetWheelCircumference = 0x12,
  SpinDownControl = 0x13,
  SetTargetedCadence = 0x14,
  ResponseCode = 0x80,
};

enum class FtmsResult : uint8_t {
  Success = 0x01,
  NotSupported = 0x02,
  InvalidParameter = 0x03,
  OperationFailed = 0x04,
  ControlNotPermitted = 0x05,
};

namespace ftms_status {
constexpr uint8_t kReset = 0x01;
constexpr uint8_t kStoppedOrPaused = 0x02;
constexpr uint8_t kStartedOrResumed = 0x04;
constexpr uint8_t kTargetPowerChanged = 0x08;
constexpr uint8_t kIndoorBikeSimulationChanged = 0x12;
constexpr uint8_t kControlPermissionLost = 0xFF;
}  // namespace ftms_status

// Consignes reçues de l'appli. Le frein étant manuel, elles ne sont
// qu'affichées comme indication au cycliste.
struct FtmsHints {
  bool has_target_power = false;
  int16_t target_power_w = 0;
  bool has_simulation = false;
  float grade_pct = 0.0f;
  float wind_mps = 0.0f;
  float crr = 0.0f;
  float cw = 0.0f;
  bool started = false;
  uint32_t generation = 0;  // incrémenté à chaque changement
};

// Machine à états du Control Point (une instance par serveur).
class FtmsControlHandler {
 public:
  // accept_targets : accepter (pour les afficher) les consignes de puissance
  // et de simulation ; sinon elles reçoivent "Op Code not supported".
  explicit FtmsControlHandler(bool accept_targets = true) : accept_targets_(accept_targets) {}

  void setAcceptTargets(bool accept) { accept_targets_ = accept; }

  // Traite une écriture sur le Control Point. Remplit la réponse (à
  // indiquer sur 0x2AD9) et, si besoin, une notification de statut (0x2ADA).
  // Retourne la taille de la réponse.
  size_t handle(const uint8_t* req, size_t len, uint8_t* resp, size_t resp_cap,
                uint8_t* status, size_t status_cap, size_t* status_len);

  void onClientDisconnected() { has_control_ = false; }
  bool hasControl() const { return has_control_; }
  const FtmsHints& hints() const { return hints_; }

 private:
  bool accept_targets_;
  bool has_control_ = false;
  FtmsHints hints_;
};

// ---------------------------------------------------------- Cycling Power

namespace cps_feature {
constexpr uint32_t kCrankRevolutionData = 1u << 3;
}

size_t encodeCyclingPowerMeasurement(int16_t power_w, bool has_crank, uint16_t crank_revs,
                                     uint16_t last_crank_event_1024, uint8_t* out, size_t cap);
size_t encodeCyclingPowerFeature(uint32_t features, uint8_t* out, size_t cap);

// ------------------------------------------------------------------- CSC

namespace csc_feature {
constexpr uint16_t kCrankRevolutionData = 1u << 1;
}

size_t encodeCscMeasurement(uint16_t crank_revs, uint16_t last_crank_event_1024, uint8_t* out,
                            size_t cap);
size_t encodeCscFeature(uint16_t features, uint8_t* out, size_t cap);

// ------------------------------------------------------------ Heart Rate

struct HeartRateMeasurement {
  static constexpr size_t kMaxRr = 9;
  uint16_t bpm = 0;
  bool contact_supported = false;
  bool contact_detected = false;
  bool has_energy = false;
  uint16_t energy_kj = 0;
  uint8_t rr_count = 0;
  uint16_t rr_1024[kMaxRr] = {};  // intervalles RR en 1/1024 s
};

bool decodeHeartRateMeasurement(const uint8_t* data, size_t len, HeartRateMeasurement* out);
// Relais minimal : FC sur 8 bits.
size_t encodeHeartRateMeasurement(uint8_t bpm, uint8_t* out, size_t cap);

}  // namespace ble
}  // namespace ic800
