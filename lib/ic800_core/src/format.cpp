#include "format.h"

#include <cmath>
#include <cstdio>

namespace ic800 {

namespace {

size_t finish(int n, size_t cap) {
  if (n < 0 || cap == 0) return 0;
  return static_cast<size_t>(n) < cap ? static_cast<size_t>(n) : cap - 1;
}

}  // namespace

size_t formatHms(float seconds, char* out, size_t cap) {
  long s = seconds > 0.0f ? static_cast<long>(seconds) : 0;  // tronqué : le chrono avance à la seconde pleine
  const long h = s / 3600;
  s %= 3600;
  return finish(std::snprintf(out, cap, "%02ld:%02ld:%02ld", h, s / 60, s % 60), cap);
}

size_t formatCountdown(float seconds, char* out, size_t cap) {
  long s = seconds > 0.0f ? static_cast<long>(std::ceil(seconds - 1e-3f)) : 0;
  return finish(std::snprintf(out, cap, "%ld:%02ld", s / 60, s % 60), cap);
}

size_t formatValue(float value, int decimals, bool valid, char* out, size_t cap) {
  if (!valid || std::isnan(value)) return finish(std::snprintf(out, cap, "--"), cap);
  if (decimals < 0) decimals = 0;
  double v = value;
  // Évite « -0 » pour les petites valeurs négatives arrondies à zéro.
  const double scale = std::pow(10.0, decimals);
  if (std::fabs(v) * scale < 0.5) v = 0.0;
  return finish(std::snprintf(out, cap, "%.*f", decimals, v), cap);
}

}  // namespace ic800
