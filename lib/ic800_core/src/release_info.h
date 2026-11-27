// Lecture de la réponse GitHub « releases/latest » (JSON) pour la mise à jour
// OTA : seuls les champs utiles sont extraits, sans bibliothèque JSON.
//
//   tag_name, body, assets[].name / browser_download_url / size / digest
#pragma once

#include <cstddef>
#include <cstdint>

namespace ic800 {

struct ReleaseInfo {
  char tag[32] = {};
  char notes[512] = {};         // ASCII seulement (les polices de l'interface)
  bool has_asset = false;       // asset `asset_name` trouvé
  char asset_url[384] = {};
  uint32_t asset_size = 0;
  char asset_sha256[65] = {};   // depuis « digest » (« sha256:<hex> »), vide sinon
  char sha_url[384] = {};       // asset `asset_name`.sha256, vide sinon
};

// Faux si le JSON est invalide ou sans tag_name.
bool parseLatestRelease(const char* json, size_t len, const char* asset_name, ReleaseInfo* out);

// Premier mot de 64 caractères hexadécimaux d'un fichier .sha256 (« <hex>  nom »),
// en minuscules. Faux s'il n'y en a pas.
bool parseSha256File(const char* text, size_t len, char out[65]);

}  // namespace ic800
