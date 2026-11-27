#include "app/app_model.h"

#include <algorithm>
#include <cmath>
#include <cstring>

#include "model/power_table.h"

namespace app {

namespace {

void copyText(char* dst, size_t cap, const char* src) {
  std::strncpy(dst, src ? src : "", cap - 1);
  dst[cap - 1] = 0;
}

}  // namespace

AppModel::AppModel(Services* services) : services_(services) {
  power_.setTable(&ic800::gen::kPowerTable);
  settings_.power_calibrated = ic800::gen::kPowerTableCalibrated;
  applySettings();
}

void AppModel::loadSettings(const Settings& s) {
  settings_ = s;
  settings_.power_calibrated = ic800::gen::kPowerTableCalibrated;
  applySettings();
}

void AppModel::applySettings() {
  ic800::CadenceConfig cc = cadence_.config();
  cc.pulses_per_crank_rev = settings_.pulses_per_rev > 0.1f ? settings_.pulses_per_rev : 4.0f;
  cadence_.setConfig(cc);
  power_.setScale(settings_.power_scale > 0.0f ? settings_.power_scale : 1.0f);
  session_.setProfile(settings_.profile);
}

void AppModel::onPulse(uint64_t t_us) { cadence_.onPulse(t_us); }

void AppModel::onAngle(float raw) { filter_.update(raw); }

void AppModel::setSensorStatus(bool ok, uint32_t i2c_errors) {
  sensor_ok_ = ok;
  i2c_errors_ = i2c_errors;
}

bool AppModel::sessionActive() const {
  const ic800::SessionState s = session_.state();
  return s == ic800::SessionState::Running || s == ic800::SessionState::Paused;
}

void AppModel::update(uint64_t now_us) {
  const float dt = has_last_ ? static_cast<float>(now_us - last_us_) / 1e6f : 0.0f;
  last_us_ = now_us;
  has_last_ = true;

  cadence_rpm_ = cadence_.crankRpmAverage(now_us);
  pedaling_ = cadence_.isPedaling(now_us);
  const float raw = filter_.value();
  intensity_pct_ = settings_.intensity_cal.valid() ? settings_.intensity_cal.percent(raw) : -1.0f;
  if (intensity_pct_ >= 0.0f) display_.update(intensity_pct_);

  ic800::PowerInputs in;
  in.raw = raw;
  in.percent = std::max(0.0f, intensity_pct_);
  in.pulse_hz = cadence_.pulseHzAverage(now_us);
  in.crank_hz = cadence_.crankHzAverage(now_us);
  power_w_ = power_.power(in);

  session_accum_s_ += dt;
  if (session_accum_s_ >= kSessionPeriodS) {
    ic800::SessionInputs si;
    si.power_w = power_w_;
    si.cadence_rpm = cadence_rpm_;
    si.intensity_pct = std::max(0.0f, intensity_pct_);
    si.hr_bpm = services_ ? services_->heartRate() : 0;
    si.pedaling = pedaling_;
    session_.update(si, session_accum_s_);
    session_accum_s_ = 0.0f;
  }
  ++seq_;
}

void AppModel::handle(const UiCommand& c) {
  using ic800::SessionKind;
  switch (c.type) {
    case Cmd::PrepareFree:
      workout_index_ = -1;
      session_.setProfile(settings_.profile);
      session_.prepare(SessionKind::Free);
      break;
    case Cmd::PrepareTraining: {
      const auto& list = ic800::builtinWorkouts();
      if (c.i < 0 || static_cast<size_t>(c.i) >= list.size()) break;
      workout_index_ = c.i;
      session_.setProfile(settings_.profile);
      session_.prepare(SessionKind::Training, &list[static_cast<size_t>(c.i)]);
      break;
    }
    case Cmd::Start:
      session_.start();
      break;
    case Cmd::TogglePause:
      session_.togglePause();
      break;
    case Cmd::Stop:
      session_.stop();
      break;
    case Cmd::SkipBlock:
      session_.skipBlock();
      break;
    case Cmd::CloseSession:
      session_.close();
      break;
    case Cmd::SetProfile:
      settings_.profile = c.profile;
      applySettings();
      if (services_) services_->saveSettings(settings_);
      break;
    case Cmd::SetDisplay:
      settings_.brightness = static_cast<uint8_t>(std::clamp<int32_t>(c.i, 5, 100));
      settings_.sleep_s = static_cast<uint16_t>(std::clamp<int32_t>(c.j, 0, 3600));
      if (services_) services_->saveSettings(settings_);
      break;
    case Cmd::SetBike:
      settings_.pulses_per_rev = std::clamp(c.f1, 0.5f, 20.0f);
      settings_.power_scale = std::clamp(c.f2, 0.5f, 1.5f);
      applySettings();
      if (services_) services_->saveSettings(settings_);
      break;
    case Cmd::CalCaptureLoose:
      calib_.raw_loose = filter_.value();
      calib_.loose_captured = true;
      break;
    case Cmd::CalCaptureTight:
      calib_.raw_tight = filter_.value();
      calib_.tight_captured = true;
      break;
    case Cmd::CalSave: {
      ic800::IntensityCalibration cal;
      cal.raw_loose = calib_.raw_loose;
      cal.raw_tight = calib_.raw_tight;
      if (calib_.loose_captured && calib_.tight_captured && cal.valid()) {
        settings_.intensity_cal = cal;
        if (services_) services_->saveSettings(settings_);
      }
      calib_ = CalibrationData();
      break;
    }
    case Cmd::CalCancel:
      calib_ = CalibrationData();
      break;
    case Cmd::OtaInstall:
      if (sessionActive()) break;  // jamais pendant une séance
      if (services_) services_->handle(c);
      break;
    default:
      if (services_) services_->handle(c);
      break;
  }
  if (calib_.loose_captured && calib_.tight_captured) {
    calib_.span_ok = std::fabs(calib_.raw_tight - calib_.raw_loose) >=
                     ic800::IntensityCalibration::kMinSpan;
  }
}

void AppModel::fillSession(LiveData& d) const {
  SessionData& s = d.session;
  const ic800::RideMetrics& m = session_.metrics();
  s.state = session_.state();
  s.kind = session_.kind();
  s.started = session_.started();
  s.auto_paused = session_.autoPaused();
  s.elapsed_s = m.elapsedS();
  s.kcal = m.kcal();
  s.distance_m = m.distanceM();
  s.avg_cadence = m.avgCadenceRpm();
  s.max_cadence = session_.maxCadenceRpm();
  s.avg_intensity = session_.avgIntensityPct();
  s.avg_power = m.avgPowerW();
  s.max_power = m.maxPowerW();
  s.avg_hr = m.avgHrBpm();
  s.max_hr = m.maxHrBpm();

  WorkoutData& w = s.workout;
  w = WorkoutData();
  const ic800::WorkoutRunner& r = session_.workout();
  w.index = workout_index_;
  for (size_t i = 0; i < ic800::kTargetMetricCount; ++i) {
    w.compliance[i] = r.compliancePct(static_cast<ic800::TargetMetric>(i));
  }
  w.progress = r.progress();
  if (!r.active()) return;
  w.active = true;
  const ic800::Block* b = r.currentBlock();
  copyText(w.block_label, sizeof w.block_label, b->label);
  w.block_kind = b->kind;
  w.block_index = r.blockIndex();
  w.block_remaining_s = r.blockRemainingS();
  w.total_remaining_s = r.totalRemainingS();
  w.countdown = r.countdown();
  w.block_changes = r.blockChanges();
  w.n_targets = r.targetCount();
  for (size_t i = 0; i < w.n_targets; ++i) w.targets[i] = r.target(i);
  if (const ic800::Block* n = r.nextBlock()) {
    w.has_next = true;
    copyText(w.next_label, sizeof w.next_label, n->label);
    w.next_duration_s = n->duration_s;
  }
}

void AppModel::snapshot(LiveData* out) const {
  LiveData& d = *out;
  d.seq = seq_;
  SensorData& s = d.sensors;
  s.cadence_rpm = cadence_rpm_;
  s.intensity_pct = intensity_pct_;
  s.intensity_shown = intensity_pct_ >= 0.0f ? std::max(0, display_.value()) : 0;
  s.power_w = power_w_;
  s.pedaling = pedaling_;
  s.raw_angle = filter_.value();
  s.pulse_hz = has_last_ ? cadence_.pulseHzAverage(last_us_) : 0.0f;
  s.pulses = cadence_.totalPulses();
  s.i2c_errors = i2c_errors_;
  s.sensor_ok = sensor_ok_;
  s.hr_bpm = services_ ? services_->heartRate() : 0;
  d.settings = settings_;
  d.calibration = calib_;
  fillSession(d);
  if (services_) services_->fill(d);
}

void AppModel::histories(Histories* out) const {
  using H = ic800::SessionController::History;
  const H& c = session_.cadenceHistory();
  const H& i = session_.intensityHistory();
  const H& h = session_.heartRateHistory();
  const H& p = session_.powerHistory();
  out->size = static_cast<uint16_t>(c.size());
  for (size_t k = 0; k < c.size(); ++k) {
    out->cadence[k] = c.at(k);
    out->intensity[k] = i.at(k);
    out->hr[k] = h.at(k);
    out->power[k] = p.at(k);
  }
}

}  // namespace app
