#include "board/display.h"

#include <Arduino.h>
#include <esp_heap_caps.h>

#include "board/board_pins.h"
#include "board/lgfx_waveshare35.hpp"
#include "display_config.h"
#include "lvgl.h"

namespace board {

namespace {

Lgfx g_lcd;
lv_display_t* g_disp = nullptr;
volatile bool g_dimmed = false;
volatile bool g_swallow = false;   // toucher de réveil : ignoré jusqu'au relâchement
volatile bool g_touched = false;
uint8_t g_expander_out = 0xFF;

constexpr uint8_t kTcaOutput = 0x01;
constexpr uint8_t kTcaConfig = 0x03;
constexpr int32_t kBufLines = 40;

bool expanderWrite(uint8_t reg, uint8_t value) {
  return lgfx::i2c::writeRegister8(kI2cPort, kExpanderAddr, reg, value).has_value();
}

void expanderSet(int pin, bool high) {
  g_expander_out = high ? (g_expander_out | (1u << pin)) : (g_expander_out & ~(1u << pin));
  expanderWrite(kTcaOutput, g_expander_out);
}

void flushCb(lv_display_t* disp, const lv_area_t* area, uint8_t* px) {
  const int32_t w = lv_area_get_width(area);
  const int32_t h = lv_area_get_height(area);
  g_lcd.startWrite();
  g_lcd.setAddrWindow(area->x1, area->y1, w, h);
  g_lcd.writePixels(reinterpret_cast<lgfx::swap565_t*>(px), w * h);  // déjà dans l'ordre de l'écran
  g_lcd.endWrite();
  lv_display_flush_ready(disp);
}

void touchCb(lv_indev_t*, lv_indev_data_t* data) {
  uint16_t x = 0, y = 0;
  const bool down = g_lcd.getTouch(&x, &y);
  if (down) g_touched = true;
  if (g_dimmed && down) g_swallow = true;  // le réveil est fait par l'application
  if (g_swallow) {
    if (!down) g_swallow = false;
    data->state = LV_INDEV_STATE_RELEASED;
    return;
  }
  data->point.x = x;
  data->point.y = y;
  data->state = down ? LV_INDEV_STATE_PRESSED : LV_INDEV_STATE_RELEASED;
}

}  // namespace

Lgfx& lcd() { return g_lcd; }

bool displayInit() {
  // Bus I2C de la carte, puis reset de l'écran par l'extenseur TCA9554 : les
  // sorties utilisées passent en sortie, l'ampli reste coupé.
  lgfx::i2c::init(kI2cPort, kI2cSda, kI2cScl);
  g_expander_out = static_cast<uint8_t>(~((1u << kExioLcdReset) | (1u << kExioAmpEnable)));
  expanderWrite(kTcaOutput, g_expander_out);
  expanderWrite(kTcaConfig, static_cast<uint8_t>(~((1u << kExioLcdReset) | (1u << kExioAmpEnable))));
  delay(10);
  expanderSet(kExioLcdReset, true);
  delay(120);

  if (!g_lcd.init()) return false;
  g_lcd.setRotation(ic800::display::kLcdRotation);
  g_lcd.setBrightness(0);
  g_lcd.fillScreen(TFT_BLACK);

  lv_init();
  lv_tick_set_cb([]() -> uint32_t { return millis(); });
  g_disp = lv_display_create(ic800::display::kWidth, ic800::display::kHeight);
  const size_t bytes = static_cast<size_t>(ic800::display::kWidth) * kBufLines * 2;
  void* b1 = heap_caps_malloc(bytes, MALLOC_CAP_DMA | MALLOC_CAP_INTERNAL);
  void* b2 = heap_caps_malloc(bytes, MALLOC_CAP_DMA | MALLOC_CAP_INTERNAL);
  if (b1 == nullptr || b2 == nullptr) return false;
  // LVGL produit directement l'ordre d'octets de l'écran (RGB565 « swappé »).
  lv_display_set_color_format(g_disp, LV_COLOR_FORMAT_RGB565_SWAPPED);
  lv_display_set_buffers(g_disp, b1, b2, bytes, LV_DISPLAY_RENDER_MODE_PARTIAL);
  lv_display_set_flush_cb(g_disp, flushCb);

  lv_indev_t* indev = lv_indev_create();
  lv_indev_set_type(indev, LV_INDEV_TYPE_POINTER);
  lv_indev_set_read_cb(indev, touchCb);
  return true;
}

void setBrightness(uint8_t pct) {
  if (pct > 100) pct = 100;
  g_lcd.setBrightness(static_cast<uint8_t>(pct * 255 / 100));
}

void setDimmed(bool dimmed, uint8_t normal_pct) {
  if (dimmed == g_dimmed) return;
  g_dimmed = dimmed;
  setBrightness(dimmed ? (normal_pct < 20 ? normal_pct : 20) : normal_pct);
}

bool dimmed() { return g_dimmed; }

bool takeTouchActivity() {
  const bool t = g_touched;
  g_touched = false;
  return t;
}

void setAmplifier(bool on) { expanderSet(kExioAmpEnable, on); }

}  // namespace board
