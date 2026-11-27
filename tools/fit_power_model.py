#!/usr/bin/env python3
"""Ajustement du modèle de puissance du Schwinn 800IC.

Le firmware estime la puissance par P = K × a(position, f) × f, où :
  - f est la fréquence d'impulsions du capteur du volant (Hz),
  - a = -df/dt est la décélération libre du volant (Hz/s) à cette position
    du frein, mesurée par les essais de décélération (étape A),
  - K est un scalaire (inertie du volant et constantes du capteur), ajusté
    sur une puissance de référence pendant des paliers stables (étape B).

Sous-commandes (pur Python, aucune dépendance) :
  fit          coastdown.csv [+ steady.csv] -> power_table.h + rapport
  synthetic    génère des données simulées (frein connu) pour tester l'ajustement
  provisional  génère la table provisoire utilisée avant toute calibration

Formats d'entrée (écrits par le firmware, voir docs/calibration.md) :
  coastdown.csv : run,raw,direction,t_us     (une ligne par impulsion)
  steady.csv    : t_ms,raw,pulse_hz,ref_power_w,ref_cadence_rpm,ref_speed_kmh
"""

from __future__ import annotations

import argparse
import csv
import datetime as _dt
import math
import random
import statistics
import sys
from dataclasses import dataclass, field
from pathlib import Path

# ----------------------------------------------------------------- algèbre


def solve_linear(a: list[list[float]], b: list[float]) -> list[float]:
    """Résout a·x = b par élimination de Gauss avec pivot partiel."""
    n = len(b)
    m = [row[:] + [b[i]] for i, row in enumerate(a)]
    for col in range(n):
        piv = max(range(col, n), key=lambda r: abs(m[r][col]))
        if abs(m[piv][col]) < 1e-300:
            raise ValueError("système singulier")
        m[col], m[piv] = m[piv], m[col]
        for r in range(col + 1, n):
            factor = m[r][col] / m[col][col]
            for c in range(col, n + 1):
                m[r][c] -= factor * m[col][c]
    x = [0.0] * n
    for r in range(n - 1, -1, -1):
        s = m[r][n] - sum(m[r][c] * x[c] for c in range(r + 1, n))
        x[r] = s / m[r][r]
    return x


def polyfit(xs: list[float], ys: list[float], deg: int) -> list[float]:
    """Moindres carrés polynomiaux ; retourne [c0, c1, ...] (c0 + c1·x + ...)."""
    n = deg + 1
    ata = [[0.0] * n for _ in range(n)]
    atb = [0.0] * n
    for x, y in zip(xs, ys):
        powers = [x**k for k in range(2 * n - 1)]
        for i in range(n):
            atb[i] += powers[i] * y
            for j in range(n):
                ata[i][j] += powers[i + j]
    return solve_linear(ata, atb)


def polyval(coeffs: list[float], x: float) -> float:
    return sum(c * x**k for k, c in enumerate(coeffs))


def linreg(xs: list[float], ys: list[float]) -> tuple[float, float]:
    """Droite des moindres carrés : retourne (pente, ordonnée à l'origine)."""
    c0, c1 = polyfit(xs, ys, 1)
    return c1, c0


def running_median(values: list[float], half: int) -> list[float]:
    out = []
    for i in range(len(values)):
        lo, hi = max(0, i - half), min(len(values), i + half + 1)
        out.append(statistics.median(values[lo:hi]))
    return out


# ------------------------------------------------------ table et modèle


@dataclass
class Table:
    pos_axis: str  # "Raw" ou "Percent"
    freq_axis: str  # "PulseHz" ou "CrankHz"
    pos: list[float]
    freq: list[float]
    decel: list[list[float]]  # [position][fréquence]
    k: float = 1.0


def _locate(axis: list[float], x: float) -> tuple[int, float]:
    n = len(axis)
    if n < 2:
        return 0, 0.0
    k = 0
    while k + 2 < n and x > axis[k + 1]:
        k += 1
    span = axis[k + 1] - axis[k]
    return k, (x - axis[k]) / span if span else 0.0


def table_decel(t: Table, pos: float, freq: float) -> float:
    """Même interpolation que PowerModel::decel() du firmware."""
    ip, tp = _locate(t.pos, pos)
    tp = min(1.0, max(0.0, tp))
    jf, tf = _locate(t.freq, freq)
    if freq < t.freq[0]:
        tf = 0.0

    def cell(p: int, f: int) -> float:
        return t.decel[min(p, len(t.pos) - 1)][min(f, len(t.freq) - 1)]

    def along(p: int) -> float:
        a0, a1 = cell(p, jf), cell(p, jf + 1)
        return a0 + tf * (a1 - a0)

    a = along(ip) + tp * (along(ip + 1) - along(ip))
    return max(0.0, a)


# ------------------------------------------------------------- lecture


@dataclass
class Run:
    run_id: str
    raw: float
    direction: str
    times: list[float] = field(default_factory=list)  # secondes


def read_coastdown(path: Path) -> list[Run]:
    runs: dict[str, Run] = {}
    raws: dict[str, list[float]] = {}
    with open(path, newline="", encoding="utf-8") as fh:
        for row in csv.DictReader(fh):
            rid = row["run"].strip()
            if rid not in runs:
                runs[rid] = Run(rid, 0.0, row["direction"].strip().upper())
                raws[rid] = []
            raws[rid].append(float(row["raw"]))
            runs[rid].times.append(int(row["t_us"]) / 1e6)
    for rid, run in runs.items():
        run.raw = statistics.fmean(raws[rid])
        run.times.sort()
    return list(runs.values())


def _opt_float(text: str | None) -> float | None:
    if text is None or text.strip() == "":
        return None
    return float(text)


def read_steady(path: Path) -> list[dict]:
    samples = []
    with open(path, newline="", encoding="utf-8") as fh:
        for row in csv.DictReader(fh):
            samples.append(
                {
                    "t": int(row["t_ms"]) / 1000.0,
                    "raw": float(row["raw"]),
                    "f": float(row["pulse_hz"]),
                    "p": _opt_float(row.get("ref_power_w")),
                    "rpm": _opt_float(row.get("ref_cadence_rpm")),
                    "kmh": _opt_float(row.get("ref_speed_kmh")),
                }
            )
    return samples


# ------------------------------------------------ étape A : décélérations


@dataclass
class RunFit:
    run: Run
    coeffs: list[float]  # a(f) = c0 + c1·f + c2·f²
    f_min: float
    f_max: float
    n_points: int
    rms_rel: float


def decel_points(times: list[float], lag: int = 1) -> list[tuple[float, float]]:
    """Points (f, a = -df/dt) d'une décélération à partir des horodatages.

    On travaille en fonction du nombre d'impulsions N plutôt que du temps :
    df/dN = (df/dt) / f = -a(f) / f. La fréquence moyenne sur un intervalle de
    `lag` impulsions vaut F_k = lag / (t[k+lag] - t[k]) ; deux intervalles
    successifs donnent a ≈ -F_m × (F_{k+lag} - F_k) / lag, exact au second
    ordre. Cela reste précis même pour une décélération rapide de quelques
    impulsions seulement (forte intensité). `lag` = impulsions par tour de
    volant si plusieurs aimants sont inégalement espacés.
    """
    if len(times) < 2 * lag + 6:
        return []
    starts = list(range(len(times) - lag))
    freqs = [lag / (times[k + lag] - times[k]) for k in starts]

    # Début de la décélération : avant, le cycliste pédale encore (a ≈ 0).
    # En remontant depuis la fin, on garde la zone où la fréquence lissée
    # décroît sans interruption sur des écarts de `step` impulsions ; un
    # palier de pédalage, même bruité, casse cette décroissance très vite.
    smooth = running_median(freqs, 2)
    step = 5
    if len(smooth) <= step + 2:
        return []
    # Bruit de mesure de f, estimé par les différences secondes (insensibles
    # à la tendance de décélération). La baisse exigée sur `step` impulsions
    # doit le dépasser nettement, sinon un palier bruité passerait pour une
    # décroissance.
    d2 = [abs(freqs[i + 1] - 2 * freqs[i] + freqs[i - 1]) for i in range(1, len(freqs) - 1)]
    sigma_f = 1.4826 * statistics.median(d2) / math.sqrt(6) if d2 else 0.0
    min_drop = 4.0 * sigma_f
    begin = len(smooth) - 1 - step
    while begin > 0 and smooth[begin - 1] - smooth[begin - 1 + step] > min_drop:
        begin -= 1
    if begin > 0:
        # La remontée a pu englober les derniers points du palier : on avance
        # tant que la fréquence reste dans la bande du palier, puis on saute
        # l'intervalle de transition (pédalage puis roue libre).
        plateau = freqs[max(0, begin - 20) : begin]
        f_plat = statistics.median(plateau)
        sd = statistics.pstdev(plateau) if len(plateau) > 1 else 0.0
        band = f_plat - max(3.0 * sd, 0.002 * f_plat)
        while begin < len(freqs) - 1 and freqs[begin] >= band:
            begin += 1
        begin += 1

    raw_pts = []
    for k in range(begin, len(freqs) - lag):
        f0, f1 = freqs[k], freqs[k + lag]
        fm = 0.5 * (f0 + f1)
        raw_pts.append((fm, -fm * (f1 - f0) / lag))
    if len(raw_pts) < 5:
        return []

    # Rejette les points aberrants (impulsion manquée ou parasite) : écart à
    # la médiane locale de a supérieur à 50 % et à 3 fois l'écart médian.
    accs = [p[1] for p in raw_pts]
    med = running_median(accs, 3)
    dev = statistics.median(abs(a - m) for a, m in zip(accs, med)) or 1e-12
    return [p for p, m in zip(raw_pts, med)
            if p[1] > 0 and (abs(p[1] - m) <= 3 * dev or abs(p[1] - m) <= 0.5 * abs(m))]


MAX_RUN_RMS = 0.15  # essai rejeté au-delà de 15 % de résidu RMS


def robust_quadratic(pts: list[tuple[float, float]]) -> tuple[list[float], list[tuple[float, float]]]:
    """Ajuste a(f) = c0 + c1·f + c2·f² en écartant itérativement les points
    dont le résidu dépasse 3 écarts robustes (MAD)."""
    kept = list(pts)
    coeffs = polyfit([p[0] for p in kept], [p[1] for p in kept], 2)
    for _ in range(3):
        res = [a - polyval(coeffs, f) for f, a in kept]
        mad = statistics.median(abs(r) for r in res) * 1.4826
        if mad <= 0:
            break
        new = [p for p, r in zip(kept, res) if abs(r) <= 3 * mad]
        if len(new) == len(kept) or len(new) < 5:
            break
        kept = new
        coeffs = polyfit([p[0] for p in kept], [p[1] for p in kept], 2)
    return coeffs, kept


def fit_run(run: Run, lag: int = 1) -> RunFit | None:
    pts = decel_points(run.times, lag)
    if len(pts) < 5:
        return None
    coeffs, kept = robust_quadratic(pts)
    fs = [p[0] for p in kept]
    res = [(polyval(coeffs, f) - a) / a for f, a in kept]
    rms = math.sqrt(statistics.fmean(r * r for r in res))
    if rms > MAX_RUN_RMS:
        return None
    return RunFit(run, coeffs, min(fs), max(fs), len(kept), rms)


@dataclass
class Cluster:
    raw: float
    fits: list[RunFit]

    def coeffs(self, direction: str | None = None) -> list[float] | None:
        sel = [r for r in self.fits if direction is None or r.run.direction == direction]
        if not sel:
            return None
        return [statistics.fmean(r.coeffs[k] for r in sel) for k in range(3)]


def cluster_runs(fits: list[RunFit], rel_tol: float) -> list[Cluster]:
    fits = sorted(fits, key=lambda r: r.run.raw)
    span = fits[-1].run.raw - fits[0].run.raw
    tol = rel_tol * span if span > 0 else 1.0
    clusters: list[list[RunFit]] = [[fits[0]]]
    for r in fits[1:]:
        if r.run.raw - clusters[-1][-1].run.raw > tol:
            clusters.append([r])
        else:
            clusters[-1].append(r)
    return [Cluster(statistics.fmean(r.run.raw for r in c), c) for c in clusters]


def build_table(clusters: list[Cluster], fits: list[RunFit], n_freq: int) -> Table:
    f_lo = statistics.median(r.f_min for r in fits)
    f_hi = statistics.median(r.f_max for r in fits)
    freq = [f_lo + (f_hi - f_lo) * j / (n_freq - 1) for j in range(n_freq)]
    decel = []
    for c in clusters:
        co = c.coeffs()
        decel.append([max(0.0, polyval(co, f)) for f in freq])
    return Table("Raw", "PulseHz", [c.raw for c in clusters], freq, decel)


# ------------------------------------------------ étape B : mise à l'échelle


def steady_samples(samples: list[dict], raw_tol: float, half: int = 5,
                   max_rel_std: float = 0.03, min_power: float = 15.0) -> list[dict]:
    out = []
    for i in range(half, len(samples) - half):
        win = samples[i - half : i + half + 1]
        s = samples[i]
        if s["p"] is None or s["p"] < min_power or s["f"] <= 0:
            continue
        fs = [w["f"] for w in win]
        raws = [w["raw"] for w in win]
        mean_f = statistics.fmean(fs)
        if mean_f <= 0 or statistics.pstdev(fs) / mean_f > max_rel_std:
            continue
        if statistics.pstdev(raws) > raw_tol:
            continue
        out.append(s)
    return out


@dataclass
class ScaleFit:
    k: float
    n: int
    mean_abs_err: float
    per_position: list[tuple[float, int, float, float]]  # raw, n, biais %, écart-type %
    pulses_per_crank_rev: float | None
    speed_slope: float | None
    speed_offset: float | None


def fit_scale(table: Table, steady: list[dict]) -> ScaleFit:
    shapes = [table_decel(table, s["raw"], s["f"]) * s["f"] for s in steady]
    num = sum(s["p"] * sh for s, sh in zip(steady, shapes))
    den = sum(sh * sh for sh in shapes)
    if den <= 0:
        raise ValueError("aucun palier exploitable pour ajuster K")
    k = num / den

    errs = [(k * sh - s["p"]) / s["p"] for s, sh in zip(steady, shapes)]
    groups: dict[int, list[float]] = {}
    for s, e in zip(steady, errs):
        idx = min(range(len(table.pos)), key=lambda i: abs(table.pos[i] - s["raw"]))
        groups.setdefault(idx, []).append(e)
    per_pos = []
    for idx in sorted(groups):
        g = groups[idx]
        per_pos.append((table.pos[idx], len(g), 100 * statistics.fmean(g),
                        100 * (statistics.pstdev(g) if len(g) > 1 else 0.0)))

    ratios = [s["f"] * 60.0 / s["rpm"] for s in steady if s["rpm"] and s["rpm"] > 30]
    ppcr = statistics.median(ratios) if ratios else None

    with_speed = [s for s in steady if s["kmh"] is not None and s["kmh"] > 0]
    slope = offset = None
    if len(with_speed) >= 3:
        slope, offset = linreg([s["f"] for s in with_speed], [s["kmh"] for s in with_speed])

    return ScaleFit(k, len(steady), 100 * statistics.fmean(abs(e) for e in errs), per_pos,
                    ppcr, slope, offset)


# ------------------------------------------------------------- sorties


def _flit(v: float) -> str:
    """Littéral float C++ valide (10 -> 10.0f, 1e-05 -> 1e-05f)."""
    s = f"{v:.7g}"
    if "." not in s and "e" not in s:
        s += ".0"
    return s + "f"


def _fmt_array(values: list[float]) -> str:
    return ", ".join(_flit(v) for v in values)


def write_header(path: Path, table: Table, *, calibrated: bool, comment_lines: list[str],
                 pulses_per_crank_rev: float | None = None,
                 speed_slope: float | None = None, speed_offset: float | None = None) -> None:
    rows = ",\n    ".join(_fmt_array(r) for r in table.decel)
    lines = [
        "// Généré par tools/fit_power_model.py — ne pas modifier à la main.",
        *[f"// {c}" for c in comment_lines],
        "#pragma once",
        "",
        '#include "power_model.h"',
        "",
        "namespace ic800 {",
        "namespace gen {",
        "",
        f"constexpr bool kPowerTableCalibrated = {'true' if calibrated else 'false'};",
        f"constexpr float kPowerPosAxis[] = {{{_fmt_array(table.pos)}}};",
        f"constexpr float kPowerFreqAxis[] = {{{_fmt_array(table.freq)}}};",
        "// a(position, f) en Hz/s ; une ligne par position.",
        f"constexpr float kPowerDecel[] = {{\n    {rows}}};",
        f"constexpr float kPowerK = {_flit(table.k)};",
    ]
    if pulses_per_crank_rev is not None:
        lines.append(f"constexpr float kMeasuredPulsesPerCrankRev = {_flit(pulses_per_crank_rev)};")
    if speed_slope is not None:
        lines.append(f"constexpr float kSpeedKmhPerPulseHz = {_flit(speed_slope)};")
        lines.append(f"constexpr float kSpeedOffsetKmh = {_flit(speed_offset)};")
    lines += [
        "",
        "inline const PowerTable kPowerTable = {",
        f"    PosAxis::{table.pos_axis}, FreqAxis::{table.freq_axis},",
        f"    kPowerPosAxis, {len(table.pos)}, kPowerFreqAxis, {len(table.freq)},",
        "    kPowerDecel, kPowerK};",
        "",
        "}  // namespace gen",
        "}  // namespace ic800",
        "",
    ]
    path.write_text("\n".join(lines), encoding="utf-8")


def repeatability(clusters: list[Cluster], f_ref: float) -> list[tuple[float, str, int, float]]:
    out = []
    for c in clusters:
        for d in sorted({r.run.direction for r in c.fits}):
            vals = [polyval(r.coeffs, f_ref) for r in c.fits if r.run.direction == d]
            if len(vals) >= 2:
                spread = (max(vals) - min(vals)) / statistics.fmean(vals) * 100
                out.append((c.raw, d, len(vals), spread))
    return out


def hysteresis(clusters: list[Cluster], f_ref: float) -> list[tuple[float, float, float]]:
    out = []
    for c in clusters:
        ct, cl = c.coeffs("T"), c.coeffs("L")
        if ct and cl:
            at, al = polyval(ct, f_ref), polyval(cl, f_ref)
            raw_t = statistics.fmean(r.run.raw for r in c.fits if r.run.direction == "T")
            raw_l = statistics.fmean(r.run.raw for r in c.fits if r.run.direction == "L")
            out.append((c.raw, raw_t - raw_l, (at - al) / ((at + al) / 2) * 100))
    return out


def write_report(path: Path, fits: list[RunFit], clusters: list[Cluster], table: Table,
                 scale: ScaleFit | None, skipped: list[str]) -> None:
    f_ref = table.freq[len(table.freq) // 2]
    out = [f"# Rapport de calibration de la puissance — {_dt.date.today().isoformat()}", ""]
    out += ["## Étape A — décélérations", "",
            f"{len(fits)} essais exploités, {len(skipped)} ignorés"
            + (f" ({', '.join(skipped)})" if skipped else "") + ".", "",
            "| Essai | Brut | Sens | Points | f min–max (Hz) | Résidu RMS |",
            "|---|---|---|---|---|---|"]
    for r in fits:
        out.append(f"| {r.run.run_id} | {r.run.raw:.0f} | {r.run.direction} | {r.n_points} | "
                   f"{r.f_min:.2f}–{r.f_max:.2f} | {100 * r.rms_rel:.1f} % |")
    out += ["", f"Répétabilité à f = {f_ref:.2f} Hz (objectif < 3 %) :", "",
            "| Position (brut) | Sens | Essais | Écart max |", "|---|---|---|---|"]
    for raw, d, n, spread in repeatability(clusters, f_ref):
        flag = "" if spread < 3 else " ⚠"
        out.append(f"| {raw:.0f} | {d} | {n} | {spread:.1f} %{flag} |")
    hyst = hysteresis(clusters, f_ref)
    if hyst:
        out += ["", "Effet du sens d'approche (serrage T / desserrage L) à même brut :", "",
                "| Position (brut) | Écart brut T−L | Écart de freinage T−L |", "|---|---|---|"]
        for raw, draw, da in hyst:
            out.append(f"| {raw:.0f} | {draw:+.0f} | {da:+.1f} % |")
    if scale:
        out += ["", "## Étape B — mise à l'échelle", "",
                f"- K = **{scale.k:.4g}** W/(Hz·Hz/s), ajusté sur {scale.n} échantillons stables",
                f"- Erreur absolue moyenne vs référence : **{scale.mean_abs_err:.1f} %**"]
        if scale.pulses_per_crank_rev:
            out.append(f"- Impulsions par tour de pédalier : **{scale.pulses_per_crank_rev:.3f}**")
        if scale.speed_slope is not None:
            out.append(f"- Vitesse de la console ≈ {scale.speed_slope:.4g} × f "
                       f"{scale.speed_offset:+.3g} km/h")
        out += ["", "| Position (brut) | Échantillons | Biais | Écart-type |", "|---|---|---|---|"]
        for raw, n, bias, sd in scale.per_position:
            out.append(f"| {raw:.0f} | {n} | {bias:+.1f} % | {sd:.1f} % |")
    out.append("")
    path.write_text("\n".join(out), encoding="utf-8")


# ------------------------------------------------------------- commandes


def cmd_fit(args: argparse.Namespace) -> int:
    runs = read_coastdown(Path(args.coastdown))
    fits, skipped = [], []
    for run in runs:
        fr = fit_run(run, args.lag)
        if fr is None:
            skipped.append(run.run_id)
        else:
            fits.append(fr)
    if len(fits) < 2:
        print("Pas assez d'essais de décélération exploitables.", file=sys.stderr)
        return 1
    clusters = cluster_runs(fits, args.cluster_tol)
    table = build_table(clusters, fits, args.freq_points)

    scale = None
    if args.steady:
        span = max(table.pos) - min(table.pos)
        steady = steady_samples(read_steady(Path(args.steady)), raw_tol=0.01 * span or 1.0)
        scale = fit_scale(table, steady)
        table.k = scale.k
    elif args.k:
        table.k = args.k
    else:
        print("Il faut steady.csv (référence) ou --k pour fixer l'échelle.", file=sys.stderr)
        return 1

    comments = [
        f"Calibré le {_dt.date.today().isoformat()} à partir de {Path(args.coastdown).name}"
        + (f" et {Path(args.steady).name}" if args.steady else f" (K imposé = {args.k})"),
        f"{len(fits)} décélérations, {len(clusters)} positions",
    ]
    if scale:
        comments.append(f"Erreur absolue moyenne vs référence : {scale.mean_abs_err:.1f} %")
    write_header(Path(args.output), table, calibrated=True, comment_lines=comments,
                 pulses_per_crank_rev=scale.pulses_per_crank_rev if scale else None,
                 speed_slope=scale.speed_slope if scale else None,
                 speed_offset=scale.speed_offset if scale else None)
    report = Path(args.report) if args.report else Path(args.output).with_name("rapport_calibration.md")
    write_report(report, fits, clusters, table, scale, skipped)
    print(f"Table écrite : {args.output}")
    print(f"Rapport : {report}")
    if scale:
        print(f"K = {scale.k:.4g}, erreur moyenne {scale.mean_abs_err:.1f} %"
              + (f", {scale.pulses_per_crank_rev:.3f} impulsions/tour" if scale.pulses_per_crank_rev else ""))
    return 0


# Frein simulé pour les tests : a(x, f) = c0 + c1(x)·f + c2(x)·f², x ∈ [0, 1].
@dataclass
class SyntheticBrake:
    raw_loose: float = 3000.0
    raw_tight: float = 23000.0
    k: float = 31.25
    pulses_per_crank_rev: float = 4.0
    speed_per_hz: float = 3.2

    def decel(self, x: float, f: float) -> float:
        c0 = 0.12
        c1 = 0.02 + 0.45 * x**1.8
        c2 = 0.004 * x
        return c0 + c1 * f + c2 * f * f

    def raw(self, x: float) -> float:
        return self.raw_loose + x * (self.raw_tight - self.raw_loose)

    def power(self, x: float, f: float) -> float:
        return self.k * self.decel(x, f) * f


def simulate_coastdown(brake: SyntheticBrake, x: float, rng: random.Random,
                       rpm_start: float = 110.0, rpm_stop: float = 20.0,
                       jitter_us: float = 20.0) -> list[int]:
    f = rpm_start * brake.pulses_per_crank_rev / 60.0
    f_stop = rpm_stop * brake.pulses_per_crank_rev / 60.0
    t, phase, dt = 0.0, 0.0, 0.001
    pulses = []
    # 2 s de pédalage régulier avant de lâcher (teste la détection du début)
    while t < 2.0:
        phase += f * dt
        t += dt
        while phase >= 1.0:
            phase -= 1.0
            pulses.append(t - phase / f)
    while f > f_stop and t < 180.0:
        k1 = -brake.decel(x, f)
        k2 = -brake.decel(x, f + 0.5 * dt * k1)
        k3 = -brake.decel(x, f + 0.5 * dt * k2)
        k4 = -brake.decel(x, f + dt * k3)
        f_new = f + dt * (k1 + 2 * k2 + 2 * k3 + k4) / 6
        phase += 0.5 * (f + f_new) * dt
        t += dt
        f = f_new
        while phase >= 1.0:
            phase -= 1.0
            pulses.append(t - phase / max(f, 1e-6))
    return [int(round(p * 1e6 + rng.gauss(0.0, jitter_us))) + 1_000_000 for p in pulses]


def cmd_synthetic(args: argparse.Namespace) -> int:
    rng = random.Random(args.seed)
    brake = SyntheticBrake()
    out_dir = Path(args.out_dir)
    out_dir.mkdir(parents=True, exist_ok=True)

    with open(out_dir / "coastdown.csv", "w", newline="", encoding="utf-8") as fh:
        w = csv.writer(fh)
        w.writerow(["run", "raw", "direction", "t_us"])
        run = 0
        for i in range(11):
            x = i / 10
            for direction in ("T", "L"):
                for _ in range(2):
                    run += 1
                    raw = brake.raw(x) + rng.gauss(0.0, 5.0)
                    for t_us in simulate_coastdown(brake, x, rng):
                        w.writerow([run, f"{raw:.1f}", direction, t_us])

    combos = [(0.0, 70), (0.0, 100), (0.2, 90), (0.3, 60), (0.4, 100),
              (0.5, 80), (0.6, 70), (0.7, 90), (0.8, 60), (1.0, 50)]
    with open(out_dir / "steady.csv", "w", newline="", encoding="utf-8") as fh:
        w = csv.writer(fh)
        w.writerow(["t_ms", "raw", "pulse_hz", "ref_power_w", "ref_cadence_rpm", "ref_speed_kmh"])
        t = 0
        prev = None
        for x, rpm in combos:
            if prev is not None:  # transition de 5 s (exclue par la détection de palier)
                for s in range(5):
                    a = (s + 1) / 6
                    xx = prev[0] + a * (x - prev[0])
                    rr = prev[1] + a * (rpm - prev[1])
                    f = rr * brake.pulses_per_crank_rev / 60
                    w.writerow([t, f"{brake.raw(xx):.1f}", f"{f:.4f}",
                                round(brake.power(xx, f)), round(rr), f"{brake.speed_per_hz * f:.2f}"])
                    t += 1000
            for _ in range(60):
                f = rpm * brake.pulses_per_crank_rev / 60 * (1 + rng.gauss(0, 0.005))
                p = brake.power(x, f) * (1 + rng.gauss(0, 0.02))
                w.writerow([t, f"{brake.raw(x) + rng.gauss(0, 5):.1f}", f"{f:.4f}", round(p),
                            round(f * 60 / brake.pulses_per_crank_rev),
                            f"{brake.speed_per_hz * f + rng.gauss(0, 0.1):.2f}"])
                t += 1000
            prev = (x, rpm)
    print(f"Données simulées écrites dans {out_dir}")
    return 0


def provisional_power(x: float, rpm: float) -> float:
    """Courbe provisoire plausible (W) avant calibration : 40/195/500 W à 90 rpm
    pour 0/50/100 % d'intensité, en (rpm/90)^1,7."""
    return (40.0 + 160.0 * x + 300.0 * x * x) * (rpm / 90.0) ** 1.7


def cmd_provisional(args: argparse.Namespace) -> int:
    pos = [10.0 * i for i in range(11)]
    rpms = [20.0 + 10.0 * j for j in range(12)]
    freq = [r / 60.0 for r in rpms]
    decel = [[provisional_power(p / 100.0, r) / (r / 60.0) for r in rpms] for p in pos]
    table = Table("Percent", "CrankHz", pos, freq, decel, k=1.0)
    write_header(Path(args.output), table, calibrated=False, comment_lines=[
        "Table PROVISOIRE (aucune calibration) : position = % d'intensité, f = Hz de pédalier.",
        "Courbe plausible 40 / 195 / 500 W à 90 rpm pour 0 / 50 / 100 %.",
        "À remplacer par la sortie de `fit_power_model.py fit` après calibration.",
    ])
    print(f"Table provisoire écrite : {args.output}")
    return 0


def main(argv: list[str] | None = None) -> int:
    parser = argparse.ArgumentParser(description=__doc__,
                                     formatter_class=argparse.RawDescriptionHelpFormatter)
    sub = parser.add_subparsers(dest="cmd", required=True)

    p_fit = sub.add_parser("fit", help="ajuste le modèle sur des données réelles")
    p_fit.add_argument("coastdown", help="coastdown.csv (étape A)")
    p_fit.add_argument("--steady", help="steady.csv (étape B, référence console)")
    p_fit.add_argument("--k", type=float, help="K imposé si pas de steady.csv")
    p_fit.add_argument("-o", "--output", default="src/model/power_table.h")
    p_fit.add_argument("--report", help="chemin du rapport (défaut : à côté de la table)")
    p_fit.add_argument("--freq-points", type=int, default=12)
    p_fit.add_argument("--lag", type=int, default=1,
                       help="impulsions par tour de volant (aimants multiples inégalement espacés)")
    p_fit.add_argument("--cluster-tol", type=float, default=0.03,
                       help="écart relatif de brut pour regrouper les essais d'une position")
    p_fit.set_defaults(func=cmd_fit)

    p_syn = sub.add_parser("synthetic", help="génère des données simulées")
    p_syn.add_argument("out_dir")
    p_syn.add_argument("--seed", type=int, default=1)
    p_syn.set_defaults(func=cmd_synthetic)

    p_prov = sub.add_parser("provisional", help="génère la table provisoire")
    p_prov.add_argument("-o", "--output", default="src/model/power_table.h")
    p_prov.set_defaults(func=cmd_provisional)

    args = parser.parse_args(argv)
    return args.func(args)


if __name__ == "__main__":
    sys.exit(main())
