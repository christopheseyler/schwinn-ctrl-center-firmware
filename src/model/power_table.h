// Généré par tools/fit_power_model.py — ne pas modifier à la main.
// Table PROVISOIRE (aucune calibration) : position = % d'intensité, f = Hz de pédalier.
// Courbe plausible 40 / 195 / 500 W à 90 rpm pour 0 / 50 / 100 %.
// À remplacer par la sortie de `fit_power_model.py fit` après calibration.
#pragma once

#include "power_model.h"

namespace ic800 {
namespace gen {

constexpr bool kPowerTableCalibrated = false;
constexpr float kPowerPosAxis[] = {0.0f, 10.0f, 20.0f, 30.0f, 40.0f, 50.0f, 60.0f, 70.0f, 80.0f, 90.0f, 100.0f};
constexpr float kPowerFreqAxis[] = {0.3333333f, 0.5f, 0.6666667f, 0.8333333f, 1.0f, 1.166667f, 1.333333f, 1.5f, 1.666667f, 1.833333f, 2.0f, 2.166667f};
// a(position, f) en Hz/s ; une ligne par position.
constexpr float kPowerDecel[] = {
    9.305077f, 12.35901f, 15.11614f, 17.67169f, 20.07728f, 22.36493f, 24.55625f, 26.66667f, 28.70774f, 30.68837f, 32.61564f, 34.49525f,
    13.72499f, 18.22955f, 22.29631f, 26.06574f, 29.61399f, 32.98828f, 36.22046f, 39.33333f, 42.34391f, 45.26535f, 48.10806f, 50.8805f,
    19.54066f, 25.95393f, 31.7439f, 37.11054f, 42.16229f, 46.96636f, 51.56812f, 56.0f, 60.28625f, 64.44558f, 68.49284f, 72.44003f,
    26.7521f, 35.53217f, 43.45891f, 50.8061f, 57.72218f, 64.29918f, 70.59921f, 76.66667f, 82.53475f, 88.22907f, 93.76995f, 99.17385f,
    35.35929f, 46.96426f, 57.44134f, 67.15241f, 76.29366f, 84.98675f, 93.31373f, 101.3333f, 109.0894f, 116.6158f, 123.9394f, 131.082f,
    45.36225f, 60.2502f, 73.69119f, 86.14947f, 97.87673f, 109.029f, 119.7117f, 130.0f, 139.9502f, 149.6058f, 159.0012f, 168.1644f,
    56.76097f, 75.38999f, 92.20847f, 107.7973f, 122.4714f, 136.4261f, 149.7931f, 162.6667f, 175.1172f, 187.1991f, 198.9554f, 210.421f,
    69.55545f, 92.38364f, 112.9932f, 132.0959f, 150.0777f, 167.1779f, 183.5579f, 199.3333f, 214.5903f, 229.3956f, 243.8019f, 257.852f,
    83.74569f, 111.2311f, 136.0453f, 159.0452f, 180.6955f, 201.2844f, 221.0062f, 240.0f, 258.3696f, 276.1954f, 293.5407f, 310.4573f,
    99.3317f, 131.9325f, 161.3648f, 188.6452f, 214.325f, 238.7457f, 262.1379f, 284.6667f, 306.4551f, 327.5984f, 348.1719f, 368.2368f,
    116.3135f, 154.4877f, 188.9518f, 220.8961f, 250.966f, 279.5617f, 306.9531f, 333.3333f, 358.8467f, 383.6047f, 407.6954f, 431.1907f};
constexpr float kPowerK = 1.0f;

inline const PowerTable kPowerTable = {
    PosAxis::Percent, FreqAxis::CrankHz,
    kPowerPosAxis, 11, kPowerFreqAxis, 12,
    kPowerDecel, kPowerK};

}  // namespace gen
}  // namespace ic800
