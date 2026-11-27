// Capteur d'intensité (position du frein magnétique) : filtrage de la valeur
// brute et conversion en pourcentage.
//
// La puissance est calculée sur la valeur BRUTE filtrée (voir power_model.h) ;
// le pourcentage ne sert qu'à l'affichage et au champ "Resistance Level" FTMS.
// Recalibrer l'intensité ne change donc jamais la puissance.
#pragma once

#include <cstddef>
#include <cstdint>

namespace ic800 {

// Médiane glissante sur 5 échantillons (supprime les pics isolés), puis
// moyenne exponentielle.
class IntensityFilter {
 public:
  explicit IntensityFilter(float ema_alpha = 0.2f) : alpha_(ema_alpha) {}

  float update(float raw);
  float value() const { return ema_; }
  bool primed() const { return has_value_; }
  void reset();

 private:
  static constexpr size_t kWindow = 5;
  float window_[kWindow] = {};
  size_t filled_ = 0;
  size_t next_ = 0;
  float ema_ = 0.0f;
  bool has_value_ = false;
  float alpha_;
};

// Calibration en deux points, capturés dans l'assistant :
// desserré à fond -> 0 %, serré à fond -> 100 %. Le sens du capteur n'a pas
// d'importance (inversion automatique).
struct IntensityCalibration {
  // En unités brutes : points de l'angle 12 bits du capteur (4096 par tour,
  // 50 points ≈ 4,4°). Le passage 4095 -> 0 sera déroulé par le pilote du
  // capteur avant d'arriver ici.
  static constexpr float kMinSpan = 50.0f;

  float raw_loose = 0.0f;
  float raw_tight = 0.0f;

  bool valid() const;
  float percent(float raw) const;  // borné à [0, 100]
};

// Valeur entière affichée, avec hystérésis pour éviter qu'elle oscille entre
// deux niveaux quand le capteur est pile entre les deux.
class IntensityDisplay {
 public:
  explicit IntensityDisplay(float hysteresis = 0.6f) : hysteresis_(hysteresis) {}
  int update(float percent);
  int value() const { return shown_; }

 private:
  float hysteresis_;
  int shown_ = -1;
};

}  // namespace ic800
