#include "intensity.h"

#include <algorithm>
#include <cmath>

namespace ic800 {

float IntensityFilter::update(float raw) {
  window_[next_] = raw;
  next_ = (next_ + 1) % kWindow;
  if (filled_ < kWindow) ++filled_;

  // Tri par insertion (5 valeurs au plus) : plus simple que std::sort ici,
  // et sans le faux positif -Warray-bounds de GCC 14.
  float sorted[kWindow];
  for (size_t i = 0; i < filled_; ++i) {
    float v = window_[i];
    size_t j = i;
    while (j > 0 && sorted[j - 1] > v) {
      sorted[j] = sorted[j - 1];
      --j;
    }
    sorted[j] = v;
  }
  float median = sorted[filled_ / 2];

  if (!has_value_) {
    ema_ = median;
    has_value_ = true;
  } else {
    ema_ += alpha_ * (median - ema_);
  }
  return ema_;
}

void IntensityFilter::reset() {
  filled_ = 0;
  next_ = 0;
  ema_ = 0.0f;
  has_value_ = false;
}

bool IntensityCalibration::valid() const {
  return std::fabs(raw_tight - raw_loose) >= kMinSpan;
}

float IntensityCalibration::percent(float raw) const {
  if (!valid()) return 0.0f;
  float pct = (raw - raw_loose) / (raw_tight - raw_loose) * 100.0f;
  return std::min(100.0f, std::max(0.0f, pct));
}

int IntensityDisplay::update(float percent) {
  int nearest = static_cast<int>(std::lround(percent));
  if (shown_ < 0 || std::fabs(percent - static_cast<float>(shown_)) >= hysteresis_) {
    shown_ = nearest;
  }
  return shown_;
}

}  // namespace ic800
