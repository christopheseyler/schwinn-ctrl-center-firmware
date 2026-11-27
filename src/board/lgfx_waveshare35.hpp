// Configuration LovyanGFX : ST7796 en SPI, rétroéclairage PWM, tactile FT6336.
//
// À vérifier à la mise en route de la carte (phase 1) :
//  - `invert` et `rgb_order` (couleurs inversées ou rouge/bleu échangés) ;
//  - le sens de rotation (include/display_config.h) et les bornes du tactile.
#pragma once

#define LGFX_USE_V1
#include <LovyanGFX.hpp>

#include "board/board_pins.h"
#include "display_config.h"

namespace board {

class Lgfx : public lgfx::LGFX_Device {
 public:
  Lgfx() {
    {
      auto cfg = bus_.config();
      cfg.spi_host = SPI2_HOST;
      cfg.spi_mode = 0;
      cfg.freq_write = 40000000;
      cfg.freq_read = 16000000;
      cfg.spi_3wire = false;
      cfg.use_lock = true;
      cfg.dma_channel = SPI_DMA_CH_AUTO;
      cfg.pin_sclk = kLcdSclk;
      cfg.pin_mosi = kLcdMosi;
      cfg.pin_miso = kLcdMiso;
      cfg.pin_dc = kLcdDc;
      bus_.config(cfg);
      panel_.setBus(&bus_);
    }
    {
      auto cfg = panel_.config();
      cfg.pin_cs = -1;
      cfg.pin_rst = -1;  // reset via TCA9554, fait avant init()
      cfg.pin_busy = -1;
      cfg.panel_width = 320;
      cfg.panel_height = 480;
      cfg.offset_x = 0;
      cfg.offset_y = 0;
      cfg.offset_rotation = 0;
      cfg.dummy_read_pixel = 8;
      cfg.dummy_read_bits = 1;
      cfg.readable = true;
      cfg.invert = true;
      cfg.rgb_order = false;
      cfg.dlen_16bit = false;
      cfg.bus_shared = false;
      panel_.config(cfg);
    }
    {
      auto cfg = light_.config();
      cfg.pin_bl = kLcdBacklight;
      cfg.invert = false;
      cfg.freq = 44100;
      cfg.pwm_channel = 7;
      light_.config(cfg);
      panel_.setLight(&light_);
    }
    {
      auto cfg = touch_.config();
      cfg.x_min = 0;
      cfg.x_max = 319;
      cfg.y_min = 0;
      cfg.y_max = 479;
      cfg.pin_int = -1;  // INT via l'extenseur : lecture par scrutation
      cfg.bus_shared = true;
      cfg.offset_rotation = 0;
      cfg.i2c_port = kI2cPort;
      cfg.i2c_addr = kTouchAddr;
      cfg.pin_sda = kI2cSda;
      cfg.pin_scl = kI2cScl;
      cfg.freq = 400000;
      touch_.config(cfg);
      panel_.setTouch(&touch_);
    }
    setPanel(&panel_);
  }

 private:
  lgfx::Panel_ST7796 panel_;
  lgfx::Bus_SPI bus_;
  lgfx::Light_PWM light_;
  lgfx::Touch_FT5x06 touch_;
};

}  // namespace board
