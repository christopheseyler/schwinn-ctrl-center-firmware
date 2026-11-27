#include "ride_metrics.h"

#include <algorithm>
#include <cmath>

namespace ic800 {

void RideMetrics::update(const RideSample& s, float dt_s) {
  if (dt_s <= 0.0f) return;

  if (s.pedaling) {
    running_ = true;
    idle_s_ = 0.0f;
  } else if (running_) {
    idle_s_ += dt_s;
    if (idle_s_ >= cfg_.auto_pause_s) running_ = false;
  }
  if (!running_) return;

  elapsed_s_ += dt_s;
  distance_m_ += s.speed_kmh / 3.6f * dt_s;
  energy_j_ += s.power_w * dt_s;
  if (has_profile_ && s.hr_bpm > 0) {
    kcal_ += keytelKcalPerMin(profile_, s.hr_bpm) * dt_s / 60.0;
  } else {
    kcal_ += mechanicalKcal(s.power_w * dt_s, cfg_.efficiency);
  }
  max_power_w_ = std::max(max_power_w_, s.power_w);
  if (s.pedaling) {
    cadence_sum_ += static_cast<double>(s.cadence_rpm) * dt_s;
    pedaling_s_ += dt_s;
  }
  if (s.hr_bpm > 0) {
    hr_sum_ += static_cast<double>(s.hr_bpm) * dt_s;
    hr_s_ += dt_s;
    max_hr_ = std::max(max_hr_, s.hr_bpm);
  }
}

void RideMetrics::setProfile(const Profile& p) {
  profile_ = p;
  has_profile_ = true;
}

void RideMetrics::reset() {
  const RideConfig cfg = cfg_;
  const Profile profile = profile_;
  const bool has_profile = has_profile_;
  *this = RideMetrics(cfg);
  profile_ = profile;
  has_profile_ = has_profile;
}

float RideMetrics::kcal() const { return static_cast<float>(kcal_); }

float RideMetrics::avgPowerW() const {
  return elapsed_s_ > 0.0f ? energy_j_ / elapsed_s_ : 0.0f;
}

float RideMetrics::avgCadenceRpm() const {
  return pedaling_s_ > 0.0f ? static_cast<float>(cadence_sum_ / pedaling_s_) : 0.0f;
}

float RideMetrics::avgSpeedKmh() const {
  return elapsed_s_ > 0.0f ? distance_m_ / elapsed_s_ * 3.6f : 0.0f;
}

uint8_t RideMetrics::avgHrBpm() const {
  if (hr_s_ <= 0.0f) return 0;
  return static_cast<uint8_t>(std::lround(hr_sum_ / hr_s_));
}

float virtualSpeedKmh(float power_w, float total_mass_kg) {
  if (power_w <= 0.0f) return 0.0f;
  const double crr = 0.004, g = 9.81, rho = 1.204, cda = 0.32;
  const double f_roll = crr * total_mass_kg * g;
  const double k_aero = 0.5 * rho * cda;
  double v = std::cbrt(power_w / k_aero);  // départ : aéro seul
  for (int i = 0; i < 20; ++i) {
    double f = k_aero * v * v * v + f_roll * v - power_w;
    double df = 3.0 * k_aero * v * v + f_roll;
    double step = f / df;
    v -= step;
    if (std::fabs(step) < 1e-6) break;
  }
  return static_cast<float>(std::max(0.0, v) * 3.6);
}

uint8_t heartRateZone(uint8_t hr_bpm, uint8_t hr_max) {
  if (hr_bpm == 0 || hr_max == 0) return 0;
  float pct = static_cast<float>(hr_bpm) / static_cast<float>(hr_max);
  if (pct < 0.60f) return 1;
  if (pct < 0.70f) return 2;
  if (pct < 0.80f) return 3;
  if (pct < 0.90f) return 4;
  return 5;
}

}  // namespace ic800
