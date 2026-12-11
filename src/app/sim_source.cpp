#include "app/sim_source.h"

#include <cmath>

#ifndef IC800_SIM_FAST
#define IC800_SIM_FAST 0
#endif

namespace app {

void SimSource::step(AppModel& model, uint64_t now_us) {
  const double t = now_us / 1e6;
#if IC800_SIM_FAST
  // Réactivité de l'affichage : aller-retour de la cadence 30 -> 150 rpm en
  // 4 s et de l'intensité 0 -> 100 % en 3 s, sans arrêt.
  auto triangle = [](double x) { return 1.0 - std::fabs(2.0 * x - 1.0); };  // 0..1..0
  const bool pedaling = true;
  const float cadence = static_cast<float>(30.0 + 120.0 * triangle(std::fmod(t / 8.0, 1.0)));
  const float intensity = static_cast<float>(100.0 * triangle(std::fmod(t / 6.0, 1.0)));
#else
  // Cycle de 4 min : 3 min de pédalage varié, 1 min d'arrêt (pause auto).
  const double phase = std::fmod(t, 240.0);
  const bool pedaling = phase < 180.0;
  const float cadence = static_cast<float>(85.0 + 12.0 * std::sin(t / 9.0));
  const float intensity = static_cast<float>(40.0 + 25.0 * std::sin(t / 37.0));
#endif

  if (pedaling) {
    const float ppr = model.settings().pulses_per_rev;
    const uint64_t period = static_cast<uint64_t>(60e6 / (cadence * ppr));
    if (next_pulse_us_ == 0 || next_pulse_us_ + 2 * period < now_us) next_pulse_us_ = now_us;
    while (next_pulse_us_ <= now_us) {
      model.onPulse(next_pulse_us_);
      next_pulse_us_ += period;
    }
  } else {
    next_pulse_us_ = 0;
  }
  model.onAngle(kRawLoose + (kRawTight - kRawLoose) * intensity / 100.0f);
  model.setSensorStatus(true, 0);
}

}  // namespace app
