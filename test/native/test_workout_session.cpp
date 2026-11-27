#include <cstring>

#include "session.h"
#include "test_harness.h"
#include "workout.h"

using namespace ic800;

namespace {

// A : 10 s cadence 80-90 ; B : 5 s rampe d'intensité ; C : 5 s puissance en % FTP + FC.
Workout testWorkout() {
  return WorkoutBuilder("Test", "")
      .block("A", BlockKind::WarmUp, 10).cadence(80, 90)
      .block("B", BlockKind::Work, 5).intensityRamp(0, 10, 50, 60)
      .block("C", BlockKind::Work, 5).powerFtp(90, 110).hrZone(2, 2)
      .build();
}

Measures meas(float cad, float inten = 0.0f, float pw = 0.0f, uint8_t hr = 0) {
  Measures m;
  m.cadence_rpm = cad;
  m.intensity_pct = inten;
  m.power_w = pw;
  m.hr_bpm = hr;
  return m;
}

}  // namespace

// ---------------------------------------------------------- programmes

TEST(programmes_integres) {
  const auto& list = builtinWorkouts();
  CHECK_EQ(list.size(), 8);
  const uint32_t expected[8] = {1200, 1800, 1800, 2100, 2400, 1200, 1800, 2700};
  for (size_t i = 0; i < list.size() && i < 8; ++i) {
    CHECK_EQ(list[i].totalSeconds(), expected[i]);
    CHECK(std::strlen(list[i].name) > 0);
    for (const Block& b : list[i].blocks) {
      CHECK(b.duration_s > 0);
      CHECK(b.n_targets >= 1 && b.n_targets <= Block::kMaxTargets);
    }
  }
  CHECK(list[4].uses(TargetMetric::Power));      // Threshold
  CHECK(list[7].uses(TargetMetric::HeartRate));  // HR Endurance
  CHECK(!list[7].uses(TargetMetric::Cadence));
}

// ---------------------------------------------------------- déroulement

TEST(entrainement_enchainement_des_blocs) {
  Workout w = testWorkout();
  Profile p;
  WorkoutRunner r;
  r.start(&w, p);
  CHECK(r.active());
  CHECK_EQ(r.blockIndex(), 0);
  CHECK_NEAR(r.totalRemainingS(), 20.0, 1e-4);
  for (int i = 0; i < 10; ++i) r.update(1.0f, meas(85), true);
  CHECK_EQ(r.blockIndex(), 1);
  CHECK_EQ(r.blockChanges(), 1);
  CHECK_NEAR(r.progress(), 0.5, 1e-4);
  // Report du temps qui dépasse : 1,5 s par pas.
  for (int i = 0; i < 4; ++i) r.update(1.5f, meas(85), true);  // 6 s : B fini, 1 s dans C
  CHECK_EQ(r.blockIndex(), 2);
  CHECK_NEAR(r.blockElapsedS(), 1.0, 1e-4);
  for (int i = 0; i < 4; ++i) r.update(1.0f, meas(85), true);
  CHECK(r.finished());
  CHECK(!r.active());
  CHECK(r.currentBlock() == nullptr);
}

TEST(entrainement_pause_fige_le_temps) {
  Workout w = testWorkout();
  WorkoutRunner r;
  r.start(&w, Profile());
  r.update(2.0f, meas(85), true);
  r.update(5.0f, meas(85), false);
  CHECK_NEAR(r.blockElapsedS(), 2.0, 1e-4);
  CHECK_NEAR(r.totalElapsedS(), 2.0, 1e-4);
}

TEST(entrainement_rampe_ftp_et_zone_fc) {
  Workout w = testWorkout();
  Profile p;
  p.ftp_w = 250;
  p.age = 40;  // FC max 180
  WorkoutRunner r;
  r.start(&w, p);
  r.skipBlock();                     // B
  r.update(2.5f, meas(85, 30), true);  // mi-bloc : plage 25-35
  CHECK_EQ(r.targetCount(), 1);
  CHECK_NEAR(r.target(0).lo, 25.0, 1e-3);
  CHECK_NEAR(r.target(0).hi, 35.0, 1e-3);
  r.skipBlock();  // C
  r.update(0.1f, meas(85, 0, 250, 0), true);
  CHECK_EQ(r.targetCount(), 2);
  CHECK_NEAR(r.target(0).lo, 225.0, 1e-3);
  CHECK_NEAR(r.target(0).hi, 275.0, 1e-3);
  CHECK(r.target(1).metric == TargetMetric::HeartRate);
  CHECK(r.target(1).state == Compliance::NoData);  // pas de capteur
  CHECK_NEAR(r.target(1).lo, 108.0, 1e-3);
  CHECK_NEAR(r.target(1).hi, 126.0, 1e-3);
  r.update(0.1f, meas(85, 0, 250, 115), true);
  CHECK(r.target(1).state == Compliance::In);
}

TEST(entrainement_evaluation_et_lissage) {
  Workout w = testWorkout();
  WorkoutRunner r;
  r.start(&w, Profile());
  r.update(0.1f, meas(0), true);
  CHECK(r.target(0).state == Compliance::Below);
  // Échelon de 0 à 100 rpm : ~63 % au bout d'une constante de temps (3 s).
  for (int i = 0; i < 30; ++i) r.update(0.1f, meas(100), true);
  CHECK(r.target(0).value > 60.0f && r.target(0).value < 66.0f);
  for (int i = 0; i < 100; ++i) r.update(0.1f, meas(100), false);
  CHECK(r.target(0).state == Compliance::Above);
}

TEST(entrainement_pourcentage_dans_la_plage) {
  Workout w = testWorkout();
  WorkoutRunner r;
  r.start(&w, Profile());
  // Bloc A (10 s) : 3 s de grâce non comptées, puis 7 s à 85 rpm.
  for (int i = 0; i < 100; ++i) r.update(0.1f, meas(85), true);
  CHECK_NEAR(r.compliancePct(TargetMetric::Cadence), 100.0, 0.5);
  CHECK(r.compliancePct(TargetMetric::Power) < 0.0f);  // jamais évaluée
}

TEST(entrainement_compte_a_rebours_et_skip) {
  Workout w = testWorkout();
  WorkoutRunner r;
  r.start(&w, Profile());
  r.update(5.0f, meas(85), true);
  CHECK_EQ(r.countdown(), 0);
  r.update(2.5f, meas(85), true);  // reste 2,5 s
  CHECK_EQ(r.countdown(), 3);
  r.update(2.1f, meas(85), true);  // reste 0,4 s
  CHECK_EQ(r.countdown(), 1);
  r.skipBlock();
  r.skipBlock();
  CHECK_EQ(r.blockIndex(), 2);
  r.skipBlock();
  CHECK(r.finished());
  CHECK_NEAR(r.progress(), 1.0, 1e-6);
}

// ---------------------------------------------------------- séance

TEST(seance_libre_cycle_de_vie) {
  SessionController s;
  CHECK(s.state() == SessionState::Idle);
  s.prepare(SessionKind::Free);
  CHECK(s.state() == SessionState::Ready);
  s.start();
  CHECK(s.state() == SessionState::Running);

  SessionInputs in;
  in.cadence_rpm = 90.0f;
  in.intensity_pct = 40.0f;
  in.power_w = 150.0f;
  s.update(in, 0.25f);  // pas encore de pédalage
  CHECK(!s.started());
  CHECK(!s.timerRunning());

  in.pedaling = true;
  for (int i = 0; i < 40; ++i) s.update(in, 0.25f);  // 10 s
  CHECK(s.started());
  CHECK(s.timerRunning());
  CHECK_NEAR(s.metrics().elapsedS(), 10.0, 1e-3);
  CHECK_EQ(s.cadenceHistory().size(), 10);
  CHECK_NEAR(s.avgIntensityPct(), 40.0, 1e-3);
  CHECK_NEAR(s.maxCadenceRpm(), 90.0, 1e-3);

  in.pedaling = false;
  for (int i = 0; i < 16; ++i) s.update(in, 0.25f);  // 4 s sans pédaler
  CHECK(s.autoPaused());

  in.pedaling = true;
  s.update(in, 0.25f);
  s.togglePause();
  CHECK(s.state() == SessionState::Paused);
  const float t = s.metrics().elapsedS();
  for (int i = 0; i < 20; ++i) s.update(in, 0.25f);
  CHECK_NEAR(s.metrics().elapsedS(), t, 1e-6);
  s.togglePause();
  CHECK(s.state() == SessionState::Running);

  s.stop();
  CHECK(s.state() == SessionState::Finished);
  const float t2 = s.metrics().elapsedS();
  s.update(in, 1.0f);
  CHECK_NEAR(s.metrics().elapsedS(), t2, 1e-6);
  s.close();
  CHECK(s.state() == SessionState::Idle);

  s.prepare(SessionKind::Free);
  CHECK(s.metrics().elapsedS() == 0.0f);
  CHECK_EQ(s.cadenceHistory().size(), 0);
}

TEST(seance_entrainement_se_termine_seule) {
  Workout w = WorkoutBuilder("Short", "")
                  .block("A", BlockKind::Work, 3).cadence(80, 90)
                  .block("B", BlockKind::Work, 2).cadence(80, 90)
                  .build();
  SessionController s;
  s.prepare(SessionKind::Training, &w);
  s.start();
  CHECK(s.workout().active());
  SessionInputs in;
  in.cadence_rpm = 85.0f;
  in.pedaling = true;
  for (int i = 0; i < 30 && s.state() == SessionState::Running; ++i) s.update(in, 0.25f);
  CHECK(s.state() == SessionState::Finished);
  CHECK(s.workout().finished());
}

TEST(seance_skip_du_dernier_bloc) {
  Workout w = WorkoutBuilder("Short", "").block("A", BlockKind::Work, 30).cadence(80, 90).build();
  SessionController s;
  s.prepare(SessionKind::Training, &w);
  s.start();
  s.skipBlock();
  CHECK(s.state() == SessionState::Finished);
}

TEST(seance_profil_et_kcal) {
  Profile p;
  p.weight_kg = 75.0f;
  p.age = 40;
  SessionController s;
  s.setProfile(p);
  s.prepare(SessionKind::Free);
  s.start();
  SessionInputs in;
  in.pedaling = true;
  in.power_w = 150.0f;
  in.hr_bpm = 140;
  for (int i = 0; i < 600; ++i) s.update(in, 0.1f);
  CHECK_NEAR(s.metrics().kcal(), 13.434, 0.02);
  CHECK_NEAR(s.metrics().config().rider_mass_kg, 75.0, 1e-6);
}
