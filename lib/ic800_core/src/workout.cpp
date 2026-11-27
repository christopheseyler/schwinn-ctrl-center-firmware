#include "workout.h"

#include <algorithm>
#include <cmath>

namespace ic800 {

// ------------------------------------------------------------------ modèle

const Target* Block::find(TargetMetric m) const {
  for (size_t i = 0; i < n_targets; ++i) {
    if (targets[i].metric == m) return &targets[i];
  }
  return nullptr;
}

uint32_t Workout::totalSeconds() const {
  uint32_t s = 0;
  for (const Block& b : blocks) s += b.duration_s;
  return s;
}

bool Workout::uses(TargetMetric m) const {
  for (const Block& b : blocks) {
    if (b.find(m)) return true;
  }
  return false;
}

WorkoutBuilder::WorkoutBuilder(const char* name, const char* description) {
  w_.name = name;
  w_.description = description;
}

WorkoutBuilder& WorkoutBuilder::block(const char* label, BlockKind kind, uint16_t duration_s) {
  Block b;
  b.label = label;
  b.kind = kind;
  b.duration_s = duration_s;
  w_.blocks.push_back(b);
  return *this;
}

WorkoutBuilder& WorkoutBuilder::add(const Target& t) {
  if (!w_.blocks.empty()) {
    Block& b = w_.blocks.back();
    if (b.n_targets < Block::kMaxTargets) b.targets[b.n_targets++] = t;
  }
  return *this;
}

namespace {

Target makeTarget(TargetMetric m, float lo, float hi, float lo_end, float hi_end,
                  bool ftp = false) {
  Target t;
  t.metric = m;
  t.lo = lo;
  t.hi = hi;
  t.lo_end = lo_end;
  t.hi_end = hi_end;
  t.ftp_pct = ftp;
  return t;
}

}  // namespace

WorkoutBuilder& WorkoutBuilder::cadence(float lo, float hi) {
  return add(makeTarget(TargetMetric::Cadence, lo, hi, lo, hi));
}

WorkoutBuilder& WorkoutBuilder::intensity(float lo, float hi) {
  return add(makeTarget(TargetMetric::Intensity, lo, hi, lo, hi));
}

WorkoutBuilder& WorkoutBuilder::intensityRamp(float lo, float hi, float lo_end, float hi_end) {
  return add(makeTarget(TargetMetric::Intensity, lo, hi, lo_end, hi_end));
}

WorkoutBuilder& WorkoutBuilder::power(float lo_w, float hi_w) {
  return add(makeTarget(TargetMetric::Power, lo_w, hi_w, lo_w, hi_w));
}

WorkoutBuilder& WorkoutBuilder::powerFtp(float lo_pct, float hi_pct) {
  return add(makeTarget(TargetMetric::Power, lo_pct, hi_pct, lo_pct, hi_pct, true));
}

WorkoutBuilder& WorkoutBuilder::powerFtpRamp(float lo_pct, float hi_pct, float lo_end,
                                             float hi_end) {
  return add(makeTarget(TargetMetric::Power, lo_pct, hi_pct, lo_end, hi_end, true));
}

WorkoutBuilder& WorkoutBuilder::hrZone(uint8_t lo, uint8_t hi) {
  return add(makeTarget(TargetMetric::HeartRate, lo, hi, lo, hi));
}

void heartRateZoneBounds(uint8_t zone, uint8_t hr_max, float* lo_bpm, float* hi_bpm) {
  static const float kLo[5] = {0.50f, 0.60f, 0.70f, 0.80f, 0.90f};
  static const float kHi[5] = {0.60f, 0.70f, 0.80f, 0.90f, 1.00f};
  const int z = std::clamp<int>(zone, 1, 5) - 1;
  if (lo_bpm) *lo_bpm = kLo[z] * hr_max;
  if (hi_bpm) *hi_bpm = kHi[z] * hr_max;
}

// --------------------------------------------------------------- exécution

void WorkoutRunner::reset() { *this = WorkoutRunner(); }

void WorkoutRunner::start(const Workout* w, const Profile& profile) {
  reset();
  w_ = w;
  profile_ = profile;
  if (w_ == nullptr || w_->blocks.empty()) {
    finished_ = (w_ != nullptr);
    return;
  }
  enterBlock(0);
  block_changes_ = 0;
  evaluate();
}

const Block* WorkoutRunner::currentBlock() const {
  if (!active()) return nullptr;
  return &w_->blocks[block_];
}

const Block* WorkoutRunner::nextBlock() const {
  if (!active() || block_ + 1 >= w_->blocks.size()) return nullptr;
  return &w_->blocks[block_ + 1];
}

float WorkoutRunner::blockRemainingS() const {
  const Block* b = currentBlock();
  return b ? std::max(0.0f, b->duration_s - block_elapsed_s_) : 0.0f;
}

float WorkoutRunner::totalRemainingS() const {
  if (!active()) return 0.0f;
  float s = blockRemainingS();
  for (size_t i = block_ + 1; i < w_->blocks.size(); ++i) s += w_->blocks[i].duration_s;
  return s;
}

float WorkoutRunner::progress() const {
  if (w_ == nullptr) return 0.0f;
  if (finished_) return 1.0f;
  const float total = static_cast<float>(w_->totalSeconds());
  if (total <= 0.0f) return 0.0f;
  float done = block_elapsed_s_;
  for (size_t i = 0; i < block_; ++i) done += w_->blocks[i].duration_s;
  return std::clamp(done / total, 0.0f, 1.0f);
}

int WorkoutRunner::countdown() const {
  if (!active()) return 0;
  const float rem = blockRemainingS();
  if (rem <= 0.0f || rem > static_cast<float>(kCountdownS)) return 0;
  return static_cast<int>(std::ceil(rem - 1e-4f));
}

float WorkoutRunner::compliancePct(TargetMetric m) const {
  const size_t i = static_cast<size_t>(m);
  if (eval_s_[i] <= 0.0f) return -1.0f;
  return 100.0f * in_s_[i] / eval_s_[i];
}

void WorkoutRunner::enterBlock(size_t index) {
  block_elapsed_s_ = 0.0f;
  ++block_changes_;
  if (w_ == nullptr || index >= w_->blocks.size()) {
    finished_ = true;
    n_status_ = 0;
    return;
  }
  block_ = index;
}

void WorkoutRunner::skipBlock() {
  if (!active()) return;
  enterBlock(block_ + 1);
  evaluate();
}

void WorkoutRunner::resolveRange(const Target& t, float* lo, float* hi) const {
  const Block* b = currentBlock();
  float frac = 0.0f;
  if (b && b->duration_s > 0) frac = std::clamp(block_elapsed_s_ / b->duration_s, 0.0f, 1.0f);
  float l = t.lo + (t.lo_end - t.lo) * frac;
  float h = t.hi + (t.hi_end - t.hi) * frac;
  switch (t.metric) {
    case TargetMetric::Power:
      if (t.ftp_pct) {
        l *= profile_.ftp_w / 100.0f;
        h *= profile_.ftp_w / 100.0f;
      }
      break;
    case TargetMetric::HeartRate: {
      const uint8_t hr_max = profile_.effectiveHrMax();
      heartRateZoneBounds(static_cast<uint8_t>(std::lround(l)), hr_max, &l, nullptr);
      heartRateZoneBounds(static_cast<uint8_t>(std::lround(h)), hr_max, nullptr, &h);
      break;
    }
    default:
      break;
  }
  *lo = l;
  *hi = h;
}

void WorkoutRunner::evaluate() {
  const Block* b = currentBlock();
  if (b == nullptr) {
    n_status_ = 0;
    return;
  }
  n_status_ = b->n_targets;
  for (size_t i = 0; i < n_status_; ++i) {
    const Target& t = b->targets[i];
    TargetStatus& s = status_[i];
    s.metric = t.metric;
    resolveRange(t, &s.lo, &s.hi);
    const size_t m = static_cast<size_t>(t.metric);
    if (!has_smooth_[m]) {
      s.state = Compliance::NoData;
      s.value = 0.0f;
      continue;
    }
    s.value = smooth_[m];
    if (s.value < s.lo) {
      s.state = Compliance::Below;
    } else if (s.value > s.hi) {
      s.state = Compliance::Above;
    } else {
      s.state = Compliance::In;
    }
  }
}

void WorkoutRunner::update(float dt_s, const Measures& m, bool running) {
  if (!active() || dt_s <= 0.0f) return;

  // Lissage exponentiel de chaque grandeur.
  const float values[kTargetMetricCount] = {m.cadence_rpm, m.intensity_pct, m.power_w,
                                            static_cast<float>(m.hr_bpm)};
  const bool available[kTargetMetricCount] = {true, true, true, m.hr_bpm > 0};
  const float alpha = dt_s / (kSmoothingS + dt_s);
  for (size_t i = 0; i < kTargetMetricCount; ++i) {
    if (!available[i]) {
      has_smooth_[i] = false;
      continue;
    }
    smooth_[i] = has_smooth_[i] ? smooth_[i] + alpha * (values[i] - smooth_[i]) : values[i];
    has_smooth_[i] = true;
  }
  evaluate();
  if (!running) return;

  // Temps passé dans la plage, hors début de bloc.
  if (block_elapsed_s_ >= kGraceS) {
    for (size_t i = 0; i < n_status_; ++i) {
      if (status_[i].state == Compliance::NoData) continue;
      const size_t k = static_cast<size_t>(status_[i].metric);
      eval_s_[k] += dt_s;
      if (status_[i].state == Compliance::In) in_s_[k] += dt_s;
    }
  }

  total_elapsed_s_ += dt_s;
  block_elapsed_s_ += dt_s;
  while (active() && block_elapsed_s_ >= currentBlock()->duration_s) {
    const float carry = block_elapsed_s_ - currentBlock()->duration_s;
    enterBlock(block_ + 1);
    block_elapsed_s_ = active() ? carry : 0.0f;
  }
  evaluate();
}

}  // namespace ic800
