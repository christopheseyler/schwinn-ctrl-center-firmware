// Programmes d'entraînement intégrés (textes en anglais, affichés tels quels).
// Pour ajouter ou modifier un programme : éditer ce fichier, recompiler.
#include "workout.h"

namespace ic800 {

namespace {

using K = BlockKind;

std::vector<Workout> makeWorkouts() {
  std::vector<Workout> list;

  // 20 min, endurance facile.
  list.push_back(WorkoutBuilder("Easy Spin", "Relaxed endurance ride in heart rate zone 2.")
                     .block("Warm up", K::WarmUp, 180).cadence(80, 90).intensityRamp(10, 20, 20, 30)
                     .block("Steady", K::Steady, 840).cadence(85, 95).intensity(20, 30).hrZone(2, 2)
                     .block("Cool down", K::CoolDown, 180).cadence(75, 90).intensity(10, 20)
                     .build());

  // 30 min, paliers de cadence.
  {
    WorkoutBuilder b("Cadence Builder", "Four 5-minute steps from 80 to 110 rpm.");
    b.block("Warm up", K::WarmUp, 300).cadence(80, 90).intensity(15, 25);
    const float steps[4] = {80, 90, 100, 110};
    for (int i = 0; i < 4; ++i) {
      b.block("Cadence step", K::Work, 300).cadence(steps[i], steps[i] + 5).intensity(25, 35);
      if (i < 3) b.block("Recover", K::Recover, 60).cadence(75, 85).intensity(15, 25);
    }
    b.block("Cool down", K::CoolDown, 120).cadence(75, 85).intensity(10, 20);
    list.push_back(b.build());
  }

  // 30 min, 10 x 30/30.
  {
    WorkoutBuilder b("30/30 Intervals", "Ten 30-second efforts with 30-second recoveries.");
    b.block("Warm up", K::WarmUp, 480).cadence(85, 95).intensityRamp(15, 25, 30, 40);
    for (int i = 0; i < 10; ++i) {
      b.block("Work", K::Work, 30).cadence(100, 110).intensity(60, 70);
      b.block("Recover", K::Recover, 30).cadence(80, 90).intensity(15, 25);
    }
    b.block("Steady", K::Steady, 300).cadence(85, 95).intensity(20, 30);
    b.block("Cool down", K::CoolDown, 420).cadence(80, 90).intensity(10, 20);
    list.push_back(b.build());
  }

  // 35 min, pyramide 1-2-3-4-3-2-1 min.
  {
    WorkoutBuilder b("Pyramid", "Efforts of 1-2-3-4-3-2-1 minutes, 1-minute recoveries.");
    b.block("Warm up", K::WarmUp, 420).cadence(85, 95).intensityRamp(15, 25, 30, 40);
    const uint16_t minutes[7] = {1, 2, 3, 4, 3, 2, 1};
    const float lo[7] = {50, 55, 60, 65, 60, 55, 50};
    for (int i = 0; i < 7; ++i) {
      b.block("Work", K::Work, static_cast<uint16_t>(minutes[i] * 60))
          .cadence(90, 100).intensity(lo[i], lo[i] + 10);
      if (i < 6) b.block("Recover", K::Recover, 60).cadence(80, 90).intensity(15, 25);
    }
    b.block("Cool down", K::CoolDown, 360).cadence(80, 90).intensity(10, 20);
    list.push_back(b.build());
  }

  // 40 min, 2 x 10 min au seuil.
  list.push_back(WorkoutBuilder("Threshold 2x10", "Two 10-minute efforts at 95-105 % of FTP.")
                     .block("Warm up", K::WarmUp, 600).cadence(85, 95).powerFtpRamp(50, 60, 70, 80)
                     .block("Threshold", K::Work, 600).cadence(85, 95).powerFtp(95, 105)
                     .block("Recover", K::Recover, 300).cadence(85, 95).powerFtp(50, 60)
                     .block("Threshold", K::Work, 600).cadence(85, 95).powerFtp(95, 105)
                     .block("Cool down", K::CoolDown, 300).cadence(80, 90).powerFtp(40, 55)
                     .build());

  // 20 min, Tabata 8 x 20/10.
  {
    WorkoutBuilder b("Tabata", "Eight all-out 20-second sprints with 10-second rests.");
    b.block("Warm up", K::WarmUp, 480).cadence(85, 95).intensityRamp(15, 25, 30, 40);
    for (int i = 0; i < 8; ++i) {
      b.block("Sprint", K::Work, 20).cadence(110, 130).intensity(70, 100);
      b.block("Rest", K::Recover, 10).cadence(70, 90).intensity(0, 20);
    }
    b.block("Cool down", K::CoolDown, 480).cadence(80, 90).intensity(10, 20);
    list.push_back(b.build());
  }

  // 30 min, montées à basse cadence.
  {
    WorkoutBuilder b("Hill Climb", "Three 6-minute climbs at low cadence and high resistance.");
    b.block("Warm up", K::WarmUp, 300).cadence(85, 95).intensity(20, 30);
    for (int i = 0; i < 3; ++i) {
      b.block("Climb", K::Work, 360).cadence(60, 70).intensity(60, 80);
      if (i < 2) b.block("Recover", K::Recover, 120).cadence(85, 95).intensity(15, 25);
    }
    b.block("Cool down", K::CoolDown, 180).cadence(80, 90).intensity(10, 20);
    list.push_back(b.build());
  }

  // 45 min, endurance à la FC.
  list.push_back(WorkoutBuilder("HR Endurance", "45 minutes in heart rate zone 2. Needs a heart rate sensor.")
                     .block("Warm up", K::WarmUp, 300).hrZone(1, 2)
                     .block("Endurance", K::Steady, 2100).hrZone(2, 2)
                     .block("Cool down", K::CoolDown, 300).hrZone(1, 1)
                     .build());

  return list;
}

}  // namespace

const std::vector<Workout>& builtinWorkouts() {
  static const std::vector<Workout> list = makeWorkouts();
  return list;
}

}  // namespace ic800
