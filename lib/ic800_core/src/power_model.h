// Modèle de puissance du frein magnétique.
//
// Principe : pendant une décélération libre (pieds retirés), le couple de
// freinage ralentit le volant. En mesurant la décroissance de la fréquence
// d'impulsions f, on obtient a(position, f) = -df/dt (Hz/s). La puissance
// dissipée vaut alors P = K × a × f, où K regroupe l'inertie du volant et les
// constantes du capteur (un seul scalaire, ajusté sur une référence).
//
// La table a(position, f) est générée par tools/fit_power_model.py.
// Deux variantes :
//  - table calibrée : position = valeur brute du capteur, f = Hz d'impulsions ;
//  - table provisoire : position = % d'intensité, f = Hz de pédalier.
#pragma once

#include <cstddef>
#include <cstdint>

namespace ic800 {

enum class PosAxis : uint8_t { Raw, Percent };
enum class FreqAxis : uint8_t { PulseHz, CrankHz };

struct PowerTable {
  PosAxis pos_axis;
  FreqAxis freq_axis;
  const float* pos;    // croissant, n_pos valeurs
  size_t n_pos;
  const float* freq;   // croissant, n_freq valeurs
  size_t n_freq;
  const float* decel;  // n_pos × n_freq, ligne = position (Hz/s)
  float k;             // W / (Hz × Hz/s)
};

struct PowerInputs {
  float raw = 0.0f;
  float percent = 0.0f;
  float pulse_hz = 0.0f;
  float crank_hz = 0.0f;
};

class PowerModel {
 public:
  void setTable(const PowerTable* table) { table_ = table; }
  const PowerTable* table() const { return table_; }
  void setScale(float scale) { scale_ = scale; }
  float scale() const { return scale_; }

  // Puissance en W (>= 0). 0 si aucune table ou pas de pédalage.
  float power(const PowerInputs& in) const;

  // Décélération interpolée (bilinéaire). Position bornée aux extrémités de
  // la table ; fréquence prolongée linéairement au-delà de la table.
  float decel(float pos, float freq) const;

 private:
  const PowerTable* table_ = nullptr;
  float scale_ = 1.0f;
};

}  // namespace ic800
