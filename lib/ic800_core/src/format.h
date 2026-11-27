// Mise en forme des valeurs affichées (textes ASCII, interface en anglais).
// Toutes les fonctions écrivent une chaîne terminée par 0 et retournent sa
// longueur (tronquée à cap - 1).
#pragma once

#include <cstddef>

namespace ic800 {

// Durée en hh:mm:ss (« 00:45:33 »), comme sur la maquette.
size_t formatHms(float seconds, char* out, size_t cap);

// Compte à rebours en m:ss (« 2:05 ») ; arrondi à la seconde supérieure
// pour que l'affichage passe à 0:00 au moment exact de la fin.
size_t formatCountdown(float seconds, char* out, size_t cap);

// Valeur arrondie avec `decimals` décimales (point décimal), ou « -- » si
// absente.
size_t formatValue(float value, int decimals, bool valid, char* out, size_t cap);

}  // namespace ic800
