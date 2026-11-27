#include "power_model.h"

#include <algorithm>

namespace ic800 {
namespace {

// Indice i tel que axis[i] <= x <= axis[i+1] (borné), et fraction t (non
// bornée, pour permettre l'extrapolation).
void locate(const float* axis, size_t n, float x, size_t* i, float* t) {
  if (n < 2) {
    *i = 0;
    *t = 0.0f;
    return;
  }
  size_t k = 0;
  while (k + 2 < n && x > axis[k + 1]) ++k;
  *i = k;
  float span = axis[k + 1] - axis[k];
  *t = span != 0.0f ? (x - axis[k]) / span : 0.0f;
}

}  // namespace

float PowerModel::decel(float pos, float freq) const {
  if (table_ == nullptr || table_->n_pos == 0 || table_->n_freq == 0) return 0.0f;
  const PowerTable& tb = *table_;

  size_t ip = 0;
  float tp = 0.0f;
  locate(tb.pos, tb.n_pos, pos, &ip, &tp);
  tp = std::min(1.0f, std::max(0.0f, tp));

  size_t jf = 0;
  float tf = 0.0f;
  locate(tb.freq, tb.n_freq, freq, &jf, &tf);
  if (freq < tb.freq[0]) tf = 0.0f;  // en dessous : valeur du premier point

  auto cell = [&](size_t p, size_t f) {
    p = std::min(p, tb.n_pos - 1);
    f = std::min(f, tb.n_freq - 1);
    return tb.decel[p * tb.n_freq + f];
  };
  auto along_freq = [&](size_t p) {
    float a0 = cell(p, jf);
    float a1 = cell(p, jf + 1);
    return a0 + tf * (a1 - a0);
  };

  float a_lo = along_freq(ip);
  float a_hi = along_freq(ip + 1);
  float a = a_lo + tp * (a_hi - a_lo);
  return std::max(0.0f, a);
}

float PowerModel::power(const PowerInputs& in) const {
  if (table_ == nullptr) return 0.0f;
  float pos = table_->pos_axis == PosAxis::Raw ? in.raw : in.percent;
  float f = table_->freq_axis == FreqAxis::PulseHz ? in.pulse_hz : in.crank_hz;
  if (f <= 0.0f) return 0.0f;
  float p = scale_ * table_->k * decel(pos, f) * f;
  return std::max(0.0f, p);
}

}  // namespace ic800
