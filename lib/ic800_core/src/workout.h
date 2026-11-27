// Séances d'entraînement guidées : programmes découpés en blocs, chacun avec
// une durée et des consignes (cadence, intensité, puissance, zone de FC).
//
// Le frein étant manuel, la console ne pilote rien : elle indique au cycliste
// s'il est dans la plage visée, en dessous ou au-dessus.
#pragma once

#include <cstddef>
#include <cstdint>
#include <vector>

#include "profile.h"

namespace ic800 {

enum class TargetMetric : uint8_t { Cadence = 0, Intensity = 1, Power = 2, HeartRate = 3 };
constexpr size_t kTargetMetricCount = 4;

enum class BlockKind : uint8_t { WarmUp, Work, Recover, Steady, CoolDown };

// Consigne d'un bloc. Plage [lo, hi] au début du bloc, [lo_end, hi_end] à
// la fin (rampe linéaire ; identique au début si pas de rampe).
//  - Cadence : rpm ; Intensity : % ; Power : W, ou % de FTP si ftp_pct ;
//  - HeartRate : zones 1..5 (lo = zone mini, hi = zone maxi).
struct Target {
  TargetMetric metric = TargetMetric::Cadence;
  float lo = 0.0f;
  float hi = 0.0f;
  float lo_end = 0.0f;
  float hi_end = 0.0f;
  bool ftp_pct = false;
};

struct Block {
  static constexpr size_t kMaxTargets = 4;
  const char* label = "";
  BlockKind kind = BlockKind::Steady;
  uint16_t duration_s = 0;
  uint8_t n_targets = 0;
  Target targets[kMaxTargets] = {};

  const Target* find(TargetMetric m) const;
};

struct Workout {
  const char* name = "";
  const char* description = "";
  std::vector<Block> blocks;

  uint32_t totalSeconds() const;
  bool uses(TargetMetric m) const;
};

// Construction lisible des programmes intégrés.
class WorkoutBuilder {
 public:
  WorkoutBuilder(const char* name, const char* description);
  WorkoutBuilder& block(const char* label, BlockKind kind, uint16_t duration_s);
  WorkoutBuilder& cadence(float lo, float hi);
  WorkoutBuilder& intensity(float lo, float hi);
  WorkoutBuilder& intensityRamp(float lo, float hi, float lo_end, float hi_end);
  WorkoutBuilder& power(float lo_w, float hi_w);
  WorkoutBuilder& powerFtp(float lo_pct, float hi_pct);
  WorkoutBuilder& powerFtpRamp(float lo_pct, float hi_pct, float lo_end, float hi_end);
  WorkoutBuilder& hrZone(uint8_t lo, uint8_t hi);
  Workout build() const { return w_; }

 private:
  WorkoutBuilder& add(const Target& t);
  Workout w_;
};

// Programmes intégrés (workouts_builtin.cpp).
const std::vector<Workout>& builtinWorkouts();

enum class Compliance : uint8_t { NoData, Below, In, Above };

// Mesures instantanées fournies à chaque mise à jour.
struct Measures {
  float cadence_rpm = 0.0f;
  float intensity_pct = 0.0f;
  float power_w = 0.0f;
  uint8_t hr_bpm = 0;  // 0 = pas de capteur de FC
};

// État d'une consigne du bloc courant, prêt à afficher. Les bornes sont en
// unités affichées (rpm, %, W, bpm).
struct TargetStatus {
  TargetMetric metric = TargetMetric::Cadence;
  float lo = 0.0f;
  float hi = 0.0f;
  float value = 0.0f;  // valeur lissée
  Compliance state = Compliance::NoData;
};

// Bornes de FC (bpm) d'une zone 1..5, cohérentes avec heartRateZone().
void heartRateZoneBounds(uint8_t zone, uint8_t hr_max, float* lo_bpm, float* hi_bpm);

class WorkoutRunner {
 public:
  static constexpr float kSmoothingS = 3.0f;  // constante de temps du lissage
  static constexpr float kGraceS = 3.0f;      // début de bloc non compté dans le %
  static constexpr int kCountdownS = 3;

  void start(const Workout* w, const Profile& profile);
  void reset();

  // N'avance que si `running` (séance active, ni en pause ni en pause auto).
  void update(float dt_s, const Measures& m, bool running);
  void skipBlock();

  bool active() const { return w_ != nullptr && !finished_; }
  bool finished() const { return finished_; }
  const Workout* workout() const { return w_; }

  size_t blockIndex() const { return block_; }
  const Block* currentBlock() const;
  const Block* nextBlock() const;
  float blockElapsedS() const { return block_elapsed_s_; }
  float blockRemainingS() const;
  float totalElapsedS() const { return total_elapsed_s_; }
  float totalRemainingS() const;
  float progress() const;  // 0..1 sur toute la séance

  size_t targetCount() const { return n_status_; }
  const TargetStatus& target(size_t i) const { return status_[i]; }

  // Compte à rebours avant la fin du bloc : 3, 2, 1, sinon 0.
  int countdown() const;
  // Incrémenté à chaque changement de bloc (y compris Skip et fin).
  uint32_t blockChanges() const { return block_changes_; }

  // % du temps passé dans la plage, sur toute la séance, pour une grandeur.
  // Négatif si la grandeur n'a jamais été évaluée.
  float compliancePct(TargetMetric m) const;

 private:
  void enterBlock(size_t index);
  void evaluate();
  void resolveRange(const Target& t, float* lo, float* hi) const;

  const Workout* w_ = nullptr;
  Profile profile_;
  size_t block_ = 0;
  float block_elapsed_s_ = 0.0f;
  float total_elapsed_s_ = 0.0f;
  uint32_t block_changes_ = 0;
  bool finished_ = false;

  bool has_smooth_[kTargetMetricCount] = {};
  float smooth_[kTargetMetricCount] = {};

  TargetStatus status_[Block::kMaxTargets];
  size_t n_status_ = 0;

  float eval_s_[kTargetMetricCount] = {};
  float in_s_[kTargetMetricCount] = {};
};

}  // namespace ic800
