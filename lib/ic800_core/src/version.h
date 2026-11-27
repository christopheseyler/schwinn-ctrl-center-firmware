// Versions du firmware (« v1.2.3 », « 1.2.3-rc1 », « 0.1.0+3.gabc123 ») et
// comparaison pour la mise à jour OTA, selon les règles de SemVer 2.0 :
// une pré-version (-rc1) précède la version finale ; les métadonnées de
// construction (+...) sont ignorées.
#pragma once

#include <cstddef>

namespace ic800 {

struct Version {
  unsigned major = 0;
  unsigned minor = 0;
  unsigned patch = 0;
  char pre[24] = {};  // identifiants de pré-version, vide si version finale
};

// Accepte un « v » initial, et un numéro de correctif absent (« 1.2 »).
bool parseVersion(const char* text, Version* out);

// < 0 si a < b, 0 si égales, > 0 si a > b.
int compareVersions(const Version& a, const Version& b);

// Vrai si `candidate` est strictement plus récente que `current`. Une
// version illisible n'est jamais proposée.
bool isNewerVersion(const char* candidate, const char* current);

}  // namespace ic800
