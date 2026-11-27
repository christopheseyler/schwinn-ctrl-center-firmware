"""Tests de fit_power_model.py sur un frein simulé aux paramètres connus.

    python -I tools/test_fit_power_model.py
"""

import random
import statistics
import sys
import tempfile
import unittest
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
import fit_power_model as fpm  # noqa: E402


class FitSyntheticBrake(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.tmp = tempfile.TemporaryDirectory()
        d = Path(cls.tmp.name)
        fpm.main(["synthetic", str(d), "--seed", "7"])
        cls.header = d / "power_table.h"
        rc = fpm.main(["fit", str(d / "coastdown.csv"), "--steady", str(d / "steady.csv"),
                       "-o", str(cls.header)])
        assert rc == 0
        runs = fpm.read_coastdown(d / "coastdown.csv")
        cls.fits = [f for f in (fpm.fit_run(r) for r in runs) if f is not None]
        cls.clusters = fpm.cluster_runs(cls.fits, 0.03)
        cls.table = fpm.build_table(cls.clusters, cls.fits, 12)
        span = max(cls.table.pos) - min(cls.table.pos)
        steady = fpm.steady_samples(fpm.read_steady(d / "steady.csv"), raw_tol=0.01 * span)
        cls.scale = fpm.fit_scale(cls.table, steady)
        cls.table.k = cls.scale.k
        cls.brake = fpm.SyntheticBrake()

    @classmethod
    def tearDownClass(cls):
        cls.tmp.cleanup()

    def test_tous_les_essais_exploites(self):
        self.assertEqual(len(self.fits), 44)
        self.assertEqual(len(self.clusters), 11)

    def test_retrouve_k(self):
        self.assertAlmostEqual(self.scale.k / self.brake.k, 1.0, delta=0.01)

    def test_retrouve_le_rapport_de_pedalier(self):
        self.assertAlmostEqual(self.scale.pulses_per_crank_rev, 4.0, delta=0.04)

    def test_retrouve_la_loi_de_vitesse(self):
        self.assertAlmostEqual(self.scale.speed_slope, self.brake.speed_per_hz, delta=0.06)

    def test_puissance_a_moins_de_2_pourcent_sur_la_grille(self):
        worst = 0.0
        for i in range(11):
            x = i / 10
            for rpm in (40, 60, 80, 100):
                f = rpm * self.brake.pulses_per_crank_rev / 60
                truth = self.brake.power(x, f)
                est = self.table.k * fpm.table_decel(self.table, self.brake.raw(x), f) * f
                worst = max(worst, abs(est - truth) / truth)
        self.assertLess(worst, 0.02, f"écart max {100 * worst:.2f} %")

    def test_repetabilite_des_essais(self):
        f_ref = self.table.freq[len(self.table.freq) // 2]
        spreads = [s for _, _, _, s in fpm.repeatability(self.clusters, f_ref)]
        self.assertLess(statistics.median(spreads), 3.0)

    def test_entete_c_genere(self):
        text = self.header.read_text(encoding="utf-8")
        self.assertIn("kPowerTableCalibrated = true", text)
        self.assertIn("PosAxis::Raw, FreqAxis::PulseHz", text)
        self.assertIn("kMeasuredPulsesPerCrankRev", text)


class DecelPoints(unittest.TestCase):
    def test_sans_palier_de_pedalage(self):
        brake = fpm.SyntheticBrake()
        rng = random.Random(3)
        times_us = fpm.simulate_coastdown(brake, 0.5, rng)
        times = [t / 1e6 for t in times_us]
        times = [t for t in times if t > 3.2]  # enregistrement commencé en pleine décélération
        pts = fpm.decel_points(times)
        self.assertGreater(len(pts), 10)
        errs = [abs(a - brake.decel(0.5, f)) / brake.decel(0.5, f) for f, a in pts]
        self.assertLess(statistics.median(errs), 0.02)

    def test_decelerations_rapides_forte_intensite(self):
        brake = fpm.SyntheticBrake()
        rng = random.Random(4)
        times = [t / 1e6 for t in fpm.simulate_coastdown(brake, 1.0, rng)]
        pts = fpm.decel_points(times)
        self.assertGreaterEqual(len(pts), 8)
        for f, a in pts:
            self.assertAlmostEqual(a / brake.decel(1.0, f), 1.0, delta=0.03)


class TableInterpolation(unittest.TestCase):
    """Mêmes cas que test_intensity_power.cpp : Python et firmware doivent
    interpoler à l'identique."""

    def setUp(self):
        self.t = fpm.Table("Percent", "CrankHz", [0.0, 100.0], [1.0, 2.0, 3.0],
                           [[1.0, 2.0, 3.0], [3.0, 6.0, 9.0]], k=10.0)

    def test_cas_du_firmware(self):
        cases = [((50, 2), 4.0), ((0, 1.5), 1.5), ((100, 2.5), 7.5), ((-10, 2), 2.0),
                 ((150, 2), 6.0), ((0, 4), 4.0), ((0, 0.5), 1.0)]
        for (pos, f), expected in cases:
            self.assertAlmostEqual(fpm.table_decel(self.t, pos, f), expected, places=6)


class Provisional(unittest.TestCase):
    def test_table_provisoire(self):
        with tempfile.TemporaryDirectory() as d:
            out = Path(d) / "power_table.h"
            self.assertEqual(fpm.main(["provisional", "-o", str(out)]), 0)
            text = out.read_text(encoding="utf-8")
        self.assertIn("kPowerTableCalibrated = false", text)
        self.assertIn("PosAxis::Percent, FreqAxis::CrankHz", text)

    def test_courbe_provisoire(self):
        self.assertAlmostEqual(fpm.provisional_power(0.0, 90), 40.0)
        self.assertAlmostEqual(fpm.provisional_power(0.5, 90), 195.0)
        self.assertAlmostEqual(fpm.provisional_power(1.0, 90), 500.0)


if __name__ == "__main__":
    unittest.main(verbosity=2)
