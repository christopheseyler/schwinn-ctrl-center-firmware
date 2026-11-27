// Mise à jour OTA depuis les GitHub Releases d'un dépôt public
// (include/ota_config.h).
//
//  check()   : GET https://api.github.com/repos/<dépôt>/releases/latest, compare
//              tag_name à FW_VERSION (SemVer), repère l'asset firmware.bin, sa
//              taille et son SHA-256 (champ « digest » de l'asset, sinon asset
//              firmware.bin.sha256).
//  install() : téléchargement en flux (redirections GitHub suivies, certificats
//              du paquet ESP-IDF) vers la partition OTA libre, SHA-256 calculé au
//              vol et comparé, image validée par esp_ota_end(), puis redémarrage.
//              Retour arrière automatique si la nouvelle image ne démarre pas
//              (voir verifyRollbackLater dans esp_app.cpp).
// Les deux opérations tournent dans une tâche dédiée.
#pragma once

#include <freertos/FreeRTOS.h>
#include <freertos/semphr.h>

#include <cstdint>

#include "app/live_data.h"

namespace net {

class OtaUpdater {
 public:
  void begin();
  void check();
  void install();
  void fill(app::OtaData& out);
  bool busy() const;

 private:
  static void checkTask(void* self);
  static void installTask(void* self);
  void runCheck();
  void runInstall();
  void setState(app::OtaState s, const char* error = nullptr);
  bool fetchExpectedDigest();

  SemaphoreHandle_t mutex_ = nullptr;
  volatile app::OtaState state_ = app::OtaState::Idle;
  volatile uint8_t progress_ = 0;
  char latest_[32] = {};
  char notes_[512] = {};
  char error_[64] = {};
  char asset_url_[384] = {};
  char sha_url_[384] = {};
  char digest_hex_[65] = {};
  uint32_t asset_size_ = 0;
};

}  // namespace net
