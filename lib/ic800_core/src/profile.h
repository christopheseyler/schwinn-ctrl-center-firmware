// Profil du cycliste et estimation des calories.
#pragma once

#include <cstdint>

namespace ic800 {

enum class Gender : uint8_t { Male = 0, Female = 1 };

struct Profile {
  Gender gender = Gender::Male;
  float weight_kg = 75.0f;
  float height_cm = 175.0f;
  uint8_t age = 40;
  uint8_t hr_max = 0;     // 0 = calculée d'après l'âge
  uint16_t ftp_w = 200;   // puissance seuil, pour les consignes en % de FTP

  uint8_t effectiveHrMax() const;
};

// FC max d'après l'âge (Tanaka : 208 - 0,7 × âge), arrondie.
uint8_t defaultHrMax(uint8_t age);

// Dépense d'énergie d'après la FC (Keytel et al. 2005, sans VO2max), en
// kcal/min. Valable en effort (FC > ~90) ; bornée à 0 en dessous.
float keytelKcalPerMin(const Profile& p, float hr_bpm);

// Calories d'après le travail mécanique (J) et le rendement musculaire.
float mechanicalKcal(float work_j, float efficiency);

}  // namespace ic800
