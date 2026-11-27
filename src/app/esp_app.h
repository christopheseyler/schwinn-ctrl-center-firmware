// Démarrage de l'application sur l'ESP32-S3 : réglages NVS, écran et LVGL,
// services (Bluetooth, Wi-Fi, mise à jour), tâches.
//
//  - tâche « app » (cœur 0, 100 Hz) : capteurs -> AppModel ;
//  - tâche « ui » (cœur 1) : lv_timer_handler + ui::tick, mise en veille ;
//  - l'état partagé (AppModel) est protégé par un mutex.
#pragma once

namespace app {

void start();

}  // namespace app
