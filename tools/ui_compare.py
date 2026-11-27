"""Compare les captures du simulateur aux maquettes du PSD.

Pour chaque écran dessiné dans le PSD, et chaque calque texte :
  - cherche dans la capture les pixels de la couleur du calque autour de sa boîte PSD ;
  - mesure leur boîte et l'écart avec la boîte du PSD (gauche, haut, droite, bas) ;
  - échoue si un bord s'écarte de plus de la tolérance (2 px par défaut).
Écrit aussi docs/ui/compare_<écran>.png : maquette | capture | différence.

    "C:\\Program Files\\KiCad\\10.0\\bin\\python.exe" -I tools/ui_compare.py

Les textes dont la valeur change (chiffres) sont comparés sur la capture faite avec les
valeurs de la maquette (scénario « maquette » du simulateur).
"""
import os
import struct
import sys
import zlib

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import psd_export as P  # noqa: E402

ROOT = os.path.dirname(HERE)
SHOTS = os.path.join(ROOT, "docs", "ui")
TOLERANCE = 2
MARGIN = 6

# Écarts connus et acceptés : (écran, texte) -> raison.
KNOWN = {
    ("RPM Session - Session", "%"): "glyphe % plus large dans HEMIHEAD.TTF (Hemi Head 426) "
                                    "que dans la version de la police utilisée par le PSD",
    ("RPM Session - Session", "Heart-Rate"): "espacement des lettres entier : un pas change la "
                                             "largeur de 9 px sur ce mot, 3 px d'écart au mieux",
}

# Capture du simulateur -> écran du PSD
PAIRS = [
    ("01_splash", "Splash Screen"),
    ("10_session_maquette", "RPM Session - Session"),
]


def read_png(path):
    d = open(path, "rb").read()
    assert d[:8] == b"\x89PNG\r\n\x1a\n", path
    p, idat, w = 8, b"", 0
    while p < len(d):
        n, tag = struct.unpack(">I4s", d[p:p + 8])
        body = d[p + 8:p + 8 + n]
        if tag == b"IHDR":
            w, h, depth, ctype = struct.unpack(">IIBB", body[:10])
            assert depth == 8 and ctype in (2, 6), "PNG RVB 8 bits attendu"
            bpp = 3 if ctype == 2 else 4
        elif tag == b"IDAT":
            idat += body
        p += 12 + n
    raw = zlib.decompress(idat)
    stride = w * bpp
    out = bytearray(w * h * 3)
    prev = bytearray(stride)
    q = 0
    for y in range(h):
        f = raw[q]
        line = bytearray(raw[q + 1:q + 1 + stride])
        q += 1 + stride
        for i in range(stride):
            a = line[i - bpp] if i >= bpp else 0
            b = prev[i]
            c = prev[i - bpp] if i >= bpp else 0
            if f == 1:
                line[i] = (line[i] + a) & 255
            elif f == 2:
                line[i] = (line[i] + b) & 255
            elif f == 3:
                line[i] = (line[i] + (a + b) // 2) & 255
            elif f == 4:
                pa, pb, pc = abs(b - c), abs(a - c), abs(a + b - 2 * c)
                pr = a if pa <= pb and pa <= pc else (b if pb <= pc else c)
                line[i] = (line[i] + pr) & 255
        for x in range(w):
            out[(y * w + x) * 3:(y * w + x) * 3 + 3] = line[x * bpp:x * bpp + 3]
        prev = line
    return w, h, out


def ink_in(img, w, h, box, rgb):
    x0, y0, x1, y1 = box
    xs, ys = [], []
    for y in range(max(0, y0 - MARGIN), min(h, y1 + MARGIN)):
        for x in range(max(0, x0 - MARGIN), min(w, x1 + MARGIN)):
            o = (y * w + x) * 3
            px = img[o:o + 3]
            # pixel « plein » de la couleur du texte (anticrénelage exclu)
            if all(abs(px[i] - rgb[i]) < 70 for i in range(3)) and max(px) > 60:
                xs.append(x)
                ys.append(y)
    if not xs:
        return None
    return (min(xs), min(ys), max(xs) + 1, max(ys) + 1)


def main():
    w, h, layers = P.parse_psd(P.PSD)
    root = P.build_tree(layers)
    background = next((c for c in root["children"] if c["kind"] != "group"), None)
    screens = dict(P.screens_of(root))
    failures = 0
    for shot, title in PAIRS:
        path = os.path.join(SHOTS, shot + ".png")
        if not os.path.exists(path) or title not in screens:
            print("[%s] absent, ignoré" % shot)
            continue
        sw, sh, img = read_png(path)
        mock = P.composite(w, h, background, screens[title])
        print("\n[%s] contre « %s »" % (shot, title))
        for _path, L in P.leaves(screens[title]):
            if L["kind"] != "text":
                continue
            psd_box = P.ink_box(L)
            rgb = tuple(int(P.dominant_color(L)[i:i + 2], 16) for i in (0, 2, 4))
            # Boîte de référence mesurée de la même façon dans la maquette (pixels pleins).
            ref = ink_in(mock, w, h, psd_box, rgb) or psd_box
            got = ink_in(img, sw, sh, psd_box, rgb)
            if got is None:
                print("  %-14s introuvable" % L["name"][:14])
                failures += 1
                continue
            d = [got[i] - ref[i] for i in range(4)]
            ok = all(abs(v) <= TOLERANCE for v in d)
            known = KNOWN.get((title, L["text"]["text"]))
            if not ok and known:
                ok = True
                d.append(known)
            failures += 0 if ok else 1
            print("  %-14s %-10s PSD %s  capture %s  écart g%+d h%+d d%+d b%+d %s%s" % (
                L["name"][:14], L["text"]["text"][:10], ref, got, d[0], d[1], d[2], d[3],
                "ok" if ok else "ÉCART", ("  (connu : %s)" % d[4]) if len(d) > 4 else ""))
        # Image de comparaison : maquette | capture | différence.
        out = bytearray(w * 3 * h * 3)
        for y in range(h):
            for x in range(w):
                o = (y * w + x) * 3
                a, b = mock[o:o + 3], img[o:o + 3]
                for k, px in enumerate((a, b, bytes(min(255, abs(a[i] - b[i]) * 2) for i in range(3)))):
                    q = (y * w * 3 + k * w + x) * 3
                    out[q:q + 3] = px
        P.write_png(os.path.join(SHOTS, "compare_" + P.ident(title) + ".png"), w * 3, h, out)
    print("\n%s" % ("Conforme à la maquette" if failures == 0 else "%d écart(s)" % failures))
    return 0 if failures == 0 else 1


if __name__ == "__main__":
    sys.exit(main())
