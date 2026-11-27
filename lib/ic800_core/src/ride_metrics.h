// Cumuls d'une séance (temps, distance, énergie, moyennes) et utilitaires.
#pragma once

#include <cstddef>
#include <cstdint>

#include "profile.h"

namespace ic800 {

struct RideConfig {
  float rider_mass_kg = 75.0f;
  float bike_mass_kg = 8.0f;     // vélo "virtuel" pour la vitesse simulée
  float auto_pause_s = 3.0f;     // pause auto après 3 s sans pédaler
  float efficiency = 0.24f;      // rendement musculaire pour les kcal sans FC
};

struct RideSample {
  float power_w = 0.0f;
  float cadence_rpm = 0.0f;
  float speed_kmh = 0.0f;
  uint8_t hr_bpm = 0;  // 0 = pas de FC
  bool pedaling = false;
};

class RideMetrics {
 public:
  explicit RideMetrics(const RideConfig& cfg = RideConfig()) : cfg_(cfg) {}

  void setConfig(const RideConfig& cfg) { cfg_ = cfg; }
  const RideConfig& config() const { return cfg_; }

  // Avec un profil, les kcal suivent la FC quand elle est disponible
  // (formule de Keytel), et le travail mécanique sinon. Sans profil :
  // travail mécanique seul.
  void setProfile(const Profile& p);
  bool hasProfile() const { return has_profile_; }

  // À appeler à intervalle régulier (dt en secondes).
  void update(const RideSample& s, float dt_s);
  void reset();

  bool running() const { return running_; }
  float elapsedS() const { return elapsed_s_; }
  float distanceM() const { return distance_m_; }
  float energyKJ() const { return energy_j_ / 1000.0f; }
  float kcal() const;
  float avgPowerW() const;
  float maxPowerW() const { return max_power_w_; }
  float avgCadenceRpm() const;
  float avgSpeedKmh() const;
  uint8_t avgHrBpm() const;
  uint8_t maxHrBpm() const { return max_hr_; }

 private:
  RideConfig cfg_;
  Profile profile_;
  bool has_profile_ = false;
  bool running_ = false;
  float idle_s_ = 0.0f;
  float elapsed_s_ = 0.0f;
  float distance_m_ = 0.0f;
  float energy_j_ = 0.0f;
  double kcal_ = 0.0;
  float max_power_w_ = 0.0f;
  double cadence_sum_ = 0.0;  // intégrale sur le temps de pédalage
  float pedaling_s_ = 0.0f;
  double hr_sum_ = 0.0;
  float hr_s_ = 0.0f;
  uint8_t max_hr_ = 0;
};

// Vitesse simulée sur le plat (km/h) : résout
// P = v × (Crr·m·g + ½·ρ·CdA·v²) par Newton.
float virtualSpeedKmh(float power_w, float total_mass_kg);

// Zone de FC 1..5 selon le % de FCmax (<60, 60-70, 70-80, 80-90, >=90).
// 0 si pas de FC.
uint8_t heartRateZone(uint8_t hr_bpm, uint8_t hr_max);

// Tampon circulaire de taille fixe pour les graphiques (du plus ancien au
// plus récent).
template <typename T, size_t N>
class HistoryBuffer {
 public:
  void push(const T& v) {
    data_[next_] = v;
    next_ = (next_ + 1) % N;
    if (size_ < N) ++size_;
  }
  void clear() {
    next_ = 0;
    size_ = 0;
  }
  size_t size() const { return size_; }
  static constexpr size_t capacity() { return N; }
  // i = 0 : le plus ancien.
  const T& at(size_t i) const { return data_[(next_ + N - size_ + i) % N]; }
  const T& newest() const { return at(size_ - 1); }

 private:
  T data_[N] = {};
  size_t next_ = 0;
  size_t size_ = 0;
};

}  // namespace ic800
