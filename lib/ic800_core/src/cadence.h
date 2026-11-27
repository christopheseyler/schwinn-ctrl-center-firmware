// Calcul de la cadence à partir des impulsions du capteur du volant.
//
// Le capteur du 800IC est sur l'axe du volant : il donne des impulsions de
// volant, pas de pédalier. Le seul paramètre utile est le nombre
// d'impulsions par tour de pédalier (rapport de courroie × impulsions par
// tour de volant), éventuellement non entier.
//
// Classe mono-thread : l'ISR empile les horodatages dans un tampon sans
// verrou, et la tâche capteurs les passe ici un par un.
#pragma once

#include <cstddef>
#include <cstdint>

namespace ic800 {

struct CadenceConfig {
  float pulses_per_crank_rev = 4.0f;   // mesuré sur le 800IC : 4 fermetures du reed par tour
  uint32_t min_period_us = 4000;       // anti-rebond : ignore > 250 Hz
  uint32_t stop_timeout_us = 3000000;  // plus d'impulsion depuis 3 s -> 0
  uint32_t avg_window_us = 1000000;    // fenêtre de la valeur lissée
};

class CadenceCalculator {
 public:
  explicit CadenceCalculator(const CadenceConfig& cfg = CadenceConfig());

  void setConfig(const CadenceConfig& cfg);
  const CadenceConfig& config() const { return cfg_; }
  void reset();

  // Retourne faux si l'impulsion est rejetée (rebond).
  bool onPulse(uint64_t t_us);

  // Fréquence d'impulsions (Hz). La valeur instantanée vient de la dernière
  // période ; si l'impulsion suivante tarde, elle décroît en 1/attente pour
  // que l'affichage tombe vite à l'arrêt.
  float pulseHzInstant(uint64_t now_us) const;
  float pulseHzAverage(uint64_t now_us) const;

  float crankRpmInstant(uint64_t now_us) const;
  float crankRpmAverage(uint64_t now_us) const;
  float crankHzAverage(uint64_t now_us) const;

  bool isPedaling(uint64_t now_us) const { return pulseHzInstant(now_us) > 0.0f; }
  uint32_t totalPulses() const { return total_pulses_; }

  // Données de tours de pédalier pour CPS / CSC : compteur cumulé et heure
  // du dernier tour complet (1/1024 s, sur 16 bits).
  uint32_t cumulativeCrankRevs() const { return crank_revs_; }
  uint16_t lastCrankEventTime1024() const;

 private:
  static constexpr size_t kHistory = 128;

  uint64_t at(size_t back) const;  // 0 = dernière impulsion
  float decayCap(uint64_t now_us, float hz) const;

  CadenceConfig cfg_;
  uint64_t times_[kHistory] = {};
  size_t head_ = 0;  // prochain emplacement
  size_t count_ = 0;
  uint32_t total_pulses_ = 0;

  double crank_phase_ = 0.0;  // impulsions depuis le dernier tour complet
  uint32_t crank_revs_ = 0;
  uint64_t last_crank_event_us_ = 0;
};

}  // namespace ic800
