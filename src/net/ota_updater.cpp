#include "net/ota_updater.h"

#include <Arduino.h>
#include <esp_crt_bundle.h>
#include <esp_heap_caps.h>
#include <esp_http_client.h>
#include <esp_ota_ops.h>
#include <mbedtls/sha256.h>

#include <cstdio>
#include <cstring>

#include "fw_version.h"
#include "ota_config.h"
#include "release_info.h"
#include "version.h"

namespace net {

namespace {

constexpr size_t kMaxJson = 64 * 1024;
constexpr int kTimeoutMs = 20000;

struct Body {
  char* data = nullptr;
  size_t len = 0;
  size_t cap = 0;
};

esp_err_t onHttpEvent(esp_http_client_event_t* e) {
  if (e->event_id == HTTP_EVENT_ON_DATA && e->user_data) {
    Body* b = static_cast<Body*>(e->user_data);
    const size_t n = static_cast<size_t>(e->data_len);
    if (b->len + n + 1 <= b->cap) {
      std::memcpy(b->data + b->len, e->data, n);
      b->len += n;
      b->data[b->len] = 0;
    }
  }
  return ESP_OK;
}

// GET d'un petit document texte (JSON de l'API, fichier .sha256).
bool httpGet(const char* url, Body* body, const char* accept, int* status) {
  esp_http_client_config_t cfg = {};
  cfg.url = url;
  cfg.crt_bundle_attach = esp_crt_bundle_attach;
  cfg.user_agent = OTA_USER_AGENT;
  cfg.timeout_ms = kTimeoutMs;
  cfg.event_handler = onHttpEvent;
  cfg.user_data = body;
  cfg.buffer_size = 4096;
  cfg.buffer_size_tx = 1024;
  cfg.max_redirection_count = 5;
  esp_http_client_handle_t c = esp_http_client_init(&cfg);
  if (c == nullptr) return false;
  if (accept) esp_http_client_set_header(c, "Accept", accept);
  const esp_err_t err = esp_http_client_perform(c);
  *status = esp_http_client_get_status_code(c);
  esp_http_client_cleanup(c);
  return err == ESP_OK;
}

}  // namespace

void OtaUpdater::begin() { mutex_ = xSemaphoreCreateMutex(); }

bool OtaUpdater::busy() const {
  const app::OtaState s = state_;
  return s == app::OtaState::Checking || s == app::OtaState::Downloading ||
         s == app::OtaState::Verifying || s == app::OtaState::Rebooting;
}

void OtaUpdater::setState(app::OtaState s, const char* error) {
  xSemaphoreTake(mutex_, portMAX_DELAY);
  state_ = s;
  if (error) std::snprintf(error_, sizeof error_, "%s", error);
  xSemaphoreGive(mutex_);
  if (error) Serial.printf("OTA : %s\n", error);
}

void OtaUpdater::check() {
  if (busy()) return;
  setState(app::OtaState::Checking);
  xTaskCreatePinnedToCore(checkTask, "ota_check", 12288, this, 2, nullptr, 0);
}

void OtaUpdater::install() {
  if (busy() || state_ != app::OtaState::Available) return;
  progress_ = 0;
  setState(app::OtaState::Downloading);
  xTaskCreatePinnedToCore(installTask, "ota_install", 12288, this, 2, nullptr, 0);
}

void OtaUpdater::checkTask(void* self) {
  static_cast<OtaUpdater*>(self)->runCheck();
  vTaskDelete(nullptr);
}

void OtaUpdater::installTask(void* self) {
  static_cast<OtaUpdater*>(self)->runInstall();
  vTaskDelete(nullptr);
}

void OtaUpdater::runCheck() {
  if (OTA_GITHUB_REPO[0] == 0) {
    setState(app::OtaState::Error, "Update repository not configured");
    return;
  }
  char url[160];
  std::snprintf(url, sizeof url, "https://api.github.com/repos/%s/releases/latest", OTA_GITHUB_REPO);
  Body body;
  body.cap = kMaxJson;
  body.data = static_cast<char*>(heap_caps_malloc(body.cap, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT));
  if (body.data == nullptr) {
    setState(app::OtaState::Error, "Out of memory");
    return;
  }
  body.data[0] = 0;
  int status = 0;
  const bool ok = httpGet(url, &body, "application/vnd.github+json", &status);
  if (!ok || status != 200) {
    heap_caps_free(body.data);
    char msg[64];
    if (status == 404) {
      std::snprintf(msg, sizeof msg, "No release published yet");
    } else {
      std::snprintf(msg, sizeof msg, "GitHub unreachable (HTTP %d)", status);
    }
    setState(app::OtaState::Error, msg);
    return;
  }

  // Seuls les champs utiles sont extraits (release_info, testé sur PC).
  static ic800::ReleaseInfo info;
  const bool parsed = ic800::parseLatestRelease(body.data, body.len, OTA_ASSET_NAME, &info);
  heap_caps_free(body.data);
  if (!parsed) {
    setState(app::OtaState::Error, "Invalid release data");
    return;
  }
  const char* tag = info.tag;
  std::snprintf(asset_url_, sizeof asset_url_, "%s", info.asset_url);
  std::snprintf(sha_url_, sizeof sha_url_, "%s", info.sha_url);
  std::snprintf(digest_hex_, sizeof digest_hex_, "%s", info.asset_sha256);
  asset_size_ = info.asset_size;

  xSemaphoreTake(mutex_, portMAX_DELAY);
  std::snprintf(latest_, sizeof latest_, "%s", tag);
  std::snprintf(notes_, sizeof notes_, "%s", info.notes);
  xSemaphoreGive(mutex_);

  if (!ic800::isNewerVersion(tag, FW_VERSION)) {
    setState(app::OtaState::UpToDate);
    return;
  }
  if (asset_url_[0] == 0) {
    setState(app::OtaState::Error, "Release has no " OTA_ASSET_NAME);
    return;
  }
  setState(app::OtaState::Available);
}

bool OtaUpdater::fetchExpectedDigest() {
  if (digest_hex_[0]) return true;
  if (sha_url_[0] == 0) return false;
  char buf[256];
  Body body;
  body.data = buf;
  body.cap = sizeof buf;
  buf[0] = 0;
  int status = 0;
  if (!httpGet(sha_url_, &body, nullptr, &status) || status != 200) return false;
  return ic800::parseSha256File(buf, body.len, digest_hex_);
}

void OtaUpdater::runInstall() {
  if (!fetchExpectedDigest()) {
    setState(app::OtaState::Error, "No SHA-256 for this release");
    return;
  }
  const esp_partition_t* part = esp_ota_get_next_update_partition(nullptr);
  if (part == nullptr) {
    setState(app::OtaState::Error, "No OTA partition");
    return;
  }
  if (asset_size_ > part->size) {
    setState(app::OtaState::Error, "Image too large");
    return;
  }

  esp_http_client_config_t cfg = {};
  cfg.url = asset_url_;
  cfg.crt_bundle_attach = esp_crt_bundle_attach;
  cfg.user_agent = OTA_USER_AGENT;
  cfg.timeout_ms = kTimeoutMs;
  cfg.buffer_size = 4096;
  cfg.buffer_size_tx = 1024;
  esp_http_client_handle_t c = esp_http_client_init(&cfg);
  if (c == nullptr) {
    setState(app::OtaState::Error, "HTTP init failed");
    return;
  }
  // GitHub redirige l'asset vers son stockage : on suit les redirections.
  int64_t length = -1;
  int status = 0;
  for (int redirects = 0; redirects < 6; ++redirects) {
    if (esp_http_client_open(c, 0) != ESP_OK) break;
    length = esp_http_client_fetch_headers(c);
    status = esp_http_client_get_status_code(c);
    if (status >= 301 && status <= 308 && status != 304) {
      esp_http_client_set_redirection(c);
      esp_http_client_close(c);
      continue;
    }
    break;
  }
  if (status != 200) {
    esp_http_client_cleanup(c);
    char msg[64];
    std::snprintf(msg, sizeof msg, "Download failed (HTTP %d)", status);
    setState(app::OtaState::Error, msg);
    return;
  }
  const uint32_t total = length > 0 ? static_cast<uint32_t>(length) : asset_size_;
  if (total == 0 || total > part->size) {
    esp_http_client_cleanup(c);
    setState(app::OtaState::Error, "Bad image size");
    return;
  }

  esp_ota_handle_t ota = 0;
  if (esp_ota_begin(part, total, &ota) != ESP_OK) {
    esp_http_client_cleanup(c);
    setState(app::OtaState::Error, "Flash erase failed");
    return;
  }
  mbedtls_sha256_context sha;
  mbedtls_sha256_init(&sha);
  mbedtls_sha256_starts(&sha, 0);
  static char buf[4096];
  uint32_t done = 0;
  bool ok = true;
  while (done < total) {
    const int n = esp_http_client_read(c, buf, sizeof buf);
    if (n < 0) {
      ok = false;
      break;
    }
    if (n == 0) {
      if (esp_http_client_is_complete_data_received(c)) break;
      continue;
    }
    mbedtls_sha256_update(&sha, reinterpret_cast<const unsigned char*>(buf), static_cast<size_t>(n));
    if (esp_ota_write(ota, buf, static_cast<size_t>(n)) != ESP_OK) {
      ok = false;
      break;
    }
    done += static_cast<uint32_t>(n);
    progress_ = static_cast<uint8_t>(static_cast<uint64_t>(done) * 100 / total);
  }
  esp_http_client_close(c);
  esp_http_client_cleanup(c);
  unsigned char digest[32];
  mbedtls_sha256_finish(&sha, digest);
  mbedtls_sha256_free(&sha);
  if (!ok || done != total) {
    esp_ota_abort(ota);
    setState(app::OtaState::Error, "Download interrupted");
    return;
  }

  setState(app::OtaState::Verifying);
  char hex[65];
  for (int i = 0; i < 32; ++i) std::snprintf(hex + 2 * i, 3, "%02x", digest[i]);
  if (strcasecmp(hex, digest_hex_) != 0) {
    esp_ota_abort(ota);
    setState(app::OtaState::Error, "SHA-256 mismatch: image rejected");
    return;
  }
  if (esp_ota_end(ota) != ESP_OK) {  // vérifie l'en-tête et l'intégrité de l'image
    setState(app::OtaState::Error, "Invalid firmware image");
    return;
  }
  if (esp_ota_set_boot_partition(part) != ESP_OK) {
    setState(app::OtaState::Error, "Cannot select new image");
    return;
  }
  setState(app::OtaState::Rebooting);
  Serial.printf("OTA : %s installee, redemarrage\n", latest_);
  vTaskDelay(pdMS_TO_TICKS(1500));
  esp_restart();
}

void OtaUpdater::fill(app::OtaData& out) {
  xSemaphoreTake(mutex_, portMAX_DELAY);
  out.state = state_;
  out.progress = progress_;
  std::snprintf(out.latest, sizeof out.latest, "%s", latest_);
  std::snprintf(out.notes, sizeof out.notes, "%s", notes_);
  std::snprintf(out.error, sizeof out.error, "%s", error_);
  xSemaphoreGive(mutex_);
}

}  // namespace net
