#include "cadence.h"
#include "test_harness.h"

using ic800::CadenceCalculator;
using ic800::CadenceConfig;

namespace {

CadenceCalculator make(float ppcr) {
  CadenceConfig cfg;
  cfg.pulses_per_crank_rev = ppcr;
  return CadenceCalculator(cfg);
}

}  // namespace

TEST(cadence_constante_90rpm) {
  CadenceCalculator c = make(3.0f);
  const uint64_t period = 222222;  // 90 rpm × 3 impulsions/tour
  uint64_t t = 1000000;
  for (int i = 0; i < 20; ++i, t += period) CHECK(c.onPulse(t));
  uint64_t last = t - period;
  CHECK_NEAR(c.crankRpmInstant(last + 1000), 90.0, 0.05);
  CHECK_NEAR(c.crankRpmAverage(last + 1000), 90.0, 0.05);
  CHECK(c.isPedaling(last + 1000));
}

TEST(cadence_zero_apres_timeout) {
  CadenceCalculator c = make(1.0f);
  c.onPulse(1000000);
  c.onPulse(1500000);
  CHECK(c.crankRpmInstant(1500000 + 3500000) == 0.0f);
  CHECK(c.crankRpmAverage(1500000 + 3500000) == 0.0f);
  CHECK(!c.isPedaling(1500000 + 3500000));
}

TEST(cadence_decroit_si_impulsion_en_retard) {
  CadenceCalculator c = make(1.0f);
  c.onPulse(1000000);
  c.onPulse(1500000);  // 120 rpm
  CHECK_NEAR(c.crankRpmInstant(1600000), 120.0, 0.01);
  // Une période entière de retard : au plus 60 / 1,0 s = 60 rpm.
  CHECK_NEAR(c.crankRpmInstant(2500000), 60.0, 0.01);
}

TEST(cadence_rejette_les_rebonds) {
  CadenceCalculator c = make(1.0f);
  CHECK(c.onPulse(1000000));
  CHECK(!c.onPulse(1001000));  // 1 ms après : rebond
  CHECK(!c.onPulse(999000));   // horodatage antérieur
  CHECK(c.onPulse(1500000));
  CHECK_EQ(c.totalPulses(), 2);
}

TEST(cadence_premiere_impulsion_apres_arret) {
  CadenceCalculator c = make(1.0f);
  c.onPulse(1000000);
  c.onPulse(1500000);
  c.onPulse(10000000);  // reprise après 8,5 s
  CHECK(c.crankRpmInstant(10000100) == 0.0f);
  c.onPulse(10500000);
  CHECK_NEAR(c.crankRpmInstant(10500100), 120.0, 0.01);
}

TEST(tours_pedalier_rapport_entier) {
  CadenceCalculator c = make(3.0f);
  uint64_t t = 0;
  for (int i = 0; i < 30; ++i) {
    t = 1000000 + static_cast<uint64_t>(i) * 200000;
    c.onPulse(t);
  }
  CHECK_EQ(c.cumulativeCrankRevs(), 10);
  CHECK_EQ(c.lastCrankEventTime1024(), (t * 1024 / 1000000) & 0xFFFF);
}

TEST(tours_pedalier_rapport_fractionnaire) {
  CadenceCalculator c = make(2.5f);
  // impulsions à 0,1 s ; tours complets aux phases 2,5 et 5,0
  for (int k = 0; k < 5; ++k) c.onPulse(1000000 + static_cast<uint64_t>(k) * 100000);
  CHECK_EQ(c.cumulativeCrankRevs(), 2);
  CHECK_EQ(c.lastCrankEventTime1024(), (1400000ull * 1024 / 1000000) & 0xFFFF);

  CadenceCalculator d = make(2.5f);
  for (int k = 0; k < 3; ++k) d.onPulse(1000000 + static_cast<uint64_t>(k) * 100000);
  CHECK_EQ(d.cumulativeCrankRevs(), 1);
  // phase 2,5 atteinte à mi-chemin entre la 2e (1,1 s) et la 3e (1,2 s) impulsion
  CHECK_EQ(d.lastCrankEventTime1024(), (1150000ull * 1024 / 1000000) & 0xFFFF);
}

TEST(tours_pedalier_rapport_inferieur_a_un) {
  CadenceCalculator c = make(0.5f);
  c.onPulse(1000000);
  c.onPulse(1100000);
  c.onPulse(1200000);
  CHECK_EQ(c.cumulativeCrankRevs(), 6);
}

TEST(cadence_moyenne_lisse_les_variations) {
  CadenceCalculator c = make(1.0f);
  // alternance 0,4 s / 0,6 s : instantanée 150 / 100, moyenne 120 rpm
  uint64_t t = 1000000;
  for (int i = 0; i < 12; ++i) {
    c.onPulse(t);
    t += (i % 2 == 0) ? 400000 : 600000;
  }
  uint64_t last = t - ((11 % 2 == 0) ? 400000 : 600000);
  CHECK_NEAR(c.crankRpmAverage(last + 1000), 120.0, 0.5);
}
