#include "ui/ui.h"

#include <cstring>

#include "ui/theme.h"

namespace ui {

namespace {

app::Backend* g_backend = nullptr;
app::LiveData g_data;
app::Histories g_hist;
Screen* g_screen = nullptr;  // possédé par son écran LVGL (voir load())
ScreenId g_current = ScreenId::Splash;
bool g_pending = false;
ScreenId g_next = ScreenId::Splash;
int g_next_arg = 0;
uint32_t g_last_update = 0;
uint32_t g_last_hist = 0;

std::unique_ptr<Screen> make(ScreenId id, int arg) {
  switch (id) {
    case ScreenId::Splash:
      return makeSplash();
    case ScreenId::Home:
      return makeHome();
    case ScreenId::RpmReady:
      return makeRpmReady();
    case ScreenId::Session:
      return g_data.session.kind == ic800::SessionKind::Training ? makeTrainingRun()
                                                                 : makeRpmSession();
    case ScreenId::TrainingList:
      return makeTrainingList();
    case ScreenId::TrainingDetail:
      return makeTrainingDetail(arg);
    case ScreenId::Summary:
      return makeSummary();
    case ScreenId::Settings:
      return makeSettings(arg);
    case ScreenId::IntensityCalibration:
      return makeIntensityCalibration();
    case ScreenId::WifiPassword:
      return makeWifiPassword(arg);
  }
  return makeHome();
}

void load(ScreenId id, int arg, bool animate) {
  if (g_backend) g_backend->snapshot(&g_data);  // état à jour (commande envoyée juste avant)
  std::unique_ptr<Screen> next = make(id, arg);
  lv_obj_t* scr = lv_obj_create(nullptr);
  theme::screenStyle(scr);
  next->build(scr);
  next->update(g_data);
  if (next->wantsHistories() && g_backend) {
    g_backend->histories(&g_hist);
    next->onHistories(g_hist);
  }
  // L'objet C++ vit aussi longtemps que son écran LVGL : l'ancien écran reste
  // affiché pendant le fondu, avec ses événements et ses minuteries. Il est
  // détruit après la suppression de l'arbre LVGL (appel différé), une fois
  // que les enfants ont reçu leur LV_EVENT_DELETE.
  Screen* raw = next.release();
  lv_obj_add_event_cb(
      scr,
      [](lv_event_t* e) {
        lv_async_call([](void* p) { delete static_cast<Screen*>(p); }, lv_event_get_user_data(e));
      },
      LV_EVENT_DELETE, raw);
  g_screen = raw;
  g_current = id;
  if (animate) {
    lv_screen_load_anim(scr, LV_SCREEN_LOAD_ANIM_FADE_IN, 150, 0, true);
  } else {
    lv_obj_t* old = lv_screen_active();
    lv_screen_load(scr);
    if (old && old != scr) lv_obj_delete(old);
  }
}

}  // namespace

void init(app::Backend* backend) {
  g_backend = backend;
  if (g_backend) g_backend->snapshot(&g_data);
  load(ScreenId::Splash, 0, false);
  g_last_update = lv_tick_get();
  g_last_hist = g_last_update;
}

void tick() {
  const uint32_t now = lv_tick_get();
  if (g_pending) {
    g_pending = false;
    load(g_next, g_next_arg, true);
  }
  if (lv_tick_diff(now, g_last_update) >= 100) {
    g_last_update = now;
    if (g_backend) g_backend->snapshot(&g_data);
    if (g_screen) g_screen->update(g_data);
  }
  if (g_screen && g_screen->wantsHistories() && lv_tick_diff(now, g_last_hist) >= 1000) {
    g_last_hist = now;
    if (g_backend) g_backend->histories(&g_hist);
    g_screen->onHistories(g_hist);
  }
}

void show(ScreenId id, int arg) {
  g_pending = true;
  g_next = id;
  g_next_arg = arg;
}

ScreenId current() { return g_current; }

const app::LiveData& data() { return g_data; }

void send(const app::UiCommand& cmd) {
  if (g_backend) g_backend->send(cmd);
}

void send(app::Cmd type, int32_t i) {
  app::UiCommand c;
  c.type = type;
  c.i = i;
  send(c);
}

}  // namespace ui
