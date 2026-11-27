#include "profile.h"

#include <algorithm>
#include <cmath>

namespace ic800 {

uint8_t Profile::effectiveHrMax() const { return hr_max != 0 ? hr_max : defaultHrMax(age); }

uint8_t defaultHrMax(uint8_t age) {
  const long v = std::lround(208.0 - 0.7 * age);
  return static_cast<uint8_t>(std::clamp(v, 100L, 220L));
}

float keytelKcalPerMin(const Profile& p, float hr_bpm) {
  if (hr_bpm <= 0.0f) return 0.0f;
  const double w = p.weight_kg, a = p.age, hr = hr_bpm;
  double kj_per_min;
  if (p.gender == Gender::Female) {
    kj_per_min = -20.4022 + 0.4472 * hr - 0.1263 * w + 0.074 * a;
  } else {
    kj_per_min = -55.0969 + 0.6309 * hr + 0.1988 * w + 0.2017 * a;
  }
  return static_cast<float>(std::max(0.0, kj_per_min / 4.184));
}

float mechanicalKcal(float work_j, float efficiency) {
  if (efficiency <= 0.0f) return 0.0f;
  return work_j / (efficiency * 4184.0f);
}

}  // namespace ic800
