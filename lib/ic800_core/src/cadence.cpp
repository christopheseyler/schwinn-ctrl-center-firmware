#include "cadence.h"

#include <algorithm>

namespace ic800 {

CadenceCalculator::CadenceCalculator(const CadenceConfig& cfg) : cfg_(cfg) {}

void CadenceCalculator::setConfig(const CadenceConfig& cfg) {
  cfg_ = cfg;
  if (cfg_.pulses_per_crank_rev <= 0.0f) cfg_.pulses_per_crank_rev = 1.0f;
}

void CadenceCalculator::reset() {
  head_ = 0;
  count_ = 0;
  total_pulses_ = 0;
  crank_phase_ = 0.0;
  crank_revs_ = 0;
  last_crank_event_us_ = 0;
}

uint64_t CadenceCalculator::at(size_t back) const {
  return times_[(head_ + kHistory - 1 - back) % kHistory];
}

bool CadenceCalculator::onPulse(uint64_t t_us) {
  uint64_t prev = 0;
  bool has_prev = count_ > 0;
  if (has_prev) {
    prev = at(0);
    if (t_us <= prev || t_us - prev < cfg_.min_period_us) return false;
  }

  times_[head_] = t_us;
  head_ = (head_ + 1) % kHistory;
  if (count_ < kHistory) ++count_;
  ++total_pulses_;

  // Après un long arrêt, l'interpolation sur la dernière période n'a pas de
  // sens : on date le tour à l'impulsion elle-même.
  bool can_interpolate = has_prev && (t_us - prev) < cfg_.stop_timeout_us;

  const double ppcr = cfg_.pulses_per_crank_rev;
  crank_phase_ += 1.0;
  while (crank_phase_ >= ppcr) {
    crank_phase_ -= ppcr;
    uint64_t event = t_us;
    if (can_interpolate) {
      // crank_phase_ est le dépassement, en impulsions, au-delà du tour.
      double overshoot = std::min(crank_phase_, 1.0);
      event = t_us - static_cast<uint64_t>(overshoot * static_cast<double>(t_us - prev));
    }
    ++crank_revs_;
    last_crank_event_us_ = event;
  }
  return true;
}

float CadenceCalculator::decayCap(uint64_t now_us, float hz) const {
  if (count_ == 0) return 0.0f;
  uint64_t last = at(0);
  if (now_us <= last) return hz;
  uint64_t waiting = now_us - last;
  if (waiting >= cfg_.stop_timeout_us) return 0.0f;
  float cap = 1e6f / static_cast<float>(waiting);
  return std::min(hz, cap);
}

float CadenceCalculator::pulseHzInstant(uint64_t now_us) const {
  if (count_ < 2) return 0.0f;
  uint64_t period = at(0) - at(1);
  if (period == 0 || period >= cfg_.stop_timeout_us) return 0.0f;
  return decayCap(now_us, 1e6f / static_cast<float>(period));
}

float CadenceCalculator::pulseHzAverage(uint64_t now_us) const {
  if (count_ < 2) return 0.0f;
  uint64_t last = at(0);
  size_t n = 1;  // impulsions dans la fenêtre, dernière comprise
  while (n < count_ && last - at(n) <= cfg_.avg_window_us) ++n;
  if (n < 2) return pulseHzInstant(now_us);
  uint64_t span = last - at(n - 1);
  if (span == 0) return 0.0f;
  if (at(0) - at(1) >= cfg_.stop_timeout_us) return 0.0f;
  float hz = static_cast<float>(n - 1) * 1e6f / static_cast<float>(span);
  return decayCap(now_us, hz);
}

float CadenceCalculator::crankHzAverage(uint64_t now_us) const {
  return pulseHzAverage(now_us) / cfg_.pulses_per_crank_rev;
}

float CadenceCalculator::crankRpmInstant(uint64_t now_us) const {
  return pulseHzInstant(now_us) * 60.0f / cfg_.pulses_per_crank_rev;
}

float CadenceCalculator::crankRpmAverage(uint64_t now_us) const {
  return pulseHzAverage(now_us) * 60.0f / cfg_.pulses_per_crank_rev;
}

uint16_t CadenceCalculator::lastCrankEventTime1024() const {
  return static_cast<uint16_t>((last_crank_event_us_ * 1024ull / 1000000ull) & 0xFFFFull);
}

}  // namespace ic800
