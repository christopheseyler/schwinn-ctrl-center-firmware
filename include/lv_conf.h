/* Configuration LVGL 9 pour la console Schwinn 800IC (écran 320x480 en portrait, RGB565).
 * Tout ce qui n'est pas défini ici prend la valeur par défaut de
 * lv_conf_internal.h. Utilisé tel quel par le firmware et par le simulateur
 * d'interface (tools/ui_sim).
 *
 * Interface en anglais : les polices ASCII suffisent. Polices de la charte
 * (Digit, HemiHead) générées dans src/ui/fonts par tools/gen_fonts.ps1.
 */
#ifndef LV_CONF_H
#define LV_CONF_H

#define LV_COLOR_FORMAT_DEFAULT LV_COLOR_FORMAT_RGB565

/* Allocation via malloc() : les gros tampons iront en PSRAM. */
#define LV_USE_STDLIB_MALLOC LV_STDLIB_CLIB
#define LV_USE_STDLIB_STRING LV_STDLIB_CLIB
#define LV_USE_STDLIB_SPRINTF LV_STDLIB_CLIB

/* LVGL tourne dans une seule tâche, protégée par notre propre mutex. */
#define LV_USE_OS LV_OS_NONE

#define LV_DEF_REFR_PERIOD 33 /* ~30 images/s */
#define LV_DPI_DEF 160

#define LV_USE_LOG 0

/* Polices intégrées, pour les petits textes des écrans pas encore dessinés. */
#define LV_FONT_MONTSERRAT_14 1
#define LV_FONT_MONTSERRAT_20 1
#define LV_FONT_MONTSERRAT_28 1
#define LV_FONT_MONTSERRAT_48 1
#define LV_FONT_DEFAULT &lv_font_montserrat_20

#define LV_USE_LABEL 1
#define LV_USE_BUTTON 1
#define LV_USE_IMAGE 1
#define LV_USE_ARC 1
#define LV_USE_BAR 1
#define LV_USE_CHART 1
#define LV_USE_LIST 1
#define LV_USE_SLIDER 1
#define LV_USE_SPINBOX 1
#define LV_USE_SWITCH 1
#define LV_USE_TABVIEW 1
#define LV_USE_TILEVIEW 1
#define LV_USE_TEXTAREA 1
#define LV_USE_KEYBOARD 1
#define LV_USE_MSGBOX 1
#define LV_USE_SPINNER 1

#endif /* LV_CONF_H */
