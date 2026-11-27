// Mise à jour OTA depuis les GitHub Releases d'un dépôt public.
//
// OTA_GITHUB_REPO : « propriétaire/dépôt ». Vide tant que le dépôt n'est pas
// créé : la vérification affiche alors « Update repository not configured ».
// Chaque release doit contenir l'asset OTA_ASSET_NAME (binaire de
// l'application) et, de préférence, OTA_ASSET_NAME + ".sha256" ; c'est ce que
// publie .github/workflows/release.yml.
#pragma once

#ifndef OTA_GITHUB_REPO
#define OTA_GITHUB_REPO ""
#endif

#define OTA_ASSET_NAME "firmware.bin"
#define OTA_USER_AGENT "SchwinnIC8-console"
