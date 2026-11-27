#include <cstring>

#include "format.h"
#include "profile.h"
#include "ride_metrics.h"
#include "test_harness.h"
#include "version.h"

using namespace ic800;

// ---------------------------------------------------------------- profil

TEST(profil_fc_max_par_defaut) {
  CHECK_EQ(defaultHrMax(40), 180);
  CHECK_EQ(defaultHrMax(30), 187);
  Profile p;
  p.age = 40;
  CHECK_EQ(p.effectiveHrMax(), 180);
  p.hr_max = 172;
  CHECK_EQ(p.effectiveHrMax(), 172);
}

TEST(profil_kcal_keytel) {
  Profile m;
  m.weight_kg = 75.0f;
  m.age = 40;
  CHECK_NEAR(keytelKcalPerMin(m, 140.0f), 13.434, 0.01);
  Profile f = m;
  f.gender = Gender::Female;
  CHECK_NEAR(keytelKcalPerMin(f, 140.0f), 8.531, 0.01);
  CHECK(keytelKcalPerMin(m, 0.0f) == 0.0f);
  Profile small;
  small.weight_kg = 50.0f;
  small.age = 20;
  CHECK(keytelKcalPerMin(small, 40.0f) == 0.0f);  // borné à 0
}

TEST(seance_kcal_selon_la_fc) {
  Profile p;
  p.weight_kg = 75.0f;
  p.age = 40;
  RideMetrics r;
  r.setProfile(p);
  RideSample s;
  s.power_w = 150.0f;
  s.hr_bpm = 140;
  s.pedaling = true;
  for (int i = 0; i < 600; ++i) r.update(s, 0.1f);  // 60 s avec FC
  CHECK_NEAR(r.kcal(), 13.434, 0.02);
  s.hr_bpm = 0;
  for (int i = 0; i < 600; ++i) r.update(s, 0.1f);  // 60 s sans FC : travail mécanique
  CHECK_NEAR(r.kcal(), 13.434 + 9000.0 / (0.24 * 4184.0), 0.03);
  r.reset();
  CHECK(r.hasProfile());
  CHECK(r.kcal() == 0.0f);
}

// ---------------------------------------------------------------- formats

TEST(format_duree_hms) {
  char b[16];
  formatHms(2733.0f, b, sizeof b);
  CHECK(std::strcmp(b, "00:45:33") == 0);
  formatHms(59.9f, b, sizeof b);
  CHECK(std::strcmp(b, "00:00:59") == 0);
  formatHms(-5.0f, b, sizeof b);
  CHECK(std::strcmp(b, "00:00:00") == 0);
  formatHms(36001.0f, b, sizeof b);
  CHECK(std::strcmp(b, "10:00:01") == 0);
  char small[4];
  CHECK_EQ(formatHms(2733.0f, small, sizeof small), 3);
  CHECK(std::strcmp(small, "00:") == 0);
}

TEST(format_compte_a_rebours) {
  char b[16];
  formatCountdown(125.0f, b, sizeof b);
  CHECK(std::strcmp(b, "2:05") == 0);
  formatCountdown(124.2f, b, sizeof b);
  CHECK(std::strcmp(b, "2:05") == 0);
  formatCountdown(0.5f, b, sizeof b);
  CHECK(std::strcmp(b, "0:01") == 0);
  formatCountdown(0.0f, b, sizeof b);
  CHECK(std::strcmp(b, "0:00") == 0);
}

TEST(format_valeurs) {
  char b[16];
  formatValue(12.345f, 1, true, b, sizeof b);
  CHECK(std::strcmp(b, "12.3") == 0);
  formatValue(99.6f, 0, true, b, sizeof b);
  CHECK(std::strcmp(b, "100") == 0);
  formatValue(-0.04f, 1, true, b, sizeof b);
  CHECK(std::strcmp(b, "0.0") == 0);
  formatValue(42.0f, 0, false, b, sizeof b);
  CHECK(std::strcmp(b, "--") == 0);
}

// ---------------------------------------------------------------- versions

TEST(version_lecture) {
  Version v;
  CHECK(parseVersion("v1.2.3", &v));
  CHECK(v.major == 1 && v.minor == 2 && v.patch == 3 && v.pre[0] == 0);
  CHECK(parseVersion("1.2", &v));
  CHECK(v.major == 1 && v.minor == 2 && v.patch == 0);
  CHECK(parseVersion("1.2.3-rc1", &v));
  CHECK(std::strcmp(v.pre, "rc1") == 0);
  CHECK(parseVersion("0.1.0+3.gabc123", &v));
  CHECK(v.patch == 0 && v.pre[0] == 0);
  CHECK(!parseVersion("abc", &v));
  CHECK(!parseVersion("1", &v));
  CHECK(!parseVersion("1.x", &v));
  CHECK(!parseVersion("1.2.3-", &v));
  CHECK(!parseVersion("1.2.3 garbage", &v));
}

static int cmp(const char* a, const char* b) {
  Version va, vb;
  parseVersion(a, &va);
  parseVersion(b, &vb);
  return compareVersions(va, vb);
}

TEST(version_comparaison_semver) {
  CHECK(cmp("1.2.3", "1.2.4") < 0);
  CHECK(cmp("1.10.0", "1.9.9") > 0);
  CHECK(cmp("1.0.0-rc1", "1.0.0") < 0);
  CHECK(cmp("1.0.0-rc1", "1.0.0-rc2") < 0);
  CHECK(cmp("1.0.0-rc.2", "1.0.0-rc.10") < 0);
  CHECK(cmp("1.0.0-alpha", "1.0.0-beta") < 0);
  CHECK(cmp("1.0.0-alpha", "1.0.0-alpha.1") < 0);
  CHECK(cmp("0.1.0+3.gabc", "0.1.0") == 0);
}

TEST(version_proposition_ota) {
  CHECK(isNewerVersion("v0.1.1", "0.1.0"));
  CHECK(!isNewerVersion("v0.1.0", "0.1.0+3.gabc"));
  CHECK(!isNewerVersion("v0.0.9", "0.1.0"));
  CHECK(!isNewerVersion("garbage", "0.1.0"));
  CHECK(isNewerVersion("v0.1.0", "0.0.0-dev"));
  CHECK(isNewerVersion("v0.1.0", "unknown"));
}
