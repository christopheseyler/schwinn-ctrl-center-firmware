// Octets de référence calculés à la main d'après les spécifications
// Bluetooth SIG (FTMS 1.0, CPS 1.1, CSCS 1.0, HRS 1.0), little-endian.
#include "ble_protocol.h"
#include "test_harness.h"

using namespace ic800::ble;

TEST(ftms_indoor_bike_data_trame_console) {
  IndoorBikeData d;
  d.has_speed = true;
  d.speed_kmh = 25.5f;        // 2550 = 0x09F6
  d.has_cadence = true;
  d.cadence_rpm = 90.0f;      // 180 = 0x00B4
  d.has_distance = true;
  d.distance_m = 1234;        // 0x0004D2
  d.has_resistance = true;
  d.resistance_level = 42;    // 0x002A
  d.has_power = true;
  d.power_w = 210;            // 0x00D2
  d.has_hr = true;
  d.hr_bpm = 150;             // 0x96
  d.has_elapsed = true;
  d.elapsed_s = 600;          // 0x0258
  uint8_t buf[kDefaultNotifyMax];
  size_t n = encodeIndoorBikeData(d, buf, sizeof buf);
  // flags = cadence|distance|résistance|puissance|FC|temps = 0x0A74
  CHECK_BYTES(buf, n, 0x74, 0x0A, 0xF6, 0x09, 0xB4, 0x00, 0xD2, 0x04, 0x00, 0x2A, 0x00, 0xD2,
              0x00, 0x96, 0x58, 0x02);
}

TEST(ftms_indoor_bike_data_sans_vitesse) {
  IndoorBikeData d;
  d.has_power = true;
  d.power_w = -1;
  uint8_t buf[8];
  size_t n = encodeIndoorBikeData(d, buf, sizeof buf);
  CHECK_BYTES(buf, n, 0x41, 0x00, 0xFF, 0xFF);  // More Data + puissance
}

TEST(ftms_indoor_bike_data_aller_retour_complet) {
  IndoorBikeData d;
  d.has_speed = true;
  d.speed_kmh = 31.42f;
  d.has_avg_speed = true;
  d.avg_speed_kmh = 28.0f;
  d.has_cadence = true;
  d.cadence_rpm = 87.5f;
  d.has_avg_cadence = true;
  d.avg_cadence_rpm = 80.0f;
  d.has_distance = true;
  d.distance_m = 70000;
  d.has_resistance = true;
  d.resistance_level = 77;
  d.has_power = true;
  d.power_w = 333;
  d.has_avg_power = true;
  d.avg_power_w = 250;
  d.has_energy = true;
  d.energy_total_kcal = 456;
  d.energy_per_hour_kcal = 900;
  d.energy_per_minute_kcal = 15;
  d.has_hr = true;
  d.hr_bpm = 161;
  d.has_met = true;
  d.met = 9.3f;
  d.has_elapsed = true;
  d.elapsed_s = 3600;
  d.has_remaining = true;
  d.remaining_s = 120;
  uint8_t buf[64];
  size_t n = encodeIndoorBikeData(d, buf, sizeof buf);
  CHECK_EQ(n, 2 + 2 + 2 + 2 + 2 + 3 + 2 + 2 + 2 + 5 + 1 + 1 + 2 + 2);

  IndoorBikeData r;
  CHECK(decodeIndoorBikeData(buf, n, &r));
  CHECK(r.has_speed && r.has_avg_speed && r.has_cadence && r.has_avg_cadence);
  CHECK_NEAR(r.speed_kmh, 31.42, 0.005);
  CHECK_NEAR(r.avg_speed_kmh, 28.0, 0.005);
  CHECK_NEAR(r.cadence_rpm, 87.5, 1e-6);
  CHECK_NEAR(r.avg_cadence_rpm, 80.0, 1e-6);
  CHECK_EQ(r.distance_m, 70000);
  CHECK_EQ(r.resistance_level, 77);
  CHECK_EQ(r.power_w, 333);
  CHECK_EQ(r.avg_power_w, 250);
  CHECK_EQ(r.energy_total_kcal, 456);
  CHECK_EQ(r.energy_per_hour_kcal, 900);
  CHECK_EQ(r.energy_per_minute_kcal, 15);
  CHECK_EQ(r.hr_bpm, 161);
  CHECK_NEAR(r.met, 9.3, 1e-5);
  CHECK_EQ(r.elapsed_s, 3600);
  CHECK_EQ(r.remaining_s, 120);
}

TEST(ftms_indoor_bike_data_trame_tronquee) {
  const uint8_t trunc[] = {0x44, 0x00, 0xB4};  // cadence + puissance annoncées
  IndoorBikeData r;
  CHECK(!decodeIndoorBikeData(trunc, sizeof trunc, &r));
}

TEST(ftms_tampon_trop_petit) {
  IndoorBikeData d;
  d.has_speed = true;
  d.has_cadence = true;
  uint8_t buf[4];
  CHECK_EQ(encodeIndoorBikeData(d, buf, sizeof buf), 0);
}

TEST(ftms_feature_et_plages) {
  uint8_t buf[8];
  uint32_t machine = ftms_feature::kCadence | ftms_feature::kTotalDistance |
                     ftms_feature::kResistanceLevel | ftms_feature::kHeartRate |
                     ftms_feature::kElapsedTime | ftms_feature::kPowerMeasurement;
  uint32_t target = ftms_target::kPower | ftms_target::kIndoorBikeSimulation;
  size_t n = encodeFtmsFeature(machine, target, buf, sizeof buf);
  CHECK_BYTES(buf, n, 0x86, 0x54, 0x00, 0x00, 0x08, 0x20, 0x00, 0x00);

  n = encodeSupportedRange(0, 1000, 10, buf, sizeof buf);
  CHECK_BYTES(buf, n, 0x00, 0x00, 0xE8, 0x03, 0x0A, 0x00);
}

TEST(ftms_control_point_sequence) {
  FtmsControlHandler h(true);
  uint8_t resp[8], st[16];
  size_t st_len = 0;

  const uint8_t power[] = {0x05, 0xC8, 0x00};  // 200 W
  size_t n = h.handle(power, sizeof power, resp, sizeof resp, st, sizeof st, &st_len);
  CHECK_BYTES(resp, n, 0x80, 0x05, 0x05);  // contrôle non accordé
  CHECK_EQ(st_len, 0);

  const uint8_t req[] = {0x00};
  n = h.handle(req, sizeof req, resp, sizeof resp, st, sizeof st, &st_len);
  CHECK_BYTES(resp, n, 0x80, 0x00, 0x01);
  CHECK(h.hasControl());

  n = h.handle(power, sizeof power, resp, sizeof resp, st, sizeof st, &st_len);
  CHECK_BYTES(resp, n, 0x80, 0x05, 0x01);
  CHECK_BYTES(st, st_len, 0x08, 0xC8, 0x00);
  CHECK(h.hints().has_target_power);
  CHECK_EQ(h.hints().target_power_w, 200);

  // pente 5,00 %, Crr 0,0040, Cw 0,51
  const uint8_t sim[] = {0x11, 0x00, 0x00, 0xF4, 0x01, 0x28, 0x33};
  n = h.handle(sim, sizeof sim, resp, sizeof resp, st, sizeof st, &st_len);
  CHECK_BYTES(resp, n, 0x80, 0x11, 0x01);
  CHECK_BYTES(st, st_len, 0x12, 0x00, 0x00, 0xF4, 0x01, 0x28, 0x33);
  CHECK_NEAR(h.hints().grade_pct, 5.0, 1e-5);
  CHECK_NEAR(h.hints().crr, 0.004, 1e-6);
  CHECK_NEAR(h.hints().cw, 0.51, 1e-6);

  const uint8_t start[] = {0x07};
  n = h.handle(start, sizeof start, resp, sizeof resp, st, sizeof st, &st_len);
  CHECK_BYTES(resp, n, 0x80, 0x07, 0x01);
  CHECK_BYTES(st, st_len, 0x04);
  CHECK(h.hints().started);

  const uint8_t pause[] = {0x08, 0x02};
  n = h.handle(pause, sizeof pause, resp, sizeof resp, st, sizeof st, &st_len);
  CHECK_BYTES(resp, n, 0x80, 0x08, 0x01);
  CHECK_BYTES(st, st_len, 0x02, 0x02);
  CHECK(!h.hints().started);

  const uint8_t incline[] = {0x03, 0x10, 0x00};
  n = h.handle(incline, sizeof incline, resp, sizeof resp, st, sizeof st, &st_len);
  CHECK_BYTES(resp, n, 0x80, 0x03, 0x02);  // non supporté
  CHECK_EQ(st_len, 0);

  const uint8_t bad_len[] = {0x05, 0xC8};
  n = h.handle(bad_len, sizeof bad_len, resp, sizeof resp, st, sizeof st, &st_len);
  CHECK_BYTES(resp, n, 0x80, 0x05, 0x03);

  const uint8_t reset[] = {0x01};
  uint32_t gen = h.hints().generation;
  n = h.handle(reset, sizeof reset, resp, sizeof resp, st, sizeof st, &st_len);
  CHECK_BYTES(resp, n, 0x80, 0x01, 0x01);
  CHECK_BYTES(st, st_len, 0x01);
  CHECK(!h.hints().has_target_power);
  CHECK(h.hints().generation > gen);

  h.onClientDisconnected();
  CHECK(!h.hasControl());
}

TEST(ftms_control_point_consignes_refusees) {
  FtmsControlHandler h(false);
  uint8_t resp[8], st[16];
  size_t st_len = 0;
  const uint8_t req[] = {0x00};
  h.handle(req, sizeof req, resp, sizeof resp, st, sizeof st, &st_len);
  const uint8_t power[] = {0x05, 0xC8, 0x00};
  size_t n = h.handle(power, sizeof power, resp, sizeof resp, st, sizeof st, &st_len);
  CHECK_BYTES(resp, n, 0x80, 0x05, 0x02);
  CHECK(!h.hints().has_target_power);
}

TEST(cps_mesure_avec_pedalier) {
  uint8_t buf[16];
  size_t n = encodeCyclingPowerMeasurement(250, true, 300, 0x1234, buf, sizeof buf);
  CHECK_BYTES(buf, n, 0x20, 0x00, 0xFA, 0x00, 0x2C, 0x01, 0x34, 0x12);
  n = encodeCyclingPowerMeasurement(250, false, 0, 0, buf, sizeof buf);
  CHECK_BYTES(buf, n, 0x00, 0x00, 0xFA, 0x00);
  n = encodeCyclingPowerFeature(cps_feature::kCrankRevolutionData, buf, sizeof buf);
  CHECK_BYTES(buf, n, 0x08, 0x00, 0x00, 0x00);
}

TEST(csc_mesure_pedalier) {
  uint8_t buf[8];
  size_t n = encodeCscMeasurement(300, 0x1234, buf, sizeof buf);
  CHECK_BYTES(buf, n, 0x02, 0x2C, 0x01, 0x34, 0x12);
  n = encodeCscFeature(csc_feature::kCrankRevolutionData, buf, sizeof buf);
  CHECK_BYTES(buf, n, 0x02, 0x00);
}

TEST(hr_decodage_ceinture) {
  // contact détecté + supporté + 2 intervalles RR, FC 72 bpm sur 8 bits
  const uint8_t m8[] = {0x16, 0x48, 0x33, 0x03, 0x40, 0x03};
  HeartRateMeasurement hr;
  CHECK(decodeHeartRateMeasurement(m8, sizeof m8, &hr));
  CHECK_EQ(hr.bpm, 72);
  CHECK(hr.contact_supported && hr.contact_detected);
  CHECK_EQ(hr.rr_count, 2);
  CHECK_EQ(hr.rr_1024[0], 0x0333);
  CHECK_EQ(hr.rr_1024[1], 0x0340);

  // FC sur 16 bits + énergie dépensée
  const uint8_t m16[] = {0x09, 0x9A, 0x00, 0x10, 0x00};
  CHECK(decodeHeartRateMeasurement(m16, sizeof m16, &hr));
  CHECK_EQ(hr.bpm, 154);
  CHECK(hr.has_energy);
  CHECK_EQ(hr.energy_kj, 16);
  CHECK(!hr.contact_supported);

  const uint8_t trunc[] = {0x01, 0x9A};
  CHECK(!decodeHeartRateMeasurement(trunc, sizeof trunc, &hr));
}

TEST(hr_relais) {
  uint8_t buf[4];
  size_t n = encodeHeartRateMeasurement(143, buf, sizeof buf);
  CHECK_BYTES(buf, n, 0x00, 0x8F);
}
