"""Lit la charte graphique resources/Screens.psd et en tire :

  1. docs/ui/maquettes/<écran>.png : chaque écran exporté en PNG (groupes masqués compris) ;
  2. src/ui/design_tokens.h        : position, taille, couleur et police de chaque calque nommé ;
  3. src/ui/images/psd_icons.c/.h  : les calques « icone-* » en masques A8 (teinte appliquée par
                                     le firmware : gris inactif, rouge actif) avec leur halo flou ;
  4. un rapport sur la console      : arborescence, polices utilisées et polices manquantes.

Sans dépendance (Python 3.8+, zlib de la bibliothèque standard). À lancer avec le Python
de KiCad, en mode isolé, après chaque modification du PSD :

    "C:\\Program Files\\KiCad\\10.0\\bin\\python.exe" -I tools/psd_export.py

Écrans : un groupe de premier niveau qui contient directement des calques est un écran
(« Splash Screen ») ; s'il ne contient que des groupes, chacun d'eux est un écran
(« RPM Session » -> « Ready », « Session », « Pause-Stop », « Summary »). Les groupes vides
sont signalés mais pas exportés.

Rôles des calques texte dans un groupe d'élément (ex. « Cadence ») :
  - police de chiffres (Digit, 14SegmentLED) -> value ;
  - texte égal au nom du groupe              -> label ;
  - autre texte                              -> unit ;
hors groupe d'élément, le calque garde son nom (« Schwinn », « IC8 »).
"""
import os
import re
import struct
import sys
import zlib
from collections import Counter

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.dirname(HERE)
PSD = os.path.join(ROOT, "resources", "Screens.psd")
FONTS_DIR = os.path.join(ROOT, "resources", "fonts")
OUT_PNG = os.path.join(ROOT, "docs", "ui", "maquettes")
OUT_H = os.path.join(ROOT, "src", "ui", "design_tokens.h")
OUT_ICONS = os.path.join(ROOT, "src", "ui", "images")
GLOW_PAD = 8      # marge autour de l'icône pour le halo (px)
GLOW_RADIUS = 4   # rayon du flou du halo (px)

# Police PostScript du PSD -> (famille de la charte, fichiers attendus dans resources/fonts)
FONT_MAP = {
    "Digit-Regular": ("digit", ["Digit.TTF"]),
    "14SegmentLED": ("digit", ["Digit.TTF"]),  # erreur connue du PSD : la charte veut Digit
    "HemiHead-Regular": ("hemi", ["HEMIHEAD.TTF"]),
    "HemiHead426": ("hemi", ["HEMIHEAD.TTF"]),
}


# ----------------------------------------------------------------- lecture PSD

class Reader:
    def __init__(self, data, pos=0):
        self.d, self.p = data, pos

    def read(self, fmt):
        v = struct.unpack_from(">" + fmt, self.d, self.p)
        self.p += struct.calcsize(">" + fmt)
        return v if len(v) > 1 else v[0]

    def bytes(self, n):
        b = self.d[self.p:self.p + n]
        self.p += n
        return b


def rle_decode(buf, h, w):
    counts = struct.unpack_from(">%dH" % h, buf, 0)
    q = 2 * h
    out = bytearray()
    for c in counts:
        row, line, j = buf[q:q + c], bytearray(), 0
        q += c
        while j < len(row):
            n = row[j]
            j += 1
            if n < 128:
                line += row[j:j + n + 1]
                j += n + 1
            elif n > 128:
                line += bytes([row[j]]) * (257 - n)
                j += 1
        out += line[:w].ljust(w, b"\0")
    return bytes(out)


def parse_text(blk):
    """Texte, police et taille d'un bloc TySh."""
    info = {"text": "", "font": None, "size": None}
    m = re.search(rb"Txt TEXT(....)", blk, re.S)
    if m:
        k = struct.unpack(">I", m.group(1))[0]
        info["text"] = blk[m.end():m.end() + 2 * k].decode("utf-16-be", "replace").rstrip("\x00\r")
    yy = struct.unpack(">6d", blk[2:50])[3]
    eng = blk[blk.find(b"EngineData"):]
    fontset = []
    fs = eng.find(b"/FontSet")
    if fs >= 0:
        for f in re.findall(rb"/Name \(\xfe\xff(.*?)\)", eng[fs:fs + 4000], re.S):
            try:
                fontset.append(f.replace(b"\\", b"").decode("utf-16-be"))
            except UnicodeDecodeError:
                fontset.append("?")
    run = eng.find(b"/StyleRun")
    seg = eng[run:] if run >= 0 else eng
    mf = re.search(rb"/Font (\d+)", seg)
    ms = re.search(rb"/FontSize ([\d.]+)", seg)
    if mf and fontset:
        idx = int(mf.group(1))
        info["font"] = fontset[idx] if idx < len(fontset) else fontset[0]
    elif fontset:
        info["font"] = fontset[0]
    if ms:
        info["size"] = round(float(ms.group(1)) * yy, 1)
    return info


def parse_psd(path):
    d = open(path, "rb").read()
    r = Reader(d)
    sig, ver = r.read("4sH")
    if sig != b"8BPS" or ver != 1:
        raise SystemExit("Fichier PSD non reconnu : %s" % path)
    r.p += 6
    _ch, h, w, depth, mode = r.read("HIIHH")
    if depth != 8 or mode != 3:
        raise SystemExit("PSD attendu en RVB 8 bits (profondeur %d, mode %d)" % (depth, mode))
    for _section in ("couleur", "ressources"):
        n_bytes = r.read("I")
        r.p += n_bytes
    _lm = r.read("I")
    _li = r.read("I")
    n = abs(r.read("h"))
    layers = []
    for _ in range(n):
        t, l, b, rr = r.read("iiii")
        nch = r.read("H")
        chans = [r.read("hI") for _ in range(nch)]
        r.p += 8
        opac, _clip, flags, _f = r.read("BBBB")
        exl = r.read("I")
        end = r.p + exl
        for _section in ("masque", "fusion"):
            n_bytes = r.read("I")
            r.p += n_bytes
        nl = d[r.p]
        name = d[r.p + 1:r.p + 1 + nl].decode("latin-1")
        r.p += ((nl + 1 + 3) // 4) * 4
        kind, text = "pixel", None
        while r.p < end:
            _s, key, ln = r.read("4s4sI")
            blk = d[r.p:r.p + ln]
            if key in (b"lsct", b"lsdk"):
                sec = struct.unpack(">I", blk[:4])[0]
                kind = {1: "group", 2: "group", 3: "end"}.get(sec, kind)
            elif key == b"luni":
                k = struct.unpack(">I", blk[:4])[0]
                name = blk[4:4 + 2 * k].decode("utf-16-be", "replace").rstrip("\x00")
            elif key == b"TySh":
                kind, text = "text", parse_text(blk)
            r.p += ln
        r.p = end
        layers.append({"name": name, "kind": kind, "box": (l, t, rr, b), "opacity": opac,
                       "hidden": bool(flags & 2), "chans": chans, "text": text})
    # Données des canaux.
    for L in layers:
        l, t, rr, b = L["box"]
        lw, lh = rr - l, b - t
        px = {}
        for cid, ln in L["chans"]:
            comp = struct.unpack_from(">H", d, r.p)[0]
            raw = d[r.p + 2:r.p + ln]
            r.p += ln
            if lw <= 0 or lh <= 0:
                continue
            if comp == 0:
                px[cid] = raw[:lw * lh]
            elif comp == 1:
                px[cid] = rle_decode(raw, lh, lw)
        L["px"] = px
    return w, h, layers


def build_tree(layers):
    """Photoshop range les calques de bas en haut ; on reconstruit l'arbre."""
    root = {"name": "", "kind": "group", "children": [], "hidden": False}
    stack = [root]
    for L in layers:  # du bas vers le haut
        if L["kind"] == "end":
            g = {"name": "", "kind": "group", "children": [], "hidden": False, "pending": True}
            stack[-1]["children"].append(g)
            stack.append(g)
        elif L["kind"] == "group":
            g = stack.pop()
            g.update({k: L[k] for k in ("name", "hidden", "opacity", "box")})
            g.pop("pending", None)
        else:
            stack[-1]["children"].append(dict(L))
    # Ordre d'affichage du haut vers le bas pour la lecture humaine.
    def rev(node):
        if node["kind"] == "group":
            node["children"].reverse()
            for c in node["children"]:
                rev(c)
    rev(root)
    return root


# ---------------------------------------------------------------- analyse

def dominant_color(L):
    px = L["px"]
    if 0 not in px or 1 not in px or 2 not in px:
        return None
    a = px.get(-1)
    cnt = Counter()
    for k in range(len(px[0])):
        if a is None or a[k] > 200:
            cnt[(px[0][k], px[1][k], px[2][k])] += 1
    if not cnt:
        return None
    (rgb, _), = cnt.most_common(1)
    return "%02X%02X%02X" % rgb


def ink_box(L):
    """Boîte des pixels visibles (alpha > 64), en coordonnées écran."""
    l, t, r, b = L["box"]
    w, h = r - l, b - t
    a = L["px"].get(-1)
    if a is None or w <= 0 or h <= 0:
        return L["box"]
    xs, ys = [], []
    for y in range(h):
        row = a[y * w:(y + 1) * w]
        hit = [x for x in range(w) if row[x] > 64]
        if hit:
            xs += (hit[0], hit[-1])
            ys.append(y)
    if not xs:
        return L["box"]
    return (l + min(xs), t + min(ys), l + max(xs) + 1, t + max(ys) + 1)


def ident(s):
    s = re.sub(r"[^0-9a-zA-Z]+", "_", s).strip("_").lower()
    if not s:
        s = "unnamed"
    if s[0].isdigit():
        s = "n_" + s
    return s


def screens_of(root):
    out = []
    for top in root["children"]:
        if top["kind"] != "group":
            continue
        kids = top["children"]
        if kids and all(k["kind"] == "group" for k in kids):
            for k in kids:
                out.append((top["name"] + " - " + k["name"], k))
        else:
            out.append((top["name"], top))
    return out


def leaves(node, path=()):
    for c in node["children"]:
        if c["kind"] == "group":
            yield from leaves(c, path + (c["name"],))
        else:
            yield path, c


def role_of(path, L):
    if L["kind"] == "text" and path:
        fam = FONT_MAP.get(L["text"]["font"] or "", (None,))[0]
        if fam == "digit":
            return "value"
        if L["text"]["text"].strip().lower() == path[-1].strip().lower():
            return "label"
        return "unit"
    return ident(L["name"])


# ----------------------------------------------------------------- export PNG

def composite(w, h, background, node):
    canvas = bytearray(w * h * 3)

    def paint(L):
        px = L["px"]
        if 0 not in px:
            return
        l, t, r, b = L["box"]
        lw = r - l
        a = px.get(-1)
        op = L.get("opacity", 255) / 255.0
        for y in range(max(0, t), min(h, b)):
            for x in range(max(0, l), min(w, r)):
                k = (y - t) * lw + (x - l)
                alpha = (a[k] / 255.0 if a is not None else 1.0) * op
                if alpha <= 0:
                    continue
                o = (y * w + x) * 3
                for c in range(3):
                    canvas[o + c] = int(px[c][k] * alpha + canvas[o + c] * (1 - alpha) + 0.5)

    if background is not None:
        paint(background)

    def walk(n):
        for c in reversed(n["children"]):  # du bas vers le haut
            if c.get("hidden") and c is not node:
                continue
            if c["kind"] == "group":
                walk(c)
            else:
                paint(c)

    walk(node)
    return canvas


def write_png(path, w, h, rgb):
    raw = b"".join(b"\0" + bytes(rgb[y * w * 3:(y + 1) * w * 3]) for y in range(h))

    def chunk(tag, data):
        c = struct.pack(">I", len(data)) + tag + data
        return c + struct.pack(">I", zlib.crc32(tag + data) & 0xFFFFFFFF)

    png = b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", struct.pack(">IIBBBBB", w, h, 8, 2, 0, 0, 0))
    png += chunk(b"IDAT", zlib.compress(raw, 9)) + chunk(b"IEND", b"")
    with open(path, "wb") as f:
        f.write(png)



# ------------------------------------------------------------------ icônes A8

def icon_name(layer_name):
    n = layer_name.lower()
    for pre in ("icone-", "icone_", "icon-", "icon_"):
        if n.startswith(pre):
            n = n[len(pre):]
    for suf in ("-off", "-on", "_off", "_on"):
        if n.endswith(suf):
            n = n[:-len(suf)]
    return "icon_" + ident(n)


def box_blur(alpha, w, h, r):
    """Flou boîte séparable, deux passes (proche d'un flou gaussien)."""
    def blur_1d(src, n, stride, count, step):
        out = [0] * len(src)
        for c in range(count):
            base = c * stride
            acc = 0
            win = [0] * n
            vals = [src[base + i * step] for i in range(n)]
            for i in range(n):
                lo, hi = max(0, i - r), min(n - 1, i + r)
                win[i] = sum(vals[lo:hi + 1]) // (2 * r + 1)
            for i in range(n):
                out[base + i * step] = win[i]
        return out
    a = list(alpha)
    for _ in range(2):
        a = blur_1d(a, w, w, h, 1)   # horizontal : une ligne par « count »
        a = blur_1d(a, h, 1, w, w)   # vertical : une colonne par « count »
    return a


def write_icons(icons):
    os.makedirs(OUT_ICONS, exist_ok=True)
    c_lines = [
        "// Généré par tools/psd_export.py depuis resources/Screens.psd : ne pas modifier à la main.",
        '#include "psd_icons.h"',
        "",
    ]
    h_lines = [
        "// Généré par tools/psd_export.py depuis resources/Screens.psd : ne pas modifier à la main.",
        "// Masques A8 des icônes (teinte via image_recolor) et halos flous, décalés de -GLOW_PAD.",
        "#pragma once",
        "",
        '#include "lvgl.h"',
        "",
        "#ifdef __cplusplus",
        'extern "C" {',
        "#endif",
        "",
        "#define PSD_ICON_GLOW_PAD %d" % GLOW_PAD,
        "",
    ]

    def emit(name, w, h, data):
        c_lines.append("static const uint8_t %s_map[] = {" % name)
        for i in range(0, len(data), 24):
            c_lines.append("    " + ", ".join("0x%02x" % v for v in data[i:i + 24]) + ",")
        c_lines.append("};")
        c_lines.append("const lv_image_dsc_t %s = {" % name)
        c_lines.append("    .header = {.magic = LV_IMAGE_HEADER_MAGIC, .cf = LV_COLOR_FORMAT_A8, .flags = 0,")
        c_lines.append("               .w = %d, .h = %d, .stride = %d, .reserved_2 = 0}," % (w, h, w))
        c_lines.append("    .data_size = %d," % len(data))
        c_lines.append("    .data = %s_map," % name)
        c_lines.append("    .reserved = NULL,")
        c_lines.append("    .reserved_2 = NULL,")
        c_lines.append("};")
        c_lines.append("")
        h_lines.append("extern const lv_image_dsc_t %s;" % name)

    for name, L in icons.items():
        l, t, r, b = L["box"]
        w, h = r - l, b - t
        alpha = L["px"].get(-1) or bytes([255]) * (w * h)
        # Icône dessinée avec son halo dans le PSD (beaucoup de pixels pâles) : on ne garde
        # que le cœur, le firmware ajoute son propre halo sous l'icône active.
        faint = sum(1 for a in alpha if 0 < a < 128)
        solid = sum(1 for a in alpha if a >= 128)
        if faint > solid:
            alpha = bytes(max(0, min(255, (a - 128) * 2)) for a in alpha)
            print("  %s : halo du PSD retiré (cœur seul)" % name)
        emit(name, w, h, bytes(alpha))
        gw, gh = w + 2 * GLOW_PAD, h + 2 * GLOW_PAD
        padded = [0] * (gw * gh)
        for y in range(h):
            for x in range(w):
                padded[(y + GLOW_PAD) * gw + x + GLOW_PAD] = alpha[y * w + x]
        glow = box_blur(padded, gw, gh, GLOW_RADIUS)
        peak = max(glow) or 1
        emit(name + "_glow", gw, gh, bytes(min(255, v * 255 // peak) for v in glow))

    h_lines += ["", "#ifdef __cplusplus", "}", "#endif", ""]
    for fname, lines in (("psd_icons.c", c_lines), ("psd_icons.h", h_lines)):
        with open(os.path.join(OUT_ICONS, fname), "w", encoding="utf-8", newline="\n") as f:
            f.write("\n".join(lines))


# -------------------------------------------------------------- design_tokens.h

def write_tokens(screens, used_fonts):
    lines = [
        "// Généré par tools/psd_export.py depuis resources/Screens.psd : ne pas modifier à la main.",
        "// Boîtes (x, y, largeur, hauteur) en px écran : pixels visibles pour un texte, calque entier sinon.",
        "#pragma once",
        "",
        "#include <cstdint>",
        "",
        "namespace ui::tokens {",
        "",
        "enum class Family : uint8_t { None, Digit, Hemi };",
        "",
        "struct Token {",
        "  int16_t x, y, w, h;",
        "  uint32_t color;     // 0xRRGGBB",
        "  Family family;",
        "  int16_t size;       // taille de police dans le PSD (px), 0 si pas de texte",
        "  const char* text;   // texte de la maquette, \"\" si pas de texte",
        "};",
        "",
        "constexpr uint32_t kBackground = 0x000000;",
        "",
    ]
    for title, node, items in screens:
        if not items:
            continue
        lines.append("// %s" % title)
        lines.append("namespace %s {" % ident(title.split(" - ")[-1]))
        groups = {}
        for path, L, tok in items:
            groups.setdefault(path, []).append((L, tok))
        for path, entries in groups.items():
            if path:
                lines.append("namespace %s {" % ident(path[-1]))
            seen = Counter()
            for L, tok in entries:
                name = tok["name"]
                seen[name] += 1
                if seen[name] > 1:
                    name = "%s_%d" % (name, seen[name])
                fam = {"digit": "Family::Digit", "hemi": "Family::Hemi"}.get(tok["family"], "Family::None")
                text = tok["text"].replace("\\", "\\\\").replace('"', '\\"')
                lines.append("constexpr Token %s{%d, %d, %d, %d, 0x%s, %s, %d, \"%s\"};" % (
                    name, tok["x"], tok["y"], tok["w"], tok["h"], tok["color"] or "FFFFFF", fam,
                    int(round(tok["size"] or 0)), text))
            if path:
                lines.append("}  // namespace %s" % ident(path[-1]))
        lines.append("}  // namespace %s" % ident(title.split(" - ")[-1]))
        lines.append("")
    lines.append("}  // namespace ui::tokens")
    lines.append("")
    os.makedirs(os.path.dirname(OUT_H), exist_ok=True)
    with open(OUT_H, "w", encoding="utf-8", newline="\n") as f:
        f.write("\n".join(lines))


# ------------------------------------------------------------------------ main

def main():
    w, h, layers = parse_psd(PSD)
    root = build_tree(layers)
    background = next((c for c in root["children"] if c["kind"] != "group"), None)
    print("PSD %dx%d, %d calques" % (w, h, len(layers)))

    os.makedirs(OUT_PNG, exist_ok=True)
    used_fonts = Counter()
    screens = []
    for title, node in screens_of(root):
        items = []
        for path, L in leaves(node):
            tok = {"name": role_of(path, L), "color": dominant_color(L), "family": None,
                   "size": 0, "text": ""}
            # Texte : boîte des pixels visibles (alignement fin). Image : boîte du calque, qui est
            # aussi celle de l'image exportée.
            x0, y0, x1, y1 = ink_box(L) if L["kind"] == "text" else L["box"]
            tok.update(x=x0, y=y0, w=x1 - x0, h=y1 - y0)
            if L["kind"] == "text":
                font = L["text"]["font"] or "?"
                used_fonts[font] += 1
                tok["family"] = FONT_MAP.get(font, (None,))[0]
                tok["size"] = L["text"]["size"] or 0
                tok["text"] = L["text"]["text"]
            items.append((path, L, tok))
        state = " (masqué)" if node.get("hidden") else ""
        print("\n[%s]%s %s" % (title, state, "" if items else "vide, non exporté"))
        for path, L, tok in items:
            print("  %-28s %-10s (%3d,%3d) %3dx%-3d #%s %s %s" % (
                "/".join(path + (L["name"],))[:28], tok["name"], tok["x"], tok["y"], tok["w"],
                tok["h"], tok["color"], L["text"]["font"] if L["kind"] == "text" else "",
                ("%gpx" % tok["size"]) if tok["size"] else ""))
        if items:
            png = os.path.join(OUT_PNG, ident(title) + ".png")
            write_png(png, w, h, composite(w, h, background, node))
        screens.append((title, node, items))

    write_tokens(screens, used_fonts)
    icons = {}
    for _title, _node, items in screens:
        for _path, L, _tok in items:
            if L["kind"] == "pixel" and L["name"].lower().startswith("icon"):
                icons.setdefault(icon_name(L["name"]), L)
    write_icons(icons)
    print("Icônes    : %s" % ", ".join(sorted(icons)) if icons else "Icônes    : aucune")
    print("\nPolices du PSD :")
    files = {f.lower() for _, _, fs in os.walk(FONTS_DIR) for f in fs}
    missing = False
    for font, n in used_fonts.most_common():
        fam, expected = FONT_MAP.get(font, (None, []))
        ok = any(e.lower() in files for e in expected)
        note = ""
        if font == "14SegmentLED":
            note = " (erreur du PSD : remplacée par Digit)"
        if fam is None:
            note = " (inconnue : à ajouter dans FONT_MAP)"
        print("  %-18s %2d calque(s) -> %s%s%s" % (font, n, fam or "?", "" if ok else " MANQUANTE", note))
        missing |= not ok
    print("\nMaquettes : %s\nJetons    : %s" % (OUT_PNG, OUT_H))
    return 1 if missing else 0


if __name__ == "__main__":
    sys.exit(main())
