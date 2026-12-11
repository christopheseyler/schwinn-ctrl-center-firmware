// Capteurs simulés (IC800_SIM_SENSORS=1) : pédalage à cadence et intensité
// variables, pour faire tourner l'interface sur table avant le câblage des
// vrais capteurs (ISR du reed sur IO47, AS5600 sur IO38 / IO39).
// IC800_SIM_FAST=1 (env waveshare35_simfast) : variations rapides, pour juger
// la réactivité de l'affichage.
#pragma once

#include <cstdint>

#include "app/app_model.h"

namespace app {

class SimSource {
 public:
  // Angle brut simulé : 1000 (desserré) à 3000 (serré).
  static constexpr float kRawLoose = 1000.0f;
  static constexpr float kRawTight = 3000.0f;

  void step(AppModel& model, uint64_t now_us);

 private:
  uint64_t next_pulse_us_ = 0;
};

}  // namespace app
