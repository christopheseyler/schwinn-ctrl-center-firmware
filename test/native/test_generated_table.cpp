// Compile la table générée par tools/fit_power_model.py (src/model) et
// vérifie qu'elle redonne la courbe provisoire attendue dans le firmware.
#include "power_model.h"
#include "power_table.h"
#include "test_harness.h"

using namespace ic800;

TEST(table_generee_courbe_provisoire) {
  PowerModel m;
  m.setTable(&gen::kPowerTable);
  CHECK(!gen::kPowerTableCalibrated);
  PowerInputs in;
  in.crank_hz = 1.5f;  // 90 rpm
  in.percent = 0.0f;
  CHECK_NEAR(m.power(in), 40.0, 0.05);
  in.percent = 50.0f;
  CHECK_NEAR(m.power(in), 195.0, 0.2);
  in.percent = 100.0f;
  CHECK_NEAR(m.power(in), 500.0, 0.5);
  // entre deux points de la table, l'interpolation reste proche de la courbe
  in.percent = 45.0f;
  in.crank_hz = 85.0f / 60.0f;
  double expected = (40.0 + 160.0 * 0.45 + 300.0 * 0.45 * 0.45) * std::pow(85.0 / 90.0, 1.7);
  CHECK_NEAR(m.power(in), expected, expected * 0.01);
}
