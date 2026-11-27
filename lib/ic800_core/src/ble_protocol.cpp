#include "ble_protocol.h"

#include <cmath>

#include "byte_io.h"

namespace ic800 {
namespace ble {
namespace {

uint16_t toU16(float v) {
  if (!(v > 0.0f)) return 0;
  if (v >= 65535.0f) return 0xFFFF;
  return static_cast<uint16_t>(std::lround(v));
}

uint8_t toU8(float v) {
  if (!(v > 0.0f)) return 0;
  if (v >= 255.0f) return 0xFF;
  return static_cast<uint8_t>(std::lround(v));
}

uint32_t clampU24(uint32_t v) { return v > 0xFFFFFFu ? 0xFFFFFFu : v; }

}  // namespace

// ---------------------------------------------------------------- FTMS

size_t encodeIndoorBikeData(const IndoorBikeData& d, uint8_t* out, size_t cap) {
  using namespace ibd_flags;
  uint16_t flags = 0;
  if (!d.has_speed) flags |= kMoreData;
  if (d.has_avg_speed) flags |= kAvgSpeed;
  if (d.has_cadence) flags |= kCadence;
  if (d.has_avg_cadence) flags |= kAvgCadence;
  if (d.has_distance) flags |= kDistance;
  if (d.has_resistance) flags |= kResistance;
  if (d.has_power) flags |= kPower;
  if (d.has_avg_power) flags |= kAvgPower;
  if (d.has_energy) flags |= kEnergy;
  if (d.has_hr) flags |= kHeartRate;
  if (d.has_met) flags |= kMet;
  if (d.has_elapsed) flags |= kElapsed;
  if (d.has_remaining) flags |= kRemaining;

  LeWriter w(out, cap);
  w.u16(flags);
  if (d.has_speed) w.u16(toU16(d.speed_kmh * 100.0f));
  if (d.has_avg_speed) w.u16(toU16(d.avg_speed_kmh * 100.0f));
  if (d.has_cadence) w.u16(toU16(d.cadence_rpm * 2.0f));
  if (d.has_avg_cadence) w.u16(toU16(d.avg_cadence_rpm * 2.0f));
  if (d.has_distance) w.u24(clampU24(d.distance_m));
  if (d.has_resistance) w.s16(d.resistance_level);
  if (d.has_power) w.s16(d.power_w);
  if (d.has_avg_power) w.s16(d.avg_power_w);
  if (d.has_energy) {
    w.u16(d.energy_total_kcal);
    w.u16(d.energy_per_hour_kcal);
    w.u8(d.energy_per_minute_kcal);
  }
  if (d.has_hr) w.u8(d.hr_bpm);
  if (d.has_met) w.u8(toU8(d.met * 10.0f));
  if (d.has_elapsed) w.u16(d.elapsed_s);
  if (d.has_remaining) w.u16(d.remaining_s);
  return w.result();
}

bool decodeIndoorBikeData(const uint8_t* data, size_t len, IndoorBikeData* out) {
  using namespace ibd_flags;
  IndoorBikeData d;
  LeReader r(data, len);
  uint16_t flags = r.u16();

  d.has_speed = (flags & kMoreData) == 0;
  if (d.has_speed) d.speed_kmh = r.u16() / 100.0f;
  if ((d.has_avg_speed = (flags & kAvgSpeed) != 0)) d.avg_speed_kmh = r.u16() / 100.0f;
  if ((d.has_cadence = (flags & kCadence) != 0)) d.cadence_rpm = r.u16() / 2.0f;
  if ((d.has_avg_cadence = (flags & kAvgCadence) != 0)) d.avg_cadence_rpm = r.u16() / 2.0f;
  if ((d.has_distance = (flags & kDistance) != 0)) d.distance_m = r.u24();
  if ((d.has_resistance = (flags & kResistance) != 0)) d.resistance_level = r.s16();
  if ((d.has_power = (flags & kPower) != 0)) d.power_w = r.s16();
  if ((d.has_avg_power = (flags & kAvgPower) != 0)) d.avg_power_w = r.s16();
  if ((d.has_energy = (flags & kEnergy) != 0)) {
    d.energy_total_kcal = r.u16();
    d.energy_per_hour_kcal = r.u16();
    d.energy_per_minute_kcal = r.u8();
  }
  if ((d.has_hr = (flags & kHeartRate) != 0)) d.hr_bpm = r.u8();
  if ((d.has_met = (flags & kMet) != 0)) d.met = r.u8() / 10.0f;
  if ((d.has_elapsed = (flags & kElapsed) != 0)) d.elapsed_s = r.u16();
  if ((d.has_remaining = (flags & kRemaining) != 0)) d.remaining_s = r.u16();

  if (!r.ok()) return false;
  *out = d;
  return true;
}

size_t encodeFtmsFeature(uint32_t machine, uint32_t target, uint8_t* out, size_t cap) {
  LeWriter w(out, cap);
  w.u32(machine);
  w.u32(target);
  return w.result();
}

size_t encodeSupportedRange(int16_t min, int16_t max, uint16_t increment, uint8_t* out,
                            size_t cap) {
  LeWriter w(out, cap);
  w.s16(min);
  w.s16(max);
  w.u16(increment);
  return w.result();
}

size_t FtmsControlHandler::handle(const uint8_t* req, size_t len, uint8_t* resp, size_t resp_cap,
                                  uint8_t* status, size_t status_cap, size_t* status_len) {
  *status_len = 0;
  if (req == nullptr || len == 0) return 0;

  const uint8_t op = req[0];
  LeReader r(req + 1, len - 1);

  auto respond = [&](FtmsResult res) {
    LeWriter w(resp, resp_cap);
    w.u8(static_cast<uint8_t>(FtmsOp::ResponseCode));
    w.u8(op);
    w.u8(static_cast<uint8_t>(res));
    return w.result();
  };
  auto emit_status = [&](uint8_t code, const uint8_t* params, size_t n) {
    LeWriter w(status, status_cap);
    w.u8(code);
    for (size_t i = 0; i < n; ++i) w.u8(params[i]);
    *status_len = w.result();
  };

  switch (static_cast<FtmsOp>(op)) {
    case FtmsOp::RequestControl:
      if (len != 1) return respond(FtmsResult::InvalidParameter);
      has_control_ = true;
      return respond(FtmsResult::Success);
    default:
      break;
  }

  if (!has_control_) return respond(FtmsResult::ControlNotPermitted);

  switch (static_cast<FtmsOp>(op)) {
    case FtmsOp::Reset: {
      if (len != 1) return respond(FtmsResult::InvalidParameter);
      uint32_t gen = hints_.generation + 1;
      hints_ = FtmsHints();
      hints_.generation = gen;
      // Contrôle conservé : certaines applis n'en redemandent pas après Reset.
      emit_status(ftms_status::kReset, nullptr, 0);
      return respond(FtmsResult::Success);
    }
    case FtmsOp::StartOrResume:
      if (len != 1) return respond(FtmsResult::InvalidParameter);
      hints_.started = true;
      ++hints_.generation;
      emit_status(ftms_status::kStartedOrResumed, nullptr, 0);
      return respond(FtmsResult::Success);
    case FtmsOp::StopOrPause: {
      if (len != 2) return respond(FtmsResult::InvalidParameter);
      uint8_t param = r.u8();
      if (param != 0x01 && param != 0x02) return respond(FtmsResult::InvalidParameter);
      hints_.started = false;
      ++hints_.generation;
      emit_status(ftms_status::kStoppedOrPaused, &param, 1);
      return respond(FtmsResult::Success);
    }
    case FtmsOp::SetTargetPower: {
      if (!accept_targets_) return respond(FtmsResult::NotSupported);
      if (len != 3) return respond(FtmsResult::InvalidParameter);
      hints_.target_power_w = r.s16();
      hints_.has_target_power = true;
      ++hints_.generation;
      emit_status(ftms_status::kTargetPowerChanged, req + 1, 2);
      return respond(FtmsResult::Success);
    }
    case FtmsOp::SetIndoorBikeSimulation: {
      if (!accept_targets_) return respond(FtmsResult::NotSupported);
      if (len != 7) return respond(FtmsResult::InvalidParameter);
      hints_.wind_mps = r.s16() / 1000.0f;
      hints_.grade_pct = r.s16() / 100.0f;
      hints_.crr = r.u8() / 10000.0f;
      hints_.cw = r.u8() / 100.0f;
      hints_.has_simulation = true;
      ++hints_.generation;
      emit_status(ftms_status::kIndoorBikeSimulationChanged, req + 1, 6);
      return respond(FtmsResult::Success);
    }
    default:
      return respond(FtmsResult::NotSupported);
  }
}

// ---------------------------------------------------------- Cycling Power

size_t encodeCyclingPowerMeasurement(int16_t power_w, bool has_crank, uint16_t crank_revs,
                                     uint16_t last_crank_event_1024, uint8_t* out, size_t cap) {
  LeWriter w(out, cap);
  w.u16(has_crank ? 0x0020 : 0x0000);  // bit 5 : Crank Revolution Data Present
  w.s16(power_w);
  if (has_crank) {
    w.u16(crank_revs);
    w.u16(last_crank_event_1024);
  }
  return w.result();
}

size_t encodeCyclingPowerFeature(uint32_t features, uint8_t* out, size_t cap) {
  LeWriter w(out, cap);
  w.u32(features);
  return w.result();
}

// ------------------------------------------------------------------- CSC

size_t encodeCscMeasurement(uint16_t crank_revs, uint16_t last_crank_event_1024, uint8_t* out,
                            size_t cap) {
  LeWriter w(out, cap);
  w.u8(0x02);  // bit 1 : Crank Revolution Data Present
  w.u16(crank_revs);
  w.u16(last_crank_event_1024);
  return w.result();
}

size_t encodeCscFeature(uint16_t features, uint8_t* out, size_t cap) {
  LeWriter w(out, cap);
  w.u16(features);
  return w.result();
}

// ------------------------------------------------------------ Heart Rate

bool decodeHeartRateMeasurement(const uint8_t* data, size_t len, HeartRateMeasurement* out) {
  HeartRateMeasurement m;
  LeReader r(data, len);
  uint8_t flags = r.u8();
  m.bpm = (flags & 0x01) ? r.u16() : r.u8();
  m.contact_supported = (flags & 0x04) != 0;
  m.contact_detected = (flags & 0x02) != 0;
  if ((m.has_energy = (flags & 0x08) != 0)) m.energy_kj = r.u16();
  if (!r.ok()) return false;
  if (flags & 0x10) {
    while (r.remaining() >= 2 && m.rr_count < HeartRateMeasurement::kMaxRr) {
      m.rr_1024[m.rr_count++] = r.u16();
    }
  }
  *out = m;
  return true;
}

size_t encodeHeartRateMeasurement(uint8_t bpm, uint8_t* out, size_t cap) {
  LeWriter w(out, cap);
  w.u8(0x00);  // FC sur 8 bits, pas de contact ni RR
  w.u8(bpm);
  return w.result();
}

}  // namespace ble
}  // namespace ic800
