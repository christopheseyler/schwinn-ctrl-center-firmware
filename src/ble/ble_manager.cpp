#include "ble/ble_manager.h"

#include <Arduino.h>
#include <NimBLEDevice.h>

#include <cmath>
#include <cstdio>
#include <cstring>

#include "fw_version.h"

namespace ble {

namespace {

namespace P = ic800::ble;
using app::ble_option::kCadence;
using app::ble_option::kCps;
using app::ble_option::kCsc;
using app::ble_option::kFtms;
using app::ble_option::kPower;
using app::ble_option::kResistance;

constexpr uint16_t kSvcFtms = 0x1826;
constexpr uint16_t kSvcCps = 0x1818;
constexpr uint16_t kSvcCsc = 0x1816;
constexpr uint16_t kSvcHr = 0x180D;
constexpr uint16_t kSvcDis = 0x180A;
constexpr uint16_t kSvcBattery = 0x180F;

BleManager* g_self = nullptr;

NimBLEServer* g_server = nullptr;
NimBLECharacteristic* g_ibd = nullptr;
NimBLECharacteristic* g_cp = nullptr;
NimBLECharacteristic* g_status = nullptr;
NimBLECharacteristic* g_cps = nullptr;
NimBLECharacteristic* g_csc = nullptr;
NimBLECharacteristic* g_hr = nullptr;
NimBLEClient* g_client = nullptr;
NimBLERemoteCharacteristic* g_battery = nullptr;  // niveau de batterie de la ceinture

// Journal de la ceinture cardio sur le port série.
#define HR_LOG(...) Serial.printf("[FC] " __VA_ARGS__)

class ServerCb : public NimBLEServerCallbacks {
  void onConnect(NimBLEServer*, NimBLEConnInfo& info) override {
    g_self->onCentralConnected(info.getConnHandle(), info.getAddress().toString().c_str());
  }
  void onDisconnect(NimBLEServer*, NimBLEConnInfo& info, int) override {
    g_self->onCentralDisconnected(info.getConnHandle());
  }
} g_server_cb;

class ControlPointCb : public NimBLECharacteristicCallbacks {
  void onWrite(NimBLECharacteristic* c, NimBLEConnInfo&) override {
    const NimBLEAttValue v = c->getValue();
    g_self->onControlPoint(v.data(), v.size());
  }
} g_cp_cb;

class ScanCb : public NimBLEScanCallbacks {
  void onResult(const NimBLEAdvertisedDevice* d) override {
    if (!d->isAdvertisingService(NimBLEUUID(kSvcHr))) return;
    g_self->onScanResult(d->getName().c_str(), d->getAddress().toString().c_str(),
                         d->getAddress().getType(), static_cast<int8_t>(d->getRSSI()));
  }
  void onScanEnd(const NimBLEScanResults&, int) override { g_self->onScanEnd(); }
} g_scan_cb;

class ClientCb : public NimBLEClientCallbacks {
  void onDisconnect(NimBLEClient*, int) override { g_self->onHrDisconnected(); }
} g_client_cb;

void copy(char* dst, size_t cap, const char* src) {
  std::strncpy(dst, src ? src : "", cap - 1);
  dst[cap - 1] = 0;
}

}  // namespace

// ------------------------------------------------------------------- serveur

void BleManager::begin(app::ServiceSettings* cfg) {
  cfg_ = cfg;
  g_self = this;
  mutex_ = xSemaphoreCreateMutex();
  NimBLEDevice::init(cfg_->ble_name);
  NimBLEDevice::setPower(9);
  buildServer();
  startAdvertising();
  xTaskCreatePinnedToCore(hrTask, "ble_hr", 6144, this, 2, nullptr, 0);
}

void BleManager::buildServer() {
  g_server = NimBLEDevice::createServer();
  g_server->setCallbacks(&g_server_cb);
  uint8_t buf[16];
  size_t n;

  // FTMS : vélo d'intérieur. Consignes de puissance et de simulation
  // acceptées pour être affichées (le frein reste manuel).
  NimBLEService* ftms = g_server->createService(NimBLEUUID(kSvcFtms));
  NimBLECharacteristic* feature = ftms->createCharacteristic(NimBLEUUID(static_cast<uint16_t>(0x2ACC)), NIMBLE_PROPERTY::READ);
  n = P::encodeFtmsFeature(P::ftms_feature::kCadence | P::ftms_feature::kTotalDistance |
                               P::ftms_feature::kResistanceLevel | P::ftms_feature::kHeartRate |
                               P::ftms_feature::kPowerMeasurement,
                           P::ftms_target::kPower | P::ftms_target::kIndoorBikeSimulation, buf, sizeof buf);
  feature->setValue(buf, n);
  g_ibd = ftms->createCharacteristic(NimBLEUUID(static_cast<uint16_t>(0x2AD2)), NIMBLE_PROPERTY::NOTIFY);
  g_cp = ftms->createCharacteristic(NimBLEUUID(static_cast<uint16_t>(0x2AD9)),
                                    NIMBLE_PROPERTY::WRITE | NIMBLE_PROPERTY::INDICATE);
  g_cp->setCallbacks(&g_cp_cb);
  g_status = ftms->createCharacteristic(NimBLEUUID(static_cast<uint16_t>(0x2ADA)), NIMBLE_PROPERTY::NOTIFY);
  NimBLECharacteristic* res_range = ftms->createCharacteristic(NimBLEUUID(static_cast<uint16_t>(0x2AD6)), NIMBLE_PROPERTY::READ);
  n = P::encodeSupportedRange(0, 1000, 10, buf, sizeof buf);  // 0 à 100,0 par pas de 1,0
  res_range->setValue(buf, n);
  NimBLECharacteristic* pw_range = ftms->createCharacteristic(NimBLEUUID(static_cast<uint16_t>(0x2AD8)), NIMBLE_PROPERTY::READ);
  n = P::encodeSupportedRange(0, 2000, 1, buf, sizeof buf);
  pw_range->setValue(buf, n);

  // Cycling Power (montres).
  NimBLEService* cps = g_server->createService(NimBLEUUID(kSvcCps));
  g_cps = cps->createCharacteristic(NimBLEUUID(static_cast<uint16_t>(0x2A63)), NIMBLE_PROPERTY::NOTIFY);
  NimBLECharacteristic* cps_feat = cps->createCharacteristic(NimBLEUUID(static_cast<uint16_t>(0x2A65)), NIMBLE_PROPERTY::READ);
  n = P::encodeCyclingPowerFeature(P::cps_feature::kCrankRevolutionData, buf, sizeof buf);
  cps_feat->setValue(buf, n);
  NimBLECharacteristic* cps_loc = cps->createCharacteristic(NimBLEUUID(static_cast<uint16_t>(0x2A5D)), NIMBLE_PROPERTY::READ);
  const uint8_t location_other = 0;
  cps_loc->setValue(&location_other, 1);

  // Cadence (CSC).
  NimBLEService* csc = g_server->createService(NimBLEUUID(kSvcCsc));
  g_csc = csc->createCharacteristic(NimBLEUUID(static_cast<uint16_t>(0x2A5B)), NIMBLE_PROPERTY::NOTIFY);
  NimBLECharacteristic* csc_feat = csc->createCharacteristic(NimBLEUUID(static_cast<uint16_t>(0x2A5C)), NIMBLE_PROPERTY::READ);
  n = P::encodeCscFeature(P::csc_feature::kCrankRevolutionData, buf, sizeof buf);
  csc_feat->setValue(buf, n);
  NimBLECharacteristic* csc_loc = csc->createCharacteristic(NimBLEUUID(static_cast<uint16_t>(0x2A5D)), NIMBLE_PROPERTY::READ);
  csc_loc->setValue(&location_other, 1);

  // Relais de la FC.
  NimBLEService* hr = g_server->createService(NimBLEUUID(kSvcHr));
  g_hr = hr->createCharacteristic(NimBLEUUID(static_cast<uint16_t>(0x2A37)), NIMBLE_PROPERTY::NOTIFY);

  // Informations sur l'appareil.
  NimBLEService* dis = g_server->createService(NimBLEUUID(kSvcDis));
  dis->createCharacteristic(NimBLEUUID(static_cast<uint16_t>(0x2A29)), NIMBLE_PROPERTY::READ)->setValue("DIY");
  dis->createCharacteristic(NimBLEUUID(static_cast<uint16_t>(0x2A24)), NIMBLE_PROPERTY::READ)->setValue("Schwinn IC8 console");
  dis->createCharacteristic(NimBLEUUID(static_cast<uint16_t>(0x2A26)), NIMBLE_PROPERTY::READ)->setValue(FW_VERSION);

  g_server->start();  // démarre aussi les services
}

void BleManager::startAdvertising() {
  NimBLEAdvertising* adv = NimBLEDevice::getAdvertising();
  adv->stop();
  adv->reset();
  adv->enableScanResponse(true);
  adv->setName(cfg_->ble_name);
  if (cfg_->ble_options & kFtms) {
    adv->addServiceUUID(NimBLEUUID(kSvcFtms));
    // Service Data FTMS : machine disponible, type « vélo d'intérieur » (bit 5).
    const uint8_t sd[3] = {0x01, 0x20, 0x00};
    adv->setServiceData(NimBLEUUID(kSvcFtms), sd, sizeof sd);
  }
  if (cfg_->ble_options & kCps) adv->addServiceUUID(NimBLEUUID(kSvcCps));
  if (cfg_->ble_options & kCsc) adv->addServiceUUID(NimBLEUUID(kSvcCsc));
  if (acceptMoreCentrals()) adv->start();
}

bool BleManager::acceptMoreCentrals() const {
  lock();
  const int connected = n_centrals_;
  unlock();
  const int limit = cfg_->hr_addr[0] ? kMaxCentrals - 1 : kMaxCentrals;
  return connected < limit;
}

void BleManager::publish(const Sample& s) {
  lock();
  const bool any = n_centrals_ > 0;
  unlock();
  if (!any) return;
  const int32_t o = cfg_->ble_options;
  uint8_t buf[P::kDefaultNotifyMax];

  if (o & kFtms) {
    P::IndoorBikeData d;
    d.has_speed = true;
    d.speed_kmh = s.speed_kmh;
    d.has_cadence = (o & kCadence) != 0;
    d.cadence_rpm = s.cadence_rpm;
    d.has_distance = true;
    d.distance_m = static_cast<uint32_t>(s.distance_m);
    d.has_resistance = (o & kResistance) && s.intensity_pct >= 0.0f;
    d.resistance_level = static_cast<int16_t>(std::lround(s.intensity_pct));
    d.has_power = (o & kPower) != 0;
    d.power_w = static_cast<int16_t>(std::lround(s.power_w));
    d.has_hr = s.hr_bpm > 0;
    d.hr_bpm = s.hr_bpm;
    // Énergie et temps omis : la trame tient ainsi dans 20 octets (MTU par défaut).
    const size_t n = P::encodeIndoorBikeData(d, buf, sizeof buf);
    if (n) g_ibd->notify(buf, n);
  }
  if ((o & kCps) && (o & kPower)) {
    const size_t n = P::encodeCyclingPowerMeasurement(
        static_cast<int16_t>(std::lround(s.power_w)), (o & kCadence) != 0,
        static_cast<uint16_t>(s.crank_revs), s.last_crank_event_1024, buf, sizeof buf);
    if (n) g_cps->notify(buf, n);
  }
  if ((o & kCsc) && (o & kCadence)) {
    const size_t n = P::encodeCscMeasurement(static_cast<uint16_t>(s.crank_revs),
                                             s.last_crank_event_1024, buf, sizeof buf);
    if (n) g_csc->notify(buf, n);
  }
  if (s.hr_bpm > 0) {
    const size_t n = P::encodeHeartRateMeasurement(s.hr_bpm, buf, sizeof buf);
    if (n) g_hr->notify(buf, n);
  }
}

void BleManager::onControlPoint(const uint8_t* data, size_t len) {
  uint8_t resp[8];
  uint8_t status[16];
  size_t status_len = 0;
  const size_t n = ftms_.handle(data, len, resp, sizeof resp, status, sizeof status, &status_len);
  if (n) g_cp->indicate(resp, n);
  if (status_len) g_status->notify(status, status_len);
}

void BleManager::onCentralConnected(uint16_t handle, const char* addr) {
  lock();
  if (n_centrals_ < kMaxCentrals) {
    centrals_[n_centrals_].handle = handle;
    copy(centrals_[n_centrals_].addr, sizeof centrals_[n_centrals_].addr, addr);
    ++n_centrals_;
  }
  unlock();
  if (acceptMoreCentrals()) NimBLEDevice::getAdvertising()->start();
}

void BleManager::onCentralDisconnected(uint16_t handle) {
  lock();
  for (int i = 0; i < n_centrals_; ++i) {
    if (centrals_[i].handle == handle) {
      centrals_[i] = centrals_[n_centrals_ - 1];
      --n_centrals_;
      break;
    }
  }
  if (n_centrals_ == 0) ftms_.onClientDisconnected();
  unlock();
  if (acceptMoreCentrals()) NimBLEDevice::getAdvertising()->start();
}

void BleManager::disconnectAll() {
  lock();
  Central list[kMaxCentrals];
  const int n = n_centrals_;
  for (int i = 0; i < n; ++i) list[i] = centrals_[i];
  unlock();
  for (int i = 0; i < n; ++i) g_server->disconnect(list[i].handle);
}

void BleManager::setName(const char* name) {
  copy(cfg_->ble_name, sizeof cfg_->ble_name, name);
  app::SettingsStore::saveServices(*cfg_);
  NimBLEDevice::setDeviceName(cfg_->ble_name);
  startAdvertising();
}

void BleManager::setOptions(int32_t options) {
  cfg_->ble_options = options;
  app::SettingsStore::saveServices(*cfg_);
  startAdvertising();
}

// ------------------------------------------------------- ceinture cardio

void BleManager::scanHr() {
  NimBLEScan* scan = NimBLEDevice::getScan();
  if (scan->isScanning()) return;
  lock();
  n_found_ = 0;
  scanning_ = true;
  unlock();
  scan->setScanCallbacks(&g_scan_cb, false);
  scan->setActiveScan(true);
  scan->setInterval(100);
  scan->setWindow(80);
  scan->clearResults();
  if (!scan->start(6000, false, true)) {
    lock();
    scanning_ = false;
    unlock();
  }
}

void BleManager::onScanResult(const char* name, const char* addr, uint8_t addr_type, int8_t rssi) {
  lock();
  bool known = false;
  for (uint8_t i = 0; i < n_found_; ++i) {
    if (std::strcmp(found_[i].addr, addr) == 0) {
      found_[i].rssi = rssi;
      known = true;
    }
  }
  if (!known && n_found_ < app::BleData::kMaxFound) {
    app::BleDevice& d = found_[n_found_];
    copy(d.name, sizeof d.name, name && *name ? name : addr);
    copy(d.addr, sizeof d.addr, addr);
    d.rssi = rssi;
    found_type_[n_found_] = addr_type;
    ++n_found_;
  }
  unlock();
}

void BleManager::onScanEnd() {
  lock();
  scanning_ = false;
  unlock();
}

void BleManager::pairHr(const char* addr) {
  lock();
  for (uint8_t i = 0; i < n_found_; ++i) {
    if (std::strcmp(found_[i].addr, addr) == 0) {
      copy(cfg_->hr_addr, sizeof cfg_->hr_addr, found_[i].addr);
      copy(cfg_->hr_name, sizeof cfg_->hr_name, found_[i].name);
      cfg_->hr_addr_type = found_type_[i];
    }
  }
  unlock();
  app::SettingsStore::saveServices(*cfg_);
  if (g_client && g_client->isConnected()) g_client->disconnect();
  hr_connect_requested_ = true;
}

void BleManager::forgetHr() {
  cfg_->hr_addr[0] = 0;
  cfg_->hr_name[0] = 0;
  app::SettingsStore::saveServices(*cfg_);
  if (g_client && g_client->isConnected()) g_client->disconnect();
}

void BleManager::onHrNotify(const uint8_t* data, size_t len) {
  ++hr_notify_count_;
  hr_last_notify_ms_ = millis();
  P::HeartRateMeasurement m;
  const bool ok = P::decodeHeartRateMeasurement(data, len, &m);
  if (ok) hr_bpm_ = static_cast<uint8_t>(m.bpm > 255 ? 255 : m.bpm);
  if (hr_notify_count_ <= 3) {  // premières trames : contenu brut
    char hex[3 * 16 + 1] = {};
    for (size_t i = 0; i < len && i < 16; ++i) std::snprintf(hex + 3 * i, 4, "%02X ", data[i]);
    HR_LOG("trame %lu : %s-> %s %u bpm\n", static_cast<unsigned long>(hr_notify_count_), hex,
           ok ? "ok" : "illisible", ok ? static_cast<unsigned>(m.bpm) : 0u);
  }
}

void BleManager::onHrBattery(const uint8_t* data, size_t len) {
  if (len > 0) hr_battery_ = data[0];
}

void BleManager::onHrDisconnected() {
  HR_LOG("deconnectee (%lu trames recues)\n", static_cast<unsigned long>(hr_notify_count_));
  hr_connected_ = false;
  hr_bpm_ = 0;
  g_battery = nullptr;
}

void BleManager::hrTask(void* self) {
  auto* m = static_cast<BleManager*>(self);
  for (;;) {
    m->connectHrTask();
    m->maintainHr();
    vTaskDelay(pdMS_TO_TICKS(500));
  }
}

// Ceinture connectée : relecture de la batterie toutes les 60 s, et bilan des
// trames de FC reçues toutes les 10 s.
void BleManager::maintainHr() {
  if (!hr_connected_) return;
  const uint32_t now = millis();
  if (g_battery && now - last_battery_ms_ >= 60000) {
    last_battery_ms_ = now;
    const NimBLEAttValue v = g_battery->readValue();
    if (v.size() > 0) hr_battery_ = v.data()[0];
  }
  if (now - last_hr_report_ms_ >= 10000) {
    last_hr_report_ms_ = now;
    const uint32_t silent = hr_notify_count_ ? (now - hr_last_notify_ms_) / 1000 : 0;
    HR_LOG("%lu trames, %u bpm, batterie %u %%%s\n", static_cast<unsigned long>(hr_notify_count_),
           static_cast<unsigned>(hr_bpm_), static_cast<unsigned>(hr_battery_),
           hr_notify_count_ == 0 ? " - aucune trame (ceinture portee et humidifiee ?)"
                                 : (silent > 5 ? " - plus de trame depuis 5 s" : ""));
  }
}

// Connexion au capteur mémorisé : à la demande (appairage) ou toutes les 10 s.
void BleManager::connectHrTask() {
  if (hr_connected_ || cfg_->hr_addr[0] == 0) return;
  if (NimBLEDevice::getScan()->isScanning()) return;
  if (!hr_connect_requested_ && millis() - last_hr_attempt_ms_ < 10000) return;
  hr_connect_requested_ = false;
  last_hr_attempt_ms_ = millis();
  if (g_client == nullptr) {
    g_client = NimBLEDevice::createClient();
    g_client->setClientCallbacks(&g_client_cb, false);
    g_client->setConnectTimeout(5000);
  }
  HR_LOG("connexion a %s (type %u)...\n", cfg_->hr_addr, cfg_->hr_addr_type);
  if (!g_client->connect(NimBLEAddress(std::string(cfg_->hr_addr), cfg_->hr_addr_type), true)) {
    HR_LOG("echec de connexion, erreur %d\n", g_client->getLastError());
    return;
  }
  HR_LOG("connectee, MTU %u\n", g_client->getMTU());
  NimBLERemoteService* svc = g_client->getService(NimBLEUUID(kSvcHr));
  NimBLERemoteCharacteristic* ch = svc ? svc->getCharacteristic(NimBLEUUID(static_cast<uint16_t>(0x2A37))) : nullptr;
  if (ch == nullptr) {
    HR_LOG("service FC 0x180D / mesure 0x2A37 introuvable (service %s)\n", svc ? "ok" : "absent");
    g_client->disconnect();
    return;
  }
  hr_notify_count_ = 0;
  if (!ch->canNotify() ||
      !ch->subscribe(true, [](NimBLERemoteCharacteristic*, uint8_t* data, size_t len, bool) {
        g_self->onHrNotify(data, len);
      })) {
    HR_LOG("abonnement aux notifications refuse (notify %d, erreur %d)\n", ch->canNotify(),
           g_client->getLastError());
    g_client->disconnect();
    return;
  }
  HR_LOG("abonnee aux mesures de FC\n");

  // Batterie : lue maintenant, puis notifiée si la ceinture le propose, et
  // relue toutes les 60 s (maintainHr).
  hr_battery_ = 0;
  NimBLERemoteService* bas = g_client->getService(NimBLEUUID(kSvcBattery));
  g_battery = bas ? bas->getCharacteristic(NimBLEUUID(static_cast<uint16_t>(0x2A19))) : nullptr;
  if (g_battery && g_battery->canRead()) {
    const NimBLEAttValue v = g_battery->readValue();
    if (v.size() > 0) hr_battery_ = v.data()[0];
    if (g_battery->canNotify()) {
      g_battery->subscribe(true, [](NimBLERemoteCharacteristic*, uint8_t* data, size_t len, bool) {
        g_self->onHrBattery(data, len);
      });
    }
    HR_LOG("batterie %u %% (%u octet(s) lus%s)\n", static_cast<unsigned>(hr_battery_),
           static_cast<unsigned>(v.size()), g_battery->canNotify() ? ", notifiee" : "");
  } else {
    g_battery = nullptr;
    HR_LOG("pas de service batterie 0x180F (service %s)\n", bas ? "ok, mesure absente" : "absent");
  }
  last_battery_ms_ = millis();
  last_hr_report_ms_ = millis();
  hr_connected_ = true;
}

void BleManager::poll() {}

void BleManager::fill(app::BleData& out) {
  lock();
  out.hr_scanning = scanning_;
  out.n_hr_found = n_found_;
  for (uint8_t i = 0; i < n_found_; ++i) out.hr_found[i] = found_[i];
  out.n_centrals = static_cast<uint8_t>(n_centrals_);
  for (int i = 0; i < n_centrals_; ++i) {
    out.centrals[i] = app::BleDevice();
    copy(out.centrals[i].addr, sizeof out.centrals[i].addr, centrals_[i].addr);
  }
  unlock();
  copy(out.hr_name, sizeof out.hr_name, cfg_->hr_name);
  copy(out.hr_addr, sizeof out.hr_addr, cfg_->hr_addr);
  out.hr_connected = hr_connected_;
  out.hr_battery = hr_battery_;
  copy(out.adv_name, sizeof out.adv_name, cfg_->ble_name);
  const int32_t o = cfg_->ble_options;
  out.svc_ftms = o & kFtms;
  out.svc_cps = o & kCps;
  out.svc_csc = o & kCsc;
  out.send_cadence = o & kCadence;
  out.send_power = o & kPower;
  out.send_resistance = o & kResistance;
}

}  // namespace ble
