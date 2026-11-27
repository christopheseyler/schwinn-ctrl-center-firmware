#include "intensity.h"
#include "power_model.h"
#include "test_harness.h"

using namespace ic800;

TEST(filtre_intensite_ignore_un_pic) {
  IntensityFilter f(0.5f);
  for (int i = 0; i < 5; ++i) f.update(100.0f);
  f.update(5000.0f);
  CHECK_NEAR(f.value(), 100.0, 0.001);
  f.update(100.0f);
  CHECK_NEAR(f.value(), 100.0, 0.001);
}

TEST(filtre_intensite_suit_un_echelon) {
  IntensityFilter f(0.5f);
  for (int i = 0; i < 5; ++i) f.update(0.0f);
  for (int i = 0; i < 30; ++i) f.update(1000.0f);
  CHECK_NEAR(f.value(), 1000.0, 0.5);
}

TEST(calibration_intensite_directe_et_inversee) {
  IntensityCalibration c{1000.0f, 21000.0f};
  CHECK(c.valid());
  CHECK_NEAR(c.percent(11000.0f), 50.0, 1e-4);
  CHECK_NEAR(c.percent(-500.0f), 0.0, 1e-6);
  CHECK_NEAR(c.percent(30000.0f), 100.0, 1e-6);

  IntensityCalibration inv{21000.0f, 1000.0f};
  CHECK_NEAR(inv.percent(16000.0f), 25.0, 1e-4);
  CHECK_NEAR(inv.percent(1000.0f), 100.0, 1e-4);
}

TEST(calibration_intensite_invalide) {
  IntensityCalibration c{1000.0f, 1010.0f};
  CHECK(!c.valid());
  CHECK(c.percent(1005.0f) == 0.0f);
}

TEST(affichage_intensite_hysteresis) {
  IntensityDisplay d(0.6f);
  CHECK_EQ(d.update(50.0f), 50);
  CHECK_EQ(d.update(50.5f), 50);
  CHECK_EQ(d.update(50.7f), 51);
  CHECK_EQ(d.update(51.4f), 51);
  CHECK_EQ(d.update(50.45f), 51);
  CHECK_EQ(d.update(49.9f), 50);
}

namespace {

const float kPos[] = {0.0f, 100.0f};
const float kFreq[] = {1.0f, 2.0f, 3.0f};
const float kDecel[] = {1.0f, 2.0f, 3.0f,   // position 0
                        3.0f, 6.0f, 9.0f};  // position 100
const PowerTable kTablePct = {PosAxis::Percent, FreqAxis::CrankHz, kPos, 2, kFreq, 3, kDecel, 10.0f};
const PowerTable kTableRaw = {PosAxis::Raw, FreqAxis::PulseHz, kPos, 2, kFreq, 3, kDecel, 10.0f};

}  // namespace

TEST(modele_puissance_interpolation_bilineaire) {
  PowerModel m;
  m.setTable(&kTablePct);
  CHECK_NEAR(m.decel(50.0f, 2.0f), 4.0, 1e-5);
  CHECK_NEAR(m.decel(0.0f, 1.5f), 1.5, 1e-5);
  CHECK_NEAR(m.decel(100.0f, 2.5f), 7.5, 1e-5);
  CHECK_NEAR(m.decel(-10.0f, 2.0f), 2.0, 1e-5);  // position bornée
  CHECK_NEAR(m.decel(150.0f, 2.0f), 6.0, 1e-5);
  CHECK_NEAR(m.decel(0.0f, 4.0f), 4.0, 1e-5);    // extrapolation linéaire
  CHECK_NEAR(m.decel(0.0f, 0.5f), 1.0, 1e-5);    // sous la table : 1er point
}

TEST(modele_puissance_watts_et_echelle) {
  PowerModel m;
  m.setTable(&kTablePct);
  PowerInputs in;
  in.percent = 50.0f;
  in.crank_hz = 2.0f;
  CHECK_NEAR(m.power(in), 80.0, 1e-4);  // 10 × 4 × 2
  m.setScale(0.9f);
  CHECK_NEAR(m.power(in), 72.0, 1e-4);
  in.crank_hz = 0.0f;
  CHECK(m.power(in) == 0.0f);
}

TEST(modele_puissance_choix_des_axes) {
  PowerModel m;
  m.setTable(&kTableRaw);
  PowerInputs in;
  in.raw = 100.0f;      // utilisé
  in.percent = 0.0f;    // ignoré
  in.pulse_hz = 3.0f;   // utilisé
  in.crank_hz = 1.0f;   // ignoré
  CHECK_NEAR(m.power(in), 10.0 * 9.0 * 3.0, 1e-3);
}

TEST(modele_puissance_sans_table) {
  PowerModel m;
  PowerInputs in;
  in.crank_hz = 1.5f;
  CHECK(m.power(in) == 0.0f);
}
