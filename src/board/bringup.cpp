#include "board/bringup.h"

#include <Arduino.h>
#include <esp_system.h>

#include <cstdio>

#include "board/board_pins.h"
#include "board/display.h"
#include "board/lgfx_waveshare35.hpp"
#include "display_config.h"

namespace board::bringup {

namespace {

constexpr int kAxpAddr = 0x34;
constexpr uint32_t kScanFreq = 100000;

struct KnownDevice {
  uint8_t addr;
  const char* name;
};

// Périphériques attendus sur le bus I2C de la carte (schéma Waveshare).
constexpr KnownDevice kKnown[] = {
    {0x18, "ES8311 (codec audio)"},
    {0x20, "TCA9554 (extenseur)"},
    {0x34, "AXP2101 (alimentation)"},
    {0x38, "FT6336 (tactile)"},
    {0x51, "PCF85063 (RTC)"},
    {0x6A, "QMI8658 (IMU)"},
    {0x6B, "QMI8658 (IMU)"},
};

const char* knownName(uint8_t addr) {
  for (const auto& d : kKnown)
    if (d.addr == addr) return d.name;
  return "?";
}

bool probe(uint8_t addr) {
  return lgfx::i2c::readRegister8(kI2cPort, addr, 0x00, kScanFreq).has_value();
}

int axpRead(uint8_t reg) {
  auto r = lgfx::i2c::readRegister8(kI2cPort, kAxpAddr, reg, kScanFreq);
  return r.has_value() ? static_cast<int>(r.value()) : -1;
}

// Tensions de l'AXP2101 (fiche technique, registres 0x82..0x9A), en mV.
int dcdcMv(int n, int v) {
  switch (n) {
    case 1: return 1500 + 100 * (v & 0x1F);
    case 2:
    case 3:
    case 4:
      v &= 0x7F;
      if (v <= 70) return 500 + 10 * v;
      if (n == 3 && v >= 88) return 1600 + 100 * (v - 88);
      return 1220 + 20 * (v - 71);
    case 5: return 1400 + 100 * (v & 0x1F);
  }
  return 0;
}

const char* resetReason() {
  switch (esp_reset_reason()) {
    case ESP_RST_POWERON: return "mise sous tension";
    case ESP_RST_SW: return "logiciel";
    case ESP_RST_PANIC: return "plantage";
    case ESP_RST_INT_WDT:
    case ESP_RST_TASK_WDT:
    case ESP_RST_WDT: return "chien de garde";
    case ESP_RST_BROWNOUT: return "baisse de tension";
    case ESP_RST_USB: return "USB";
    case ESP_RST_DEEPSLEEP: return "veille profonde";
    default: return "autre";
  }
}

void reportAxp() {
  const int id = axpRead(0x03);
  if (id < 0) {
    Serial.println("AXP2101 : absent");
    return;
  }
  const int st1 = axpRead(0x00);
  Serial.printf("AXP2101 : id 0x%02X, VBUS %s, batterie %s\n", id,
                (st1 >= 0 && (st1 & 0x20)) ? "ok" : "absent",
                (st1 >= 0 && (st1 & 0x08)) ? "presente" : "absente");

  const int dc_en = axpRead(0x80);
  for (int n = 1; n <= 5; ++n) {
    const int v = axpRead(static_cast<uint8_t>(0x82 + n - 1));
    Serial.printf("  DC%d     %s %4d mV\n", n, (dc_en >> (n - 1)) & 1 ? "on " : "off",
                  dcdcMv(n, v));
  }
  const int ldo_en0 = axpRead(0x90);
  const int ldo_en1 = axpRead(0x91);
  struct Ldo {
    const char* name;
    uint8_t reg;
    int bit;  // bit dans 0x90 (0..7) ou 8 + bit dans 0x91
    int base, step;
  };
  static constexpr Ldo kLdos[] = {
      {"ALDO1", 0x92, 0, 500, 100}, {"ALDO2", 0x93, 1, 500, 100},   {"ALDO3", 0x94, 2, 500, 100},
      {"ALDO4", 0x95, 3, 500, 100}, {"BLDO1", 0x96, 4, 500, 100},   {"BLDO2", 0x97, 5, 500, 100},
      {"CPUSLDO", 0x98, 6, 500, 50}, {"DLDO1", 0x99, 7, 500, 100}, {"DLDO2", 0x9A, 8, 500, 50},
  };
  for (const auto& l : kLdos) {
    const bool on = l.bit < 8 ? (ldo_en0 >> l.bit) & 1 : (ldo_en1 >> (l.bit - 8)) & 1;
    const int v = axpRead(l.reg) & 0x1F;
    Serial.printf("  %-7s %s %4d mV\n", l.name, on ? "on " : "off", l.base + l.step * v);
  }
}

}  // namespace

void report() {
  Serial.println("---- Carte ----");
  Serial.printf("%s rev %d, %d coeurs, %lu MHz, redemarrage : %s\n", ESP.getChipModel(),
                ESP.getChipRevision(), ESP.getChipCores(),
                static_cast<unsigned long>(ESP.getCpuFreqMHz()), resetReason());
  Serial.printf("Flash %lu Mo, PSRAM %lu Ko (libre %lu Ko), tas interne libre %lu Ko\n",
                static_cast<unsigned long>(ESP.getFlashChipSize() >> 20),
                static_cast<unsigned long>(ESP.getPsramSize() >> 10),
                static_cast<unsigned long>(ESP.getFreePsram() >> 10),
                static_cast<unsigned long>(ESP.getFreeHeap() >> 10));

  Serial.printf("Bus I2C carte (SDA %d, SCL %d) :\n", kI2cSda, kI2cScl);
  int found = 0;
  for (uint8_t a = 0x08; a < 0x78; ++a) {
    if (!probe(a)) continue;
    ++found;
    Serial.printf("  0x%02X  %s\n", a, knownName(a));
  }
  if (found == 0) Serial.println("  aucun peripherique");
  for (const auto& d : kKnown) {
    if (d.addr == 0x6A || d.addr == 0x6B) continue;  // IMU : l'une ou l'autre adresse
    if (!probe(d.addr)) Serial.printf("  manquant : 0x%02X %s\n", d.addr, d.name);
  }

  reportAxp();
  Serial.printf("Ecran : rotation %u\n", ic800::display::kLcdRotation);
  Serial.println("---------------");
}

// ---------------------------------------------------------------------------
// Écran de test

namespace {

struct Button {
  int32_t x, y, w, h;
  const char* label;
  bool hit(int32_t px, int32_t py) const {
    return px >= x && px < x + w && py >= y && py < y + h;
  }
};

constexpr int32_t kW = ic800::display::kWidth;
constexpr int32_t kH = ic800::display::kHeight;
constexpr Button kRotBtn{10, kH - 58, 95, 48, "ROTATION"};
constexpr Button kBlBtn{112, kH - 58, 95, 48, "LUMIERE"};
constexpr Button kClrBtn{214, kH - 58, 96, 48, "EFFACER"};
constexpr uint8_t kBrightness[] = {255, 128, 25};

void drawButton(Lgfx& d, const Button& b) {
  d.fillRoundRect(b.x, b.y, b.w, b.h, 8, TFT_DARKGREY);
  d.setTextColor(TFT_WHITE);
  d.setTextDatum(textdatum_t::middle_center);
  d.setFont(&fonts::Font2);
  d.drawString(b.label, b.x + b.w / 2, b.y + b.h / 2);
}

// Couleurs en uint16_t (RGB565) : LovyanGFX lit un uint32_t comme du RGB888.
void crosshair(Lgfx& d, int32_t x, int32_t y, uint16_t color) {
  d.drawFastHLine(x - 8, y, 17, color);
  d.drawFastVLine(x, y - 8, 17, color);
}

void drawStatic(Lgfx& d, uint8_t rotation, uint8_t bl_index) {
  d.fillScreen(TFT_BLACK);
  d.setTextDatum(textdatum_t::top_center);

  // Flèche « haut » : le haut de l'image doit être à l'opposé de l'USB-C.
  d.fillTriangle(kW / 2, 8, kW / 2 - 30, 48, kW / 2 + 30, 48, TFT_YELLOW);
  d.fillRect(kW / 2 - 10, 48, 20, 22, TFT_YELLOW);
  d.setFont(&fonts::Font4);
  d.setTextColor(TFT_YELLOW);
  d.drawString("HAUT", kW / 2, 76);
  d.setFont(&fonts::Font2);
  d.setTextColor(TFT_LIGHTGREY);
  char line[48];
  std::snprintf(line, sizeof line, "rotation %u  -  USB-C en bas ?", rotation);
  d.drawString(line, kW / 2, 104);

  // Barres de couleur : invert faux -> blanc/noir échangés,
  // rgb_order faux -> rouge et bleu échangés.
  struct Bar {
    uint16_t color;  // RGB565 (un uint32_t serait lu comme du RGB888)
    const char* name;
    uint16_t text;
  };
  const Bar bars[] = {{TFT_RED, "ROUGE", TFT_WHITE},
                      {TFT_GREEN, "VERT", TFT_BLACK},
                      {TFT_BLUE, "BLEU", TFT_WHITE},
                      {TFT_WHITE, "BLANC", TFT_BLACK}};
  const int32_t bar_w = (kW - 20) / 4;
  for (int i = 0; i < 4; ++i) {
    const int32_t x = 10 + i * bar_w;
    d.fillRect(x, 130, bar_w, 60, bars[i].color);
    d.setTextColor(bars[i].text);
    d.setTextDatum(textdatum_t::middle_center);
    d.drawString(bars[i].name, x + bar_w / 2, 160);
  }
  // Dégradé de gris : doit aller du noir (gauche) au blanc (droite).
  for (int32_t x = 10; x < kW - 10; ++x) {
    const uint8_t g = static_cast<uint8_t>((x - 10) * 255 / (kW - 21));
    d.drawFastVLine(x, 196, 24, d.color888(g, g, g));
  }

  // Zone de tactile : cible dans chaque coin et au centre.
  d.drawRect(0, 0, kW, kH, TFT_DARKGREY);
  crosshair(d, 10, 10, TFT_CYAN);
  crosshair(d, kW - 11, 10, TFT_CYAN);
  crosshair(d, 10, kH - 70, TFT_CYAN);
  crosshair(d, kW - 11, kH - 70, TFT_CYAN);
  crosshair(d, kW / 2, 330, TFT_CYAN);

  d.setTextDatum(textdatum_t::top_center);
  d.setTextColor(TFT_LIGHTGREY);
  std::snprintf(line, sizeof line, "Touchez les cibles - lumiere %u%%",
                kBrightness[bl_index] * 100 / 255);
  d.drawString(line, kW / 2, 232);

  drawButton(d, kRotBtn);
  drawButton(d, kBlBtn);
  drawButton(d, kClrBtn);
}

void drawTouchInfo(Lgfx& d, int32_t x, int32_t y, int32_t rx, int32_t ry, int32_t min_x,
                   int32_t max_x, int32_t min_y, int32_t max_y) {
  char line[64];
  d.fillRect(1, 252, kW - 2, 40, TFT_BLACK);
  d.setTextDatum(textdatum_t::top_center);
  d.setFont(&fonts::Font2);
  d.setTextColor(TFT_GREEN, TFT_BLACK);
  std::snprintf(line, sizeof line, "x %3ld  y %3ld   (brut %ld, %ld)", static_cast<long>(x),
                static_cast<long>(y), static_cast<long>(rx), static_cast<long>(ry));
  d.drawString(line, kW / 2, 254);
  std::snprintf(line, sizeof line, "x %ld..%ld   y %ld..%ld", static_cast<long>(min_x),
                static_cast<long>(max_x), static_cast<long>(min_y), static_cast<long>(max_y));
  d.drawString(line, kW / 2, 272);
}

}  // namespace

void displayTest() {
  Lgfx& d = lcd();
  uint8_t rotation = ic800::display::kLcdRotation;
  uint8_t bl_index = 0;
  d.setRotation(rotation);
  d.setBrightness(kBrightness[bl_index]);
  drawStatic(d, rotation, bl_index);
  Serial.println("Ecran de test : touchez les cibles (coordonnees sur le port serie)");

  bool was_down = false;
  uint32_t worst_us = 0;
  uint32_t last_report = millis();
  int32_t min_x = 9999, max_x = -1, min_y = 9999, max_y = -1;
  for (;;) {
    uint16_t x = 0, y = 0;
    const uint32_t t0 = micros();
    const bool down = d.getTouch(&x, &y);
    const uint32_t touch_us = micros() - t0;
    if (down) {
      uint16_t rx = 0, ry = 0;
      d.getTouchRaw(&rx, &ry);
      if (x < min_x) min_x = x;
      if (x > max_x) max_x = x;
      if (y < min_y) min_y = y;
      if (y > max_y) max_y = y;
      if (!was_down) {
        Serial.printf("toucher x=%u y=%u (brut %u,%u)\n", x, y, rx, ry);
        if (kRotBtn.hit(x, y)) {
          rotation = rotation == 0 ? 2 : 0;
          d.setRotation(rotation);
          Serial.printf("rotation -> %u\n", rotation);
          drawStatic(d, rotation, bl_index);
        } else if (kBlBtn.hit(x, y)) {
          bl_index = static_cast<uint8_t>((bl_index + 1) % sizeof kBrightness);
          d.setBrightness(kBrightness[bl_index]);
          drawStatic(d, rotation, bl_index);
        } else if (kClrBtn.hit(x, y)) {
          min_x = min_y = 9999;
          max_x = max_y = -1;
          drawStatic(d, rotation, bl_index);
        }
      }
      if (y < kH - 64) d.fillCircle(x, y, 4, TFT_MAGENTA);
      drawTouchInfo(d, x, y, rx, ry, min_x, max_x, min_y, max_y);
    } else if (was_down) {
      Serial.printf("bornes vues : x %ld..%ld  y %ld..%ld\n", static_cast<long>(min_x),
                    static_cast<long>(max_x), static_cast<long>(min_y), static_cast<long>(max_y));
    }
    was_down = down;
    // Latence : durée d'un tour de boucle (lecture du tactile + dessin).
    const uint32_t loop_us = micros() - t0;
    if (loop_us > worst_us) worst_us = loop_us;
    if (loop_us > 40000)
      Serial.printf("lent : tour %lu ms (tactile %lu ms)\n", static_cast<unsigned long>(loop_us / 1000),
                    static_cast<unsigned long>(touch_us / 1000));
    if (millis() - last_report > 10000) {
      last_report = millis();
      Serial.printf("pire tour sur 10 s : %lu ms, tas libre %lu Ko\n",
                    static_cast<unsigned long>(worst_us / 1000),
                    static_cast<unsigned long>(ESP.getFreeHeap() >> 10));
      worst_us = 0;
    }
    delay(15);
  }
}

}  // namespace board::bringup
