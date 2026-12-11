// Réglages : barre d'icônes à gauche et panneau clair à droite (PSD
// « Settings »). Le contenu des onglets n'est pas encore dessiné : mise en
// page provisoire dans le panneau, dans les couleurs de la charte.
//
// Onglets : 0 Profile, 1 Bluetooth, 2 Network (Wi-Fi), 3 Calibration,
// 4 Update ; l'icône du bas revient à l'accueil.
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>

#include "ui/design_tokens.h"
#include "ui/images/psd_icons.h"
#include "ui/theme.h"
#include "ui/ui.h"
#include "ui/widgets.h"

namespace ui {

namespace {

namespace TS = tokens::settings;

constexpr int32_t kPanelX = TS::background::settings_screen_bg.x;  // 80
constexpr int32_t kPanelW = TS::background::settings_screen_bg.w;  // 240
constexpr int32_t kPad = 12;
constexpr int32_t kInnerW = kPanelW - 2 * kPad;
constexpr int kTabCount = 5;

struct IconDef {
  const tokens::Token* tok;
  const lv_image_dsc_t* img;
  const lv_image_dsc_t* glow;
};

const IconDef kIcons[] = {
    {&TS::icone_profile_off, &icon_profile, &icon_profile_glow},
    {&TS::icone_bluetooth, &icon_bluetooth, &icon_bluetooth_glow},
    {&TS::icone_wifi, &icon_wifi, &icon_wifi_glow},
    {&TS::icone_calibration, &icon_calibration, &icon_calibration_glow},
    {&TS::icone_update, &icon_update, &icon_update_glow},
    {&TS::icone_back, &icon_back, &icon_back_glow},
};

// --------------------------------------------------------------- éléments

lv_obj_t* text(lv_obj_t* parent, const char* s, const lv_font_t* f, uint32_t color, int32_t x,
               int32_t y, int32_t w = kInnerW, lv_text_align_t align = LV_TEXT_ALIGN_LEFT) {
  return label(parent, s, f, color, x, y, w, align);
}

lv_obj_t* button(lv_obj_t* parent, const char* s, int32_t x, int32_t y, int32_t w, int32_t h,
                 lv_event_cb_t cb, void* user, bool enabled = true) {
  lv_obj_t* b = lv_button_create(parent);
  lv_obj_set_pos(b, x, y);
  lv_obj_set_size(b, w, h);
  lv_obj_set_style_radius(b, 8, 0);
  lv_obj_set_style_shadow_width(b, 0, 0);
  lv_obj_set_style_bg_color(b, theme::c(theme::kIconBar), 0);
  lv_obj_set_style_bg_color(b, theme::c(theme::kButtonPressed), LV_STATE_PRESSED);
  lv_obj_set_style_bg_color(b, theme::c(0xB8B8B8), LV_STATE_DISABLED);
  lv_obj_t* l = lv_label_create(b);
  lv_label_set_text(l, s);
  lv_obj_set_style_text_font(l, theme::small(), 0);
  lv_obj_set_style_text_color(l, theme::c(theme::kValue), 0);
  lv_obj_center(l);
  if (cb) lv_obj_add_event_cb(b, cb, LV_EVENT_CLICKED, user);
  if (!enabled) lv_obj_add_state(b, LV_STATE_DISABLED);
  return b;
}

lv_obj_t* toggle(lv_obj_t* parent, const char* s, int32_t y, bool on, lv_event_cb_t cb,
                 void* user) {
  text(parent, s, theme::small(), theme::kInk, kPad, y + 6, kInnerW - 60);
  lv_obj_t* sw = lv_switch_create(parent);
  lv_obj_set_pos(sw, kPad + kInnerW - 52, y);
  lv_obj_set_size(sw, 52, 28);
  lv_obj_set_style_bg_color(sw, theme::c(theme::kLabel),
                            static_cast<lv_style_selector_t>(LV_PART_INDICATOR) | LV_STATE_CHECKED);
  if (on) lv_obj_add_state(sw, LV_STATE_CHECKED);
  lv_obj_add_event_cb(sw, cb, LV_EVENT_VALUE_CHANGED, user);
  return sw;
}

lv_obj_t* separator(lv_obj_t* parent, int32_t y) {
  lv_obj_t* l = lv_obj_create(parent);
  lv_obj_set_pos(l, kPad, y);
  lv_obj_set_size(l, kInnerW, 1);
  lv_obj_set_style_bg_color(l, theme::c(0xC4C4C4), 0);
  lv_obj_set_style_border_width(l, 0, 0);
  return l;
}

// Valeur réglable par − / + (répétition en maintenant le bouton).
struct Stepper {
  float* value = nullptr;
  float step = 1, min = 0, max = 100;
  int decimals = 0;
  const char* unit = "";
  const char* auto_text = nullptr;  // affiché quand *value == min (ex. « Auto »)
  lv_obj_t* label = nullptr;

  void refresh() {
    char buf[24];
    if (auto_text && *value <= min) {
      std::snprintf(buf, sizeof buf, "%s", auto_text);
    } else {
      std::snprintf(buf, sizeof buf, "%.*f %s", decimals, *value, unit);
    }
    lv_label_set_text(label, buf);
  }

  static void onMinus(lv_event_t* e) { static_cast<Stepper*>(lv_event_get_user_data(e))->change(-1); }
  static void onPlus(lv_event_t* e) { static_cast<Stepper*>(lv_event_get_user_data(e))->change(1); }
  void change(int dir) {
    const float scale = std::pow(10.0f, static_cast<float>(decimals));
    *value = std::round(std::clamp(*value + dir * step, min, max) * scale) / scale;
    refresh();
  }

  void create(lv_obj_t* parent, int32_t y, const char* title) {
    text(parent, title, theme::small(), theme::kInk, kPad, y + 2, 72);
    for (int i = 0; i < 2; ++i) {
      lv_obj_t* b = button(parent, i == 0 ? LV_SYMBOL_MINUS : LV_SYMBOL_PLUS,
                           i == 0 ? kPad + 72 : kPad + kInnerW - 36, y, 36, 36,
                           i == 0 ? onMinus : onPlus, this);
      lv_obj_add_event_cb(b, i == 0 ? onMinus : onPlus, LV_EVENT_LONG_PRESSED_REPEAT, this);
    }
    label = lv_label_create(parent);
    lv_obj_set_style_text_font(label, theme::body(), 0);
    lv_obj_set_style_text_color(label, theme::c(theme::kInk), 0);
    lv_obj_set_style_text_align(label, LV_TEXT_ALIGN_CENTER, 0);
    lv_label_set_long_mode(label, LV_LABEL_LONG_MODE_CLIP);
    lv_obj_set_pos(label, kPad + 108, y + 7);
    lv_obj_set_width(label, kInnerW - 144);
    refresh();
  }
};

const char* rssiBars(int8_t rssi) {
  if (rssi >= -55) return "||||";
  if (rssi >= -67) return "|||";
  if (rssi >= -78) return "||";
  return "|";
}

// ------------------------------------------------------------------ écran

class SettingsScreen : public Screen {
 public:
  explicit SettingsScreen(int tab) : tab_(std::clamp(tab, 0, kTabCount - 1)) {}

  void build(lv_obj_t* scr) override {
    lv_obj_t* bar = theme::plainBox(scr);
    lv_obj_set_pos(bar, 0, 0);
    lv_obj_set_size(bar, kPanelX, 480);
    lv_obj_set_style_bg_color(bar, theme::c(theme::kIconBar), 0);
    lv_obj_set_style_bg_opa(bar, LV_OPA_COVER, 0);
    for (int i = 0; i < 6; ++i) createIcon(scr, i);

    panel_ = theme::plainBox(scr);
    lv_obj_set_pos(panel_, kPanelX, 0);
    lv_obj_set_size(panel_, kPanelW, 480);
    lv_obj_set_style_bg_color(panel_, theme::c(theme::kPanel), 0);
    lv_obj_set_style_bg_opa(panel_, LV_OPA_COVER, 0);
    lv_obj_set_scrollable(panel_, true);
    lv_obj_set_scroll_dir(panel_, LV_DIR_VER);
    lv_obj_set_scrollbar_mode(panel_, LV_SCROLLBAR_MODE_AUTO);
    selectTab(tab_);
  }

  void update(const app::LiveData& d) override {
    switch (tab_) {
      case 0:
        break;
      case 1:
        refreshBluetooth(d);
        break;
      case 2:
        refreshNetwork(d);
        break;
      case 3:
        refreshCalibration(d);
        break;
      default:
        refreshUpdate(d);
        break;
    }
  }

 private:
  // ---------------------------------------------------------- barre d'icônes

  struct Icon {
    SettingsScreen* self;
    int index;
    lv_obj_t* img;
    lv_obj_t* glow;
  };

  void createIcon(lv_obj_t* scr, int i) {
    const IconDef& def = kIcons[i];
    Icon& ic = icons_[i];
    ic.self = this;
    ic.index = i;
    const tokens::Token& t = *def.tok;
    ic.glow = lv_image_create(scr);
    lv_image_set_src(ic.glow, def.glow);
    lv_obj_set_pos(ic.glow, t.x - PSD_ICON_GLOW_PAD, t.y - PSD_ICON_GLOW_PAD);
    lv_obj_set_style_image_recolor(ic.glow, theme::c(theme::kIconOn), 0);
    lv_obj_set_style_image_recolor_opa(ic.glow, LV_OPA_COVER, 0);
    lv_obj_set_style_image_opa(ic.glow, LV_OPA_60, 0);
    lv_obj_set_hidden(ic.glow, true);
    ic.img = lv_image_create(scr);
    lv_image_set_src(ic.img, def.img);
    lv_obj_set_pos(ic.img, t.x, t.y);
    lv_obj_set_style_image_recolor_opa(ic.img, LV_OPA_COVER, 0);
    lv_obj_set_style_image_recolor(ic.img, theme::c(i == 5 ? theme::kIconBack : theme::kIconOff), 0);
    // Zone tactile : toute la case de 80 px de large.
    lv_obj_t* hit = theme::plainBox(scr);
    const int32_t cy = t.y + t.h / 2;
    lv_obj_set_pos(hit, 0, std::max<int32_t>(0, cy - 40));
    lv_obj_set_size(hit, kPanelX, 80);
    lv_obj_set_clickable(hit, true);
    lv_obj_add_event_cb(hit, [](lv_event_t* e) {
      auto* icon = static_cast<Icon*>(lv_event_get_user_data(e));
      if (icon->index == 5) {
        show(ScreenId::Home);
      } else {
        icon->self->selectTab(icon->index);
      }
    }, LV_EVENT_CLICKED, &ic);
  }

  void selectTab(int tab) {
    tab_ = tab;
    for (int i = 0; i < kTabCount; ++i) {
      const bool on = i == tab;
      lv_obj_set_style_image_recolor(icons_[i].img, theme::c(on ? theme::kIconOn : theme::kIconOff), 0);
      lv_obj_set_hidden(icons_[i].glow, !on);
    }
    lv_obj_clean(panel_);
    lv_obj_scroll_to_y(panel_, 0, LV_ANIM_OFF);
    n_steppers_ = 0;
    dyn_ = {};
    const app::LiveData& d = data();
    switch (tab) {
      case 0:
        buildProfile(d);
        break;
      case 1:
        buildBluetooth(d);
        break;
      case 2:
        buildNetwork(d);
        break;
      case 3:
        buildCalibration(d);
        break;
      default:
        buildUpdate(d);
        break;
    }
    update(d);
  }

  int32_t title(const char* s) {
    text(panel_, s, theme::hemi(36), theme::kLabel, kPad, 10);
    return 62;
  }

  int32_t section(const char* s, int32_t y) {
    text(panel_, s, theme::hemi(24), theme::kLabel, kPad, y);
    return y + 32;
  }

  Stepper& stepper(float* v, float step, float min, float max, int decimals, const char* unit) {
    Stepper& s = steppers_[n_steppers_++];
    s = Stepper();
    s.value = v;
    s.step = step;
    s.min = min;
    s.max = max;
    s.decimals = decimals;
    s.unit = unit;
    return s;
  }

  // -------------------------------------------------------------- Profile

  void buildProfile(const app::LiveData& d) {
    const ic800::Profile& p = d.settings.profile;
    weight_ = p.weight_kg;
    height_ = p.height_cm;
    age_ = p.age;
    hr_max_ = p.hr_max;
    ftp_ = p.ftp_w;
    female_ = p.gender == ic800::Gender::Female;
    brightness_ = d.settings.brightness;
    sleep_min_ = d.settings.sleep_s / 60.0f;

    int32_t y = title("Profile");
    text(panel_, "Gender", theme::small(), theme::kInk, kPad, y + 10, 84);
    for (int i = 0; i < 2; ++i) {
      gender_btn_[i] = button(panel_, i == 0 ? "Male" : "Female", kPad + 84 + i * 68, y, 64, 36,
                              [](lv_event_t* e) {
                                auto* self = static_cast<SettingsScreen*>(lv_event_get_user_data(e));
                                self->female_ = lv_event_get_target_obj(e) == self->gender_btn_[1];
                                self->markGender();
                              }, this);
    }
    markGender();
    y += 46;
    stepper(&weight_, 1, 30, 200, 0, "kg").create(panel_, y, "Weight");
    y += 46;
    stepper(&height_, 1, 120, 220, 0, "cm").create(panel_, y, "Height");
    y += 46;
    stepper(&age_, 1, 10, 99, 0, "").create(panel_, y, "Age");
    y += 46;
    Stepper& hr = stepper(&hr_max_, 1, 0, 220, 0, "bpm");
    hr.auto_text = "Auto";
    hr.create(panel_, y, "Max HR");
    y += 46;
    stepper(&ftp_, 5, 50, 600, 0, "W").create(panel_, y, "FTP");
    y += 50;
    separator(panel_, y);
    y = section("Preferences", y + 8);
    stepper(&brightness_, 5, 5, 100, 0, "%").create(panel_, y, "Screen");
    y += 46;
    Stepper& sl = stepper(&sleep_min_, 1, 0, 60, 0, "min");
    sl.auto_text = "Never";
    sl.create(panel_, y, "Sleep");
    y += 54;
    button(panel_, "Save", kPad, y, kInnerW, 44, [](lv_event_t* e) {
      static_cast<SettingsScreen*>(lv_event_get_user_data(e))->saveProfile();
    }, this);
    y += 56;
    saved_ = text(panel_, "", theme::small(), theme::kInRange, kPad, y);
  }

  void markGender() {
    for (int i = 0; i < 2; ++i) {
      const bool on = (i == 1) == female_;
      lv_obj_set_style_bg_color(gender_btn_[i], theme::c(on ? theme::kLabel : theme::kIconBar), 0);
    }
  }

  void saveProfile() {
    app::UiCommand c;
    c.type = app::Cmd::SetProfile;
    c.profile = data().settings.profile;
    c.profile.gender = female_ ? ic800::Gender::Female : ic800::Gender::Male;
    c.profile.weight_kg = weight_;
    c.profile.height_cm = height_;
    c.profile.age = static_cast<uint8_t>(age_);
    c.profile.hr_max = static_cast<uint8_t>(hr_max_);
    c.profile.ftp_w = static_cast<uint16_t>(ftp_);
    send(c);
    app::UiCommand disp;
    disp.type = app::Cmd::SetDisplay;
    disp.i = static_cast<int32_t>(brightness_);
    disp.j = static_cast<int32_t>(sleep_min_ * 60);
    send(disp);
    lv_label_set_text(saved_, LV_SYMBOL_OK " Saved");
  }

  // ------------------------------------------------------------ Bluetooth

  void buildBluetooth(const app::LiveData& d) {
    int32_t y = title("Bluetooth");
    y = section("Heart rate", y);
    dyn_.hr_status = text(panel_, "", theme::small(), theme::kInk, kPad, y);
    y += 44;
    button(panel_, LV_SYMBOL_REFRESH " Scan", kPad, y, 104, 36,
           [](lv_event_t*) { send(app::Cmd::HrScan); }, nullptr);
    dyn_.hr_forget = button(panel_, LV_SYMBOL_TRASH " Forget", kPad + 112, y, 104, 36,
                            [](lv_event_t*) { send(app::Cmd::HrForget); }, nullptr);
    y += 44;
    dyn_.hr_list = theme::plainBox(panel_);
    lv_obj_set_pos(dyn_.hr_list, 0, y);
    lv_obj_set_size(dyn_.hr_list, kPanelW, LV_SIZE_CONTENT);
    dyn_.hr_list_y = y;
    y += 4 * 40;  // place réservée à la liste
    separator(panel_, y);
    y = section("External devices", y + 8);
    char buf[48];
    std::snprintf(buf, sizeof buf, "Name: %s", d.ble.adv_name);
    lv_obj_t* name = text(panel_, buf, theme::small(), theme::kInk, kPad, y, kInnerW - 60);
    (void)name;
    button(panel_, "Edit", kPad + kInnerW - 52, y - 6, 52, 30,
           [](lv_event_t*) { show(ScreenId::WifiPassword, -1); }, nullptr);
    y += 32;
    dyn_.centrals = text(panel_, "", theme::small(), theme::kInk, kPad, y);
    y += 44;
    button(panel_, "Disconnect all", kPad, y, kInnerW, 34,
           [](lv_event_t*) { send(app::Cmd::BleDisconnect); }, nullptr);
    y += 46;
    text(panel_, "Services", theme::small(), theme::kDim, kPad, y);
    y += 22;
    ble_opts_ = 0;
    if (d.ble.svc_ftms) ble_opts_ |= app::ble_option::kFtms;
    if (d.ble.svc_cps) ble_opts_ |= app::ble_option::kCps;
    if (d.ble.svc_csc) ble_opts_ |= app::ble_option::kCsc;
    if (d.ble.send_cadence) ble_opts_ |= app::ble_option::kCadence;
    if (d.ble.send_power) ble_opts_ |= app::ble_option::kPower;
    if (d.ble.send_resistance) ble_opts_ |= app::ble_option::kResistance;
    static const struct {
      const char* name;
      int32_t bit;
    } kOpts[] = {
        {"FTMS (Zwift, Rouvy...)", app::ble_option::kFtms},
        {"Cycling Power (watches)", app::ble_option::kCps},
        {"Cadence sensor (CSC)", app::ble_option::kCsc},
        {"Send cadence", app::ble_option::kCadence},
        {"Send power", app::ble_option::kPower},
        {"Send resistance level", app::ble_option::kResistance},
    };
    for (size_t i = 0; i < sizeof kOpts / sizeof kOpts[0]; ++i) {
      if (i == 3) {
        text(panel_, "Data sent", theme::small(), theme::kDim, kPad, y + 4);
        y += 26;
      }
      opt_bits_[i] = kOpts[i].bit;
      opt_ctx_[i] = {this, kOpts[i].bit};
      toggle(panel_, kOpts[i].name, y, ble_opts_ & kOpts[i].bit, [](lv_event_t* e) {
        auto* ctx = static_cast<OptCtx*>(lv_event_get_user_data(e));
        const bool on = lv_obj_has_state(lv_event_get_target_obj(e), LV_STATE_CHECKED);
        ctx->self->ble_opts_ = on ? (ctx->self->ble_opts_ | ctx->bit) : (ctx->self->ble_opts_ & ~ctx->bit);
        send(app::Cmd::BleSetOptions, ctx->self->ble_opts_);
      }, &opt_ctx_[i]);
      y += 36;
    }
  }

  void refreshBluetooth(const app::LiveData& d) {
    if (dyn_.hr_status == nullptr) return;
    char buf[96];
    if (d.ble.hr_name[0]) {
      if (d.ble.hr_connected) {
        std::snprintf(buf, sizeof buf, "%s\n%u bpm  -  battery %u %%", d.ble.hr_name,
                      static_cast<unsigned>(d.sensors.hr_bpm), static_cast<unsigned>(d.ble.hr_battery));
      } else {
        std::snprintf(buf, sizeof buf, "%s\nsearching...", d.ble.hr_name);
      }
    } else {
      std::snprintf(buf, sizeof buf, "No sensor paired.\nScan, then tap one.");
    }
    lv_label_set_text(dyn_.hr_status, buf);
    if (d.ble.hr_name[0]) {
      lv_obj_remove_state(dyn_.hr_forget, LV_STATE_DISABLED);
    } else {
      lv_obj_add_state(dyn_.hr_forget, LV_STATE_DISABLED);
    }
    // Liste des capteurs trouvés, reconstruite si elle change.
    const uint32_t sig = d.ble.n_hr_found * 131u + (d.ble.hr_scanning ? 7u : 0u);
    if (sig != dyn_.hr_sig) {
      dyn_.hr_sig = sig;
      lv_obj_clean(dyn_.hr_list);
      int32_t y = 0;
      if (d.ble.hr_scanning) {
        text(dyn_.hr_list, "Scanning...", theme::small(), theme::kDim, kPad, y);
      }
      for (uint8_t i = 0; i < d.ble.n_hr_found && i < app::BleData::kMaxFound; ++i) {
        const app::BleDevice& dev = d.ble.hr_found[i];
        char line[48];
        std::snprintf(line, sizeof line, "%s  %s", dev.name, rssiBars(dev.rssi));
        lv_obj_t* b = button(dyn_.hr_list, line, kPad, y, kInnerW, 34, [](lv_event_t* e) {
          app::UiCommand c;
          c.type = app::Cmd::HrPair;
          std::snprintf(c.s1, sizeof c.s1, "%s", static_cast<const char*>(lv_event_get_user_data(e)));
          send(c);
        }, const_cast<char*>(dev.addr));
        lv_obj_set_style_bg_color(b, theme::c(0x3A3A3A), 0);
        y += 40;
      }
    }
    if (d.ble.n_centrals == 0) {
      std::snprintf(buf, sizeof buf, "No app or watch connected.\nVisible as \"%s\".", d.ble.adv_name);
    } else {
      size_t n = static_cast<size_t>(std::snprintf(buf, sizeof buf, "Connected:"));
      for (uint8_t i = 0; i < d.ble.n_centrals && n < sizeof buf; ++i) {
        n += static_cast<size_t>(std::snprintf(buf + n, sizeof buf - n, "\n%s",
                                               d.ble.centrals[i].name[0] ? d.ble.centrals[i].name
                                                                         : d.ble.centrals[i].addr));
      }
    }
    lv_label_set_text(dyn_.centrals, buf);
  }

  // -------------------------------------------------------------- Network

  void buildNetwork(const app::LiveData& d) {
    int32_t y = title("Network");
    toggle(panel_, "Wi-Fi", y, d.wifi.enabled, [](lv_event_t* e) {
      const bool on = lv_obj_has_state(lv_event_get_target_obj(e), LV_STATE_CHECKED);
      send(app::Cmd::WifiEnable, on ? 1 : 0);
    }, nullptr);
    y += 40;
    dyn_.wifi_status = text(panel_, "", theme::small(), theme::kInk, kPad, y);
    y += 58;
    button(panel_, LV_SYMBOL_REFRESH " Scan", kPad, y, 104, 36,
           [](lv_event_t*) { send(app::Cmd::WifiScan); }, nullptr);
    dyn_.wifi_forget = button(panel_, LV_SYMBOL_TRASH " Forget", kPad + 112, y, 104, 36,
                              [](lv_event_t*) { send(app::Cmd::WifiForget); }, nullptr);
    y += 46;
    dyn_.wifi_list = theme::plainBox(panel_);
    lv_obj_set_pos(dyn_.wifi_list, 0, y);
    lv_obj_set_size(dyn_.wifi_list, kPanelW, LV_SIZE_CONTENT);
  }

  void refreshNetwork(const app::LiveData& d) {
    if (dyn_.wifi_status == nullptr) return;
    char buf[96];
    switch (d.wifi.state) {
      case app::WifiState::Off:
        std::snprintf(buf, sizeof buf, "Wi-Fi is off.");
        break;
      case app::WifiState::Connecting:
        std::snprintf(buf, sizeof buf, "Connecting to %s...", d.wifi.ssid);
        break;
      case app::WifiState::Connected:
        std::snprintf(buf, sizeof buf, "Connected to %s\nIP %s   signal %s", d.wifi.ssid, d.wifi.ip,
                      rssiBars(d.wifi.rssi));
        break;
      case app::WifiState::Failed:
        std::snprintf(buf, sizeof buf, "Connection to %s failed.\nCheck the password.", d.wifi.ssid);
        break;
      default:
        std::snprintf(buf, sizeof buf, d.wifi.ssid[0] ? "Not connected (%s)." : "Not connected.",
                      d.wifi.ssid);
        break;
    }
    lv_label_set_text(dyn_.wifi_status, buf);
    if (d.wifi.ssid[0]) {
      lv_obj_remove_state(dyn_.wifi_forget, LV_STATE_DISABLED);
    } else {
      lv_obj_add_state(dyn_.wifi_forget, LV_STATE_DISABLED);
    }
    const uint32_t sig = d.wifi.n_found * 131u + (d.wifi.scanning ? 7u : 0u) + (d.wifi.enabled ? 3u : 0u);
    if (sig != dyn_.wifi_sig) {
      dyn_.wifi_sig = sig;
      lv_obj_clean(dyn_.wifi_list);
      int32_t y = 0;
      if (d.wifi.scanning) text(dyn_.wifi_list, "Scanning...", theme::small(), theme::kDim, kPad, y);
      for (uint8_t i = 0; i < d.wifi.n_found && i < app::WifiData::kMaxFound; ++i) {
        const app::WifiNetwork& n = d.wifi.found[i];
        char line[64];
        std::snprintf(line, sizeof line, "%s %s  %s", n.secure ? LV_SYMBOL_EYE_CLOSE : " ", n.ssid,
                      rssiBars(n.rssi));
        lv_obj_t* b = button(dyn_.wifi_list, line, kPad, y, kInnerW, 34, [](lv_event_t* e) {
          const int idx = static_cast<int>(reinterpret_cast<intptr_t>(lv_event_get_user_data(e)));
          const app::WifiNetwork& net = data().wifi.found[idx];
          if (net.secure) {
            show(ScreenId::WifiPassword, idx);
          } else {
            app::UiCommand c;
            c.type = app::Cmd::WifiConnect;
            std::snprintf(c.s1, sizeof c.s1, "%s", net.ssid);
            send(c);
          }
        }, reinterpret_cast<void*>(static_cast<intptr_t>(i)));
        lv_obj_set_style_bg_color(b, theme::c(0x3A3A3A), 0);
        y += 40;
      }
    }
  }

  // ---------------------------------------------------------- Calibration

  void buildCalibration(const app::LiveData& d) {
    int32_t y = title("Calibration");
    y = section("Resistance", y);
    dyn_.resistance = text(panel_, "", theme::small(), theme::kInk, kPad, y);
    y += 42;
    button(panel_, "Calibrate resistance", kPad, y, kInnerW, 40,
           [](lv_event_t*) { show(ScreenId::IntensityCalibration); }, nullptr);
    y += 52;
    separator(panel_, y);
    y = section("Power", y + 8);
    text(panel_, d.settings.power_calibrated
                     ? "Calibrated power table."
                     : LV_SYMBOL_WARNING " Provisional power table.\nCoast-down and reference "
                       "wizards come with the power calibration phase.",
         theme::small(), d.settings.power_calibrated ? theme::kInk : theme::kAbove, kPad, y);
    y += 64;
    separator(panel_, y);
    y = section("Bike", y + 8);
    pulses_ = d.settings.pulses_per_rev;
    power_pct_ = d.settings.power_scale * 100.0f;
    stepper(&pulses_, 0.1f, 0.5f, 20.0f, 1, "").create(panel_, y, "Pulses/rev");
    y += 46;
    stepper(&power_pct_, 1, 50, 150, 0, "%").create(panel_, y, "Power factor");
    y += 50;
    button(panel_, "Save", kPad, y, kInnerW, 40, [](lv_event_t* e) {
      auto* self = static_cast<SettingsScreen*>(lv_event_get_user_data(e));
      app::UiCommand c;
      c.type = app::Cmd::SetBike;
      c.f1 = self->pulses_;
      c.f2 = self->power_pct_ / 100.0f;
      send(c);
      lv_label_set_text(self->saved_, LV_SYMBOL_OK " Saved");
    }, this);
    y += 46;
    saved_ = text(panel_, "", theme::small(), theme::kInRange, kPad, y);
    y += 22;
    separator(panel_, y);
    y = section("Sensors", y + 8);
    dyn_.diag = text(panel_, "", theme::small(), theme::kInk, kPad, y);
  }

  void refreshCalibration(const app::LiveData& d) {
    if (dyn_.resistance == nullptr) return;
    char buf[160];
    if (d.settings.intensity_cal.valid()) {
      std::snprintf(buf, sizeof buf, "Now %d %%  (raw %.0f)\nLoose %.0f / tight %.0f",
                    d.sensors.intensity_shown, d.sensors.raw_angle, d.settings.intensity_cal.raw_loose,
                    d.settings.intensity_cal.raw_tight);
    } else {
      std::snprintf(buf, sizeof buf, "Not calibrated (raw %.0f).", d.sensors.raw_angle);
    }
    lv_label_set_text(dyn_.resistance, buf);
    std::snprintf(buf, sizeof buf,
                  "Angle sensor: %s\nRaw angle: %.1f\nReed: %.2f Hz, %u pulses\nCadence: %.0f rpm\nI2C errors: %u",
                  d.sensors.sensor_ok ? "OK" : "not detected", d.sensors.raw_angle, d.sensors.pulse_hz,
                  static_cast<unsigned>(d.sensors.pulses), d.sensors.cadence_rpm,
                  static_cast<unsigned>(d.sensors.i2c_errors));
    lv_label_set_text(dyn_.diag, buf);
  }

  // --------------------------------------------------------------- Update

  void buildUpdate(const app::LiveData& d) {
    int32_t y = title("Update");
    char buf[96];
    std::snprintf(buf, sizeof buf, "Installed: %s\nBuilt: %s", d.ota.current, d.ota.build_date);
    text(panel_, buf, theme::small(), theme::kInk, kPad, y);
    y += 44;
    dyn_.ota_state = text(panel_, "", theme::small(), theme::kInk, kPad, y);
    y += 44;
    dyn_.ota_bar = lv_bar_create(panel_);
    lv_obj_set_pos(dyn_.ota_bar, kPad, y);
    lv_obj_set_size(dyn_.ota_bar, kInnerW, 10);
    lv_obj_set_style_bg_color(dyn_.ota_bar, theme::c(0xC4C4C4), LV_PART_MAIN);
    lv_obj_set_style_bg_color(dyn_.ota_bar, theme::c(theme::kLabel), LV_PART_INDICATOR);
    y += 20;
    dyn_.ota_check = button(panel_, LV_SYMBOL_REFRESH " Check for updates", kPad, y, kInnerW, 40,
                            [](lv_event_t*) { send(app::Cmd::OtaCheck); }, nullptr);
    y += 48;
    dyn_.ota_install = button(panel_, LV_SYMBOL_DOWNLOAD " Install", kPad, y, kInnerW, 40,
                              [](lv_event_t*) { send(app::Cmd::OtaInstall); }, nullptr);
    y += 50;
    toggle(panel_, "Check at startup", y, d.ota.auto_check, [](lv_event_t* e) {
      send(app::Cmd::OtaSetAutoCheck, lv_obj_has_state(lv_event_get_target_obj(e), LV_STATE_CHECKED) ? 1 : 0);
    }, nullptr);
    y += 40;
    dyn_.ota_notes = text(panel_, "", theme::small(), theme::kDim, kPad, y);
    y += 92;
    separator(panel_, y);
    y = section("System", y + 8);
    dyn_.system = text(panel_, "", theme::small(), theme::kInk, kPad, y);
  }

  void refreshUpdate(const app::LiveData& d) {
    if (dyn_.ota_state == nullptr) return;
    const app::OtaData& o = d.ota;
    const bool wifi = d.wifi.state == app::WifiState::Connected;
    const bool in_session = d.session.state == ic800::SessionState::Running ||
                            d.session.state == ic800::SessionState::Paused;
    char buf[96];
    switch (o.state) {
      case app::OtaState::Checking:
        std::snprintf(buf, sizeof buf, "Checking...");
        break;
      case app::OtaState::UpToDate:
        std::snprintf(buf, sizeof buf, LV_SYMBOL_OK " Up to date.");
        break;
      case app::OtaState::Available:
        std::snprintf(buf, sizeof buf, "New version available: %s", o.latest);
        break;
      case app::OtaState::Downloading:
        std::snprintf(buf, sizeof buf, "Downloading %s: %u %%", o.latest, static_cast<unsigned>(o.progress));
        break;
      case app::OtaState::Verifying:
        std::snprintf(buf, sizeof buf, "Verifying...");
        break;
      case app::OtaState::Rebooting:
        std::snprintf(buf, sizeof buf, "Restarting...");
        break;
      case app::OtaState::Error:
        std::snprintf(buf, sizeof buf, LV_SYMBOL_WARNING " %s", o.error[0] ? o.error : "Update failed.");
        break;
      default:
        std::snprintf(buf, sizeof buf, wifi ? "Tap Check for updates." : "Connect to Wi-Fi to check for updates.");
        break;
    }
    lv_label_set_text(dyn_.ota_state, buf);
    lv_bar_set_value(dyn_.ota_bar, o.progress, LV_ANIM_OFF);
    lv_obj_set_hidden(dyn_.ota_bar, o.state != app::OtaState::Downloading && o.state != app::OtaState::Verifying);
    const bool busy = o.state == app::OtaState::Checking || o.state == app::OtaState::Downloading ||
                      o.state == app::OtaState::Verifying || o.state == app::OtaState::Rebooting;
    setEnabled(dyn_.ota_check, wifi && !busy);
    setEnabled(dyn_.ota_install, wifi && !busy && !in_session && o.state == app::OtaState::Available);
    lv_label_set_text(dyn_.ota_notes, o.state == app::OtaState::Available ? o.notes : "");
    std::snprintf(buf, sizeof buf, "Free RAM: %u kB\nFree PSRAM: %u kB\nUptime: %u min\nPartition: %s",
                  static_cast<unsigned>(o.free_heap / 1024), static_cast<unsigned>(o.free_psram / 1024),
                  static_cast<unsigned>(o.uptime_s / 60), o.partition);
    lv_label_set_text(dyn_.system, buf);
  }

  static void setEnabled(lv_obj_t* o, bool on) {
    if (on) {
      lv_obj_remove_state(o, LV_STATE_DISABLED);
    } else {
      lv_obj_add_state(o, LV_STATE_DISABLED);
    }
  }

  // ---------------------------------------------------------------- état

  struct OptCtx {
    SettingsScreen* self;
    int32_t bit;
  };

  struct Dynamic {
    lv_obj_t* hr_status = nullptr;
    lv_obj_t* hr_forget = nullptr;
    lv_obj_t* hr_list = nullptr;
    int32_t hr_list_y = 0;
    uint32_t hr_sig = UINT32_MAX;
    lv_obj_t* centrals = nullptr;
    lv_obj_t* wifi_status = nullptr;
    lv_obj_t* wifi_forget = nullptr;
    lv_obj_t* wifi_list = nullptr;
    uint32_t wifi_sig = UINT32_MAX;
    lv_obj_t* resistance = nullptr;
    lv_obj_t* diag = nullptr;
    lv_obj_t* ota_state = nullptr;
    lv_obj_t* ota_bar = nullptr;
    lv_obj_t* ota_check = nullptr;
    lv_obj_t* ota_install = nullptr;
    lv_obj_t* ota_notes = nullptr;
    lv_obj_t* system = nullptr;
  };

  int tab_;
  lv_obj_t* panel_ = nullptr;
  Icon icons_[6] = {};
  Dynamic dyn_;
  Stepper steppers_[10];
  int n_steppers_ = 0;
  lv_obj_t* gender_btn_[2] = {};
  lv_obj_t* saved_ = nullptr;
  bool female_ = false;
  float weight_ = 75, height_ = 175, age_ = 40, hr_max_ = 0, ftp_ = 200;
  float brightness_ = 80, sleep_min_ = 5;
  float pulses_ = 4, power_pct_ = 100;
  int32_t ble_opts_ = 0;
  int32_t opt_bits_[6] = {};
  OptCtx opt_ctx_[6] = {};
};

// ------------------------------------------- calibration de la résistance

class IntensityCalibrationScreen : public Screen {
 public:
  void build(lv_obj_t* scr) override {
    send(app::Cmd::CalCancel);  // repart de zéro
    label(scr, "Resistance", theme::hemi(36), theme::kLabel, 16, 12);
    label(scr, "calibration", theme::hemi(24), theme::kDim, 16, 56);
    step_ = label(scr, "", theme::hemi(24), theme::kValue, 16, 104, 288);
    help_ = label(scr, "", theme::small(), theme::kDim, 16, 142, 288);
    raw_ = label(scr, "", theme::digit(55), theme::kValue, 0, 214, 320, LV_TEXT_ALIGN_CENTER);
    label(scr, "raw sensor value", theme::small(), theme::kDim, 0, 276, 320, LV_TEXT_ALIGN_CENTER);
    result_ = label(scr, "", theme::small(), theme::kValue, 16, 310, 288);
    action_ = bigButton(scr, "Confirm", theme::hemi(36), 16, 350, 288, 56, [](lv_event_t* e) {
      static_cast<IntensityCalibrationScreen*>(lv_event_get_user_data(e))->confirm();
    }, this, theme::kStop, theme::kValue);
    bigButton(scr, "Cancel", theme::hemi(24), 16, 418, 288, 48, [](lv_event_t*) {
      send(app::Cmd::CalCancel);
      show(ScreenId::Settings, 3);
    }, nullptr);
  }

  void update(const app::LiveData& d) override {
    char buf[96];
    std::snprintf(buf, sizeof buf, "%.0f", d.sensors.raw_angle);
    lv_label_set_text(raw_, buf);
    const app::CalibrationData& c = d.calibration;
    lv_obj_t* action_label = lv_obj_get_child(action_, 0);
    if (!c.loose_captured) {
      lv_label_set_text(step_, "1 / 2   Fully loose");
      lv_label_set_text(help_, "Turn the resistance knob fully loose (anticlockwise), then tap Confirm.");
      lv_label_set_text(result_, "");
      lv_label_set_text(action_label, "Confirm");
    } else if (!c.tight_captured) {
      lv_label_set_text(step_, "2 / 2   Fully tight");
      lv_label_set_text(help_, "Turn the knob fully tight (clockwise) without pressing it down, then tap Confirm.");
      std::snprintf(buf, sizeof buf, "Loose: %.0f", c.raw_loose);
      lv_label_set_text(result_, buf);
      lv_label_set_text(action_label, "Confirm");
    } else {
      lv_label_set_text(step_, c.span_ok ? "Done" : "Range too small");
      lv_label_set_text(help_, c.span_ok ? "Tap Save to use this calibration."
                                         : "The two positions are too close. Try again.");
      std::snprintf(buf, sizeof buf, "Loose: %.0f   Tight: %.0f", c.raw_loose, c.raw_tight);
      lv_label_set_text(result_, buf);
      lv_label_set_text(action_label, c.span_ok ? "Save" : "Retry");
    }
    calib_ = c;
  }

 private:
  void confirm() {
    if (!calib_.loose_captured) {
      send(app::Cmd::CalCaptureLoose);
    } else if (!calib_.tight_captured) {
      send(app::Cmd::CalCaptureTight);
    } else if (calib_.span_ok) {
      send(app::Cmd::CalSave);
      show(ScreenId::Settings, 3);
    } else {
      send(app::Cmd::CalCancel);
    }
  }

  lv_obj_t* step_ = nullptr;
  lv_obj_t* help_ = nullptr;
  lv_obj_t* raw_ = nullptr;
  lv_obj_t* result_ = nullptr;
  lv_obj_t* action_ = nullptr;
  app::CalibrationData calib_;
};

// ---------------------------------------- saisie au clavier (Wi-Fi, nom BLE)

// Clavier en 5 rangées de 10 touches (au lieu de 4 rangées de 12) : touches
// plus larges et plus hautes, chiffres toujours sur la première rangée.
// Les touches de mode portent les textes reconnus par LVGL : « ABC », « abc »
// et « 1# » (symboles).
// (textes par défaut de lv_keyboard.c, dont les macros sont privées)
#define KB_MODE_LOWER "abc"
#define KB_MODE_UPPER "ABC"
#define KB_MODE_SPEC "1#"

const char* const kKbLower[] = {
    "1", "2", "3", "4", "5", "6", "7", "8", "9", "0", "\n",
    "q", "w", "e", "r", "t", "y", "u", "i", "o", "p", "\n",
    "a", "s", "d", "f", "g", "h", "j", "k", "l", LV_SYMBOL_BACKSPACE, "\n",
    KB_MODE_UPPER, "z", "x", "c", "v", "b", "n", "m", ".", "-", "\n",
    KB_MODE_SPEC, LV_SYMBOL_KEYBOARD, LV_SYMBOL_LEFT, " ", LV_SYMBOL_RIGHT, LV_SYMBOL_OK, ""};

const char* const kKbUpper[] = {
    "1", "2", "3", "4", "5", "6", "7", "8", "9", "0", "\n",
    "Q", "W", "E", "R", "T", "Y", "U", "I", "O", "P", "\n",
    "A", "S", "D", "F", "G", "H", "J", "K", "L", LV_SYMBOL_BACKSPACE, "\n",
    KB_MODE_LOWER, "Z", "X", "C", "V", "B", "N", "M", ".", "-", "\n",
    KB_MODE_SPEC, LV_SYMBOL_KEYBOARD, LV_SYMBOL_LEFT, " ", LV_SYMBOL_RIGHT, LV_SYMBOL_OK, ""};

// Les 32 symboles ASCII imprimables, plus l'espace.
const char* const kKbSymbols[] = {
    "1", "2", "3", "4", "5", "6", "7", "8", "9", "0", "\n",
    "!", "@", "#", "$", "%", "^", "&", "*", "(", ")", "\n",
    "-", "_", "=", "+", "[", "]", "{", "}", "\\", LV_SYMBOL_BACKSPACE, "\n",
    ";", ":", "'", "\"", ",", ".", "/", "?", "<", ">", "\n",
    KB_MODE_LOWER, "`", "|", "~", " ", LV_SYMBOL_OK, ""};

// lv_buttonmatrix_ctrl_t est une énumération : largeur relative et options
// combinées en uint32_t puis converties.
constexpr lv_buttonmatrix_ctrl_t kb(uint32_t v) { return static_cast<lv_buttonmatrix_ctrl_t>(v); }
constexpr uint32_t kFnFlags =
    LV_BUTTONMATRIX_CTRL_NO_REPEAT | LV_BUTTONMATRIX_CTRL_CLICK_TRIG | LV_BUTTONMATRIX_CTRL_CHECKED;
constexpr lv_buttonmatrix_ctrl_t kKey = kb(LV_BUTTONMATRIX_CTRL_POPOVER | 2);  // caractère (bulle agrandie)
constexpr lv_buttonmatrix_ctrl_t kFn = kb(kFnFlags | 2);                       // touche de fonction
constexpr lv_buttonmatrix_ctrl_t kRep = kb(LV_BUTTONMATRIX_CTRL_CHECKED | 2);  // effacer, flèches (répétition)
constexpr lv_buttonmatrix_ctrl_t kWideFn = kb(kFnFlags | 3);                   // mode, OK
constexpr lv_buttonmatrix_ctrl_t kSpace = kb(6);

#define KB_ROW10 kKey, kKey, kKey, kKey, kKey, kKey, kKey, kKey, kKey, kKey

const lv_buttonmatrix_ctrl_t kKbLetterCtrl[] = {
    KB_ROW10,
    KB_ROW10,
    kKey, kKey, kKey, kKey, kKey, kKey, kKey, kKey, kKey, kRep,
    kWideFn, kKey, kKey, kKey, kKey, kKey, kKey, kKey, kKey, kKey,
    kWideFn, kFn, kRep, kSpace, kRep, kWideFn};

const lv_buttonmatrix_ctrl_t kKbSymbolCtrl[] = {
    KB_ROW10,
    KB_ROW10,
    kKey, kKey, kKey, kKey, kKey, kKey, kKey, kKey, kKey, kRep,
    KB_ROW10,
    kWideFn, kKey, kKey, kKey, kSpace, kWideFn};

#undef KB_ROW10

class TextEntryScreen : public Screen {
 public:
  // index >= 0 : mot de passe du réseau Wi-Fi n° index ; -1 : nom Bluetooth.
  explicit TextEntryScreen(int index) : index_(index) {}

  void build(lv_obj_t* scr) override {
    const app::LiveData& d = data();
    const bool wifi = index_ >= 0 && index_ < static_cast<int>(app::WifiData::kMaxFound);
    if (wifi) std::snprintf(ssid_, sizeof ssid_, "%s", d.wifi.found[index_].ssid);
    label(scr, wifi ? "Wi-Fi password" : "Bluetooth name", theme::hemi(24), theme::kLabel, 12, 10);
    label(scr, wifi ? ssid_ : "Name shown to apps and watches", theme::small(), theme::kDim, 12, 42, 296);
    ta_ = lv_textarea_create(scr);
    lv_obj_set_pos(ta_, 12, 66);
    lv_obj_set_size(ta_, 296, 48);
    lv_textarea_set_one_line(ta_, true);
    lv_textarea_set_max_length(ta_, wifi ? 63 : 23);
    lv_obj_set_style_text_font(ta_, theme::body(), 0);
    if (wifi) {
      lv_textarea_set_password_mode(ta_, true);
    } else {
      lv_textarea_set_text(ta_, d.ble.adv_name);
    }
    if (wifi) {
      // Œil en haut à droite, sur la ligne du titre : le clavier prend la place.
      lv_obj_t* eye = lv_button_create(scr);
      lv_obj_set_pos(eye, 248, 6);
      lv_obj_set_size(eye, 60, 52);
      lv_obj_set_style_bg_color(eye, theme::c(theme::kButton), 0);
      lv_obj_t* l = lv_label_create(eye);
      lv_label_set_text(l, LV_SYMBOL_EYE_OPEN);
      lv_obj_center(l);
      lv_obj_add_event_cb(eye, [](lv_event_t* e) {
        lv_obj_t* ta = static_cast<lv_obj_t*>(lv_event_get_user_data(e));
        lv_textarea_set_password_mode(ta, !lv_textarea_get_password_mode(ta));
      }, LV_EVENT_CLICKED, ta_);
    }
    lv_obj_t* kb = lv_keyboard_create(scr);
    lv_keyboard_set_map(kb, LV_KEYBOARD_MODE_TEXT_LOWER, kKbLower, kKbLetterCtrl);
    lv_keyboard_set_map(kb, LV_KEYBOARD_MODE_TEXT_UPPER, kKbUpper, kKbLetterCtrl);
    lv_keyboard_set_map(kb, LV_KEYBOARD_MODE_SPECIAL, kKbSymbols, kKbSymbolCtrl);
    lv_keyboard_set_mode(kb, LV_KEYBOARD_MODE_TEXT_LOWER);
    lv_keyboard_set_popovers(kb, true);
    // Espacement réduit entre les touches : la largeur va aux touches.
    lv_obj_set_style_pad_all(kb, 3, 0);
    lv_obj_set_style_pad_row(kb, 4, 0);
    lv_obj_set_style_pad_column(kb, 3, 0);
    lv_obj_set_size(kb, 320, 480 - 122);
    lv_obj_align(kb, LV_ALIGN_BOTTOM_MID, 0, 0);
    lv_keyboard_set_textarea(kb, ta_);
    lv_obj_add_event_cb(kb, [](lv_event_t* e) {
      auto* self = static_cast<TextEntryScreen*>(lv_event_get_user_data(e));
      if (lv_event_get_code(e) == LV_EVENT_READY) {
        self->submit();
      } else if (lv_event_get_code(e) == LV_EVENT_CANCEL) {
        show(ScreenId::Settings, self->index_ >= 0 ? 2 : 1);
      }
    }, LV_EVENT_ALL, this);
  }

 private:
  void submit() {
    app::UiCommand c;
    if (index_ >= 0) {
      c.type = app::Cmd::WifiConnect;
      std::snprintf(c.s1, sizeof c.s1, "%s", ssid_);
      std::snprintf(c.s2, sizeof c.s2, "%s", lv_textarea_get_text(ta_));
    } else {
      c.type = app::Cmd::BleSetName;
      std::snprintf(c.s1, sizeof c.s1, "%s", lv_textarea_get_text(ta_));
    }
    send(c);
    show(ScreenId::Settings, index_ >= 0 ? 2 : 1);
  }

  int index_;
  char ssid_[33] = {};
  lv_obj_t* ta_ = nullptr;
};

}  // namespace

std::unique_ptr<Screen> makeSettings(int tab) { return std::make_unique<SettingsScreen>(tab); }
std::unique_ptr<Screen> makeIntensityCalibration() {
  return std::make_unique<IntensityCalibrationScreen>();
}
std::unique_ptr<Screen> makeWifiPassword(int index) {
  return std::make_unique<TextEntryScreen>(index);
}

}  // namespace ui
