#include "session.h"

#include <algorithm>

namespace ic800 {

void SessionController::setProfile(const Profile& p) {
  profile_ = p;
  ride_cfg_.rider_mass_kg = p.weight_kg;
  metrics_.setConfig(ride_cfg_);
  metrics_.setProfile(p);
}

void SessionController::setRideConfig(const RideConfig& cfg) {
  ride_cfg_ = cfg;
  ride_cfg_.rider_mass_kg = profile_.weight_kg;
  metrics_.setConfig(ride_cfg_);
}

void SessionController::resetData() {
  metrics_.setConfig(ride_cfg_);
  metrics_.setProfile(profile_);
  metrics_.reset();
  runner_.reset();
  started_ = false;
  max_cadence_ = 0.0f;
  intensity_sum_ = 0.0;
  intensity_s_ = 0.0f;
  history_accum_s_ = 0.0f;
  hist_cadence_.clear();
  hist_intensity_.clear();
  hist_hr_.clear();
  hist_power_.clear();
}

void SessionController::prepare(SessionKind kind, const Workout* w) {
  resetData();
  kind_ = kind;
  workout_ = (kind == SessionKind::Training) ? w : nullptr;
  state_ = SessionState::Ready;
}

void SessionController::start() {
  if (state_ != SessionState::Ready) return;
  if (kind_ == SessionKind::Training) runner_.start(workout_, profile_);
  state_ = SessionState::Running;
}

void SessionController::pause() {
  if (state_ == SessionState::Running) state_ = SessionState::Paused;
}

void SessionController::resume() {
  if (state_ == SessionState::Paused) state_ = SessionState::Running;
}

void SessionController::togglePause() {
  if (state_ == SessionState::Running) {
    pause();
  } else if (state_ == SessionState::Paused) {
    resume();
  }
}

void SessionController::stop() {
  if (state_ == SessionState::Running || state_ == SessionState::Paused) {
    state_ = SessionState::Finished;
  }
}

void SessionController::skipBlock() {
  if (state_ != SessionState::Running && state_ != SessionState::Paused) return;
  runner_.skipBlock();
  if (runner_.finished()) state_ = SessionState::Finished;
}

void SessionController::close() { state_ = SessionState::Idle; }

float SessionController::avgIntensityPct() const {
  return intensity_s_ > 0.0f ? static_cast<float>(intensity_sum_ / intensity_s_) : 0.0f;
}

void SessionController::update(const SessionInputs& in, float dt_s) {
  if (dt_s <= 0.0f) return;
  Measures m;
  m.cadence_rpm = in.cadence_rpm;
  m.intensity_pct = in.intensity_pct;
  m.power_w = in.power_w;
  m.hr_bpm = in.hr_bpm;

  if (state_ == SessionState::Paused) {
    if (kind_ == SessionKind::Training) runner_.update(dt_s, m, false);  // valeurs à jour, temps figé
    return;
  }
  if (state_ != SessionState::Running) return;

  RideSample s;
  s.power_w = in.power_w;
  s.cadence_rpm = in.cadence_rpm;
  s.hr_bpm = in.hr_bpm;
  s.pedaling = in.pedaling;
  s.speed_kmh = virtualSpeedKmh(in.power_w, ride_cfg_.rider_mass_kg + ride_cfg_.bike_mass_kg);
  metrics_.update(s, dt_s);
  const bool running = metrics_.running();
  if (running) started_ = true;

  if (kind_ == SessionKind::Training) {
    runner_.update(dt_s, m, running);
    if (runner_.finished()) {
      state_ = SessionState::Finished;
      return;
    }
  }
  if (!running) return;

  max_cadence_ = std::max(max_cadence_, in.cadence_rpm);
  intensity_sum_ += static_cast<double>(in.intensity_pct) * dt_s;
  intensity_s_ += dt_s;

  history_accum_s_ += dt_s;
  while (history_accum_s_ >= 1.0f) {
    history_accum_s_ -= 1.0f;
    hist_cadence_.push(in.cadence_rpm);
    hist_intensity_.push(in.intensity_pct);
    hist_hr_.push(static_cast<float>(in.hr_bpm));
    hist_power_.push(in.power_w);
  }
}

}  // namespace ic800
