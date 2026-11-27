// Éléments réutilisables de l'interface.
#pragma once

#include <cstdint>

#include "app/live_data.h"
#include "lvgl.h"

namespace ui {

// Gros bouton plein (écrans pas encore dessinés dans le PSD).
lv_obj_t* bigButton(lv_obj_t* parent, const char* text, const lv_font_t* font, int32_t x,
                    int32_t y, int32_t w, int32_t h, lv_event_cb_t cb, void* user = nullptr,
                    uint32_t bg = 0x1A1A1A, uint32_t fg = 0xFF0000);

// Label simple.
lv_obj_t* label(lv_obj_t* parent, const char* text, const lv_font_t* font, uint32_t color,
                int32_t x, int32_t y, int32_t w = LV_SIZE_CONTENT,
                lv_text_align_t align = LV_TEXT_ALIGN_LEFT);

// Barre d'état (32 px) : retour optionnel, titre, et à droite les icônes
// Bluetooth (applis connectées), capteur de FC, Wi-Fi, puissance non calibrée.
class StatusBar {
 public:
  void create(lv_obj_t* parent, const char* title, bool back, lv_event_cb_t on_back = nullptr);
  void update(const app::LiveData& d);
  static constexpr int32_t kHeight = 36;

 private:
  lv_obj_t* icons_ = nullptr;
  char last_[48] = {};
};

// Bouton à maintenir (Stop) : texte au centre d'un disque, entouré d'un arc
// qui se remplit pendant la durée de maintien. Relâché avant : l'arc revient
// à zéro. Arc plein : bref flash puis `on_done`.
class HoldButton {
 public:
  lv_obj_t* create(lv_obj_t* parent, const char* text, int32_t x, int32_t y, int32_t diameter,
                   uint32_t hold_ms, void (*on_done)(void* user), void* user);
  float progress() const { return progress_; }

 private:
  static void onEvent(lv_event_t* e);
  static void onTimer(lv_timer_t* t);
  void tick();
  lv_timer_t* timer_ = nullptr;
  lv_obj_t* root_ = nullptr;
  lv_obj_t* disc_ = nullptr;
  lv_obj_t* arc_ = nullptr;
  uint32_t hold_ms_ = 4000;
  uint32_t pressed_at_ = 0;
  bool pressed_ = false;
  bool done_ = false;
  float progress_ = 0.0f;
  void (*on_done_)(void*) = nullptr;
  void* user_ = nullptr;
};

// Volet de commandes d'une séance : il descend sur l'écran par un balayage
// de haut en bas et remonte par un balayage de bas en haut. Voile sombre,
// bouton Stop à maintenir 4 s (disque du PSD « Pause-Stop »), Pause / Play,
// et en option Skip (bloc suivant d'un entraînement). Les tapotements hors
// des boutons ne font rien.
class ControlOverlay {
 public:
  void create(lv_obj_t* scr, bool with_skip);
  void open();
  void close();
  bool isOpen() const { return open_; }
  void setPaused(bool paused);

 private:
  static void onGesture(lv_event_t* e);
  static void onStop(void* user);
  void animateTo(int32_t y, bool hide_at_end);

  lv_obj_t* panel_ = nullptr;
  lv_obj_t* pause_icon_ = nullptr;
  HoldButton stop_;
  bool open_ = false;
  int paused_ = -1;
};

}  // namespace ui
