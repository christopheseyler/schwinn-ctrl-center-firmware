#include "ride_metrics.h"
#include "test_harness.h"

using namespace ic800;

TEST(seance_cumuls_a_puissance_constante) {
  RideMetrics r;
  RideSample s;
  s.power_w = 200.0f;
  s.cadence_rpm = 90.0f;
  s.speed_kmh = 36.0f;
  s.hr_bpm = 140;
  s.pedaling = true;
  for (int i = 0; i < 100; ++i) r.update(s, 0.1f);
  CHECK(r.running());
  CHECK_NEAR(r.elapsedS(), 10.0, 1e-3);
  CHECK_NEAR(r.distanceM(), 100.0, 0.01);
  CHECK_NEAR(r.energyKJ(), 2.0, 1e-3);
  CHECK_NEAR(r.kcal(), 2000.0 / (0.24 * 4184.0), 1e-3);
  CHECK_NEAR(r.avgPowerW(), 200.0, 0.01);
  CHECK_NEAR(r.maxPowerW(), 200.0, 0.01);
  CHECK_NEAR(r.avgCadenceRpm(), 90.0, 0.01);
  CHECK_NEAR(r.avgSpeedKmh(), 36.0, 0.01);
  CHECK_EQ(r.avgHrBpm(), 140);
  CHECK_EQ(r.maxHrBpm(), 140);
}

TEST(seance_pause_automatique) {
  RideMetrics r;
  RideSample on;
  on.power_w = 100.0f;
  on.pedaling = true;
  for (int i = 0; i < 100; ++i) r.update(on, 0.1f);

  RideSample off;  // ne pédale plus
  for (int i = 0; i < 50; ++i) r.update(off, 0.1f);
  CHECK(!r.running());
  // 10 s de pédalage + environ 3 s de grâce avant la pause
  CHECK(r.elapsedS() > 12.8f && r.elapsedS() < 13.1f);

  for (int i = 0; i < 10; ++i) r.update(on, 0.1f);
  CHECK(r.running());
  CHECK(r.elapsedS() > 13.8f && r.elapsedS() < 14.1f);
}

TEST(seance_reset_conserve_la_config) {
  RideConfig cfg;
  cfg.rider_mass_kg = 90.0f;
  RideMetrics r(cfg);
  RideSample s;
  s.power_w = 150.0f;
  s.pedaling = true;
  r.update(s, 1.0f);
  r.reset();
  CHECK(r.elapsedS() == 0.0f);
  CHECK(!r.running());
  CHECK_NEAR(r.config().rider_mass_kg, 90.0, 1e-6);
}

TEST(vitesse_virtuelle_plausible) {
  float v = virtualSpeedKmh(200.0f, 83.0f);
  CHECK(v > 33.5f && v < 35.5f);
  CHECK(virtualSpeedKmh(0.0f, 83.0f) == 0.0f);
  CHECK(virtualSpeedKmh(400.0f, 83.0f) > v);
}

TEST(zones_frequence_cardiaque) {
  CHECK_EQ(heartRateZone(0, 200), 0);
  CHECK_EQ(heartRateZone(110, 200), 1);
  CHECK_EQ(heartRateZone(130, 200), 2);
  CHECK_EQ(heartRateZone(150, 200), 3);
  CHECK_EQ(heartRateZone(170, 200), 4);
  CHECK_EQ(heartRateZone(185, 200), 5);
}

TEST(tampon_historique_circulaire) {
  HistoryBuffer<int, 3> h;
  CHECK_EQ(h.size(), 0);
  for (int i = 1; i <= 5; ++i) h.push(i);
  CHECK_EQ(h.size(), 3);
  CHECK_EQ(h.at(0), 3);
  CHECK_EQ(h.at(1), 4);
  CHECK_EQ(h.newest(), 5);
  h.clear();
  CHECK_EQ(h.size(), 0);
}
