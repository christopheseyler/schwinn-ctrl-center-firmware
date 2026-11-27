// Déroulement d'une séance (RPM Session libre ou Training Session guidée).
//
//   Idle --prepare--> Ready --start--> Running <--pause/resume--> Paused
//                                         \--stop / fin du programme--> Finished --close--> Idle
//
// En Running, le chrono ne tourne que pendant le pédalage (pause automatique
// de RideMetrics). En Paused (pause manuelle), rien n'avance.
#pragma once

#include <cstddef>
#include <cstdint>

#include "profile.h"
#include "ride_metrics.h"
#include "workout.h"

namespace ic800 {

enum class SessionState : uint8_t { Idle, Ready, Running, Paused, Finished };
enum class SessionKind : uint8_t { Free, Training };

struct SessionInputs {
  float power_w = 0.0f;
  float cadence_rpm = 0.0f;
  float intensity_pct = 0.0f;
  uint8_t hr_bpm = 0;  // 0 = pas de capteur de FC
  bool pedaling = false;
};

class SessionController {
 public:
  static constexpr size_t kHistory = 600;  // 10 min à 1 point par seconde
  using History = HistoryBuffer<float, kHistory>;

  void setProfile(const Profile& p);
  const Profile& profile() const { return profile_; }
  void setRideConfig(const RideConfig& cfg);

  // Prépare une nouvelle séance et remet tout à zéro.
  void prepare(SessionKind kind, const Workout* w = nullptr);
  void start();
  void pause();
  void resume();
  void togglePause();
  void stop();
  void skipBlock();
  void close();

  void update(const SessionInputs& in, float dt_s);

  SessionState state() const { return state_; }
  SessionKind kind() const { return kind_; }
  bool started() const { return started_; }  // au moins un tour de pédale depuis Start
  bool timerRunning() const { return state_ == SessionState::Running && metrics_.running(); }
  // Pause automatique (arrêt du pédalage après le départ).
  bool autoPaused() const {
    return state_ == SessionState::Running && started_ && !metrics_.running();
  }

  const RideMetrics& metrics() const { return metrics_; }
  const WorkoutRunner& workout() const { return runner_; }
  float maxCadenceRpm() const { return max_cadence_; }
  float avgIntensityPct() const;

  const History& cadenceHistory() const { return hist_cadence_; }
  const History& intensityHistory() const { return hist_intensity_; }
  const History& heartRateHistory() const { return hist_hr_; }  // 0 = pas de FC
  const History& powerHistory() const { return hist_power_; }

 private:
  void resetData();

  Profile profile_;
  RideConfig ride_cfg_;
  SessionState state_ = SessionState::Idle;
  SessionKind kind_ = SessionKind::Free;
  const Workout* workout_ = nullptr;
  bool started_ = false;

  RideMetrics metrics_;
  WorkoutRunner runner_;

  float max_cadence_ = 0.0f;
  double intensity_sum_ = 0.0;
  float intensity_s_ = 0.0f;
  float history_accum_s_ = 0.0f;
  History hist_cadence_;
  History hist_intensity_;
  History hist_hr_;
  History hist_power_;
};

}  // namespace ic800
