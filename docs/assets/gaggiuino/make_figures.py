#!/usr/bin/env python3
"""Generate the README figures (light and dark SVG) for the Gaggiuino port.

    python3 docs/assets/gaggiuino/make_figures.py

Reads first-shot.csv next to this script and writes first-shot-{light,dark}.svg and
how-it-connects-{light,dark}.svg. Standard library only.
"""
import csv
import os
from xml.sax.saxutils import escape

HERE = os.path.dirname(os.path.abspath(__file__))
FONT = "-apple-system, BlinkMacSystemFont, 'Segoe UI', Helvetica, Arial, sans-serif"

THEMES = {
    "light": dict(surface="#ffffff", border="#d0d7de", text="#1f2328", text2="#59636e", grid="#e6e8eb",
                  band="#f6f8fa", s1="#257de0", s2="#f47230", box="#f6f8fa", accent="#257de0"),
    "dark": dict(surface="#0d1117", border="#30363d", text="#e6edf3", text2="#9198a1", grid="#21262d",
                 band="#161b22", s1="#338ced", s2="#e76624", box="#161b22", accent="#338ced"),
}


def text(x, y, s, c, size=13, anchor="start", weight=400):
    return (f'<text x="{x:.1f}" y="{y:.1f}" fill="{c}" font-size="{size}" font-weight="{weight}" '
            f'text-anchor="{anchor}">{escape(s)}</text>')


def load_shot():
    rows, phases = [], []
    with open(os.path.join(HERE, "first-shot.csv")) as f:
        for line in f:
            if line.startswith("# phases:"):
                for part in line.split(":", 1)[1].split(";"):
                    t, name = part.strip().split("s ", 1)
                    phases.append((float(t), name))
        f.seek(0)
        for r in csv.DictReader(l for l in f if not l.startswith("#")):
            rows.append({k: float(v) for k, v in r.items()})
    return rows, phases


def shot_svg(th):
    rows, phases = load_shot()
    W, H = 860, 430
    L, R = 64, 40
    tmax = 46.0
    x = lambda t: L + (W - L - R) * t / tmax
    # panel 1: pressure, panel 2: weight
    p_top, p_h, p_max = 104, 170, 12.0
    w_top, w_h, w_max = 318, 70, 40.0
    yp = lambda v: p_top + p_h * (1 - min(v, p_max) / p_max)
    yw = lambda v: w_top + w_h * (1 - min(v, w_max) / w_max)

    o = [f'<svg xmlns="http://www.w3.org/2000/svg" width="{W}" height="{H}" viewBox="0 0 {W} {H}" '
         f'font-family="{FONT}">',
         f'<rect x="0.5" y="0.5" width="{W-1}" height="{H-1}" rx="12" fill="{th["surface"]}" stroke="{th["border"]}"/>',
         text(L - 40, 36, "First espresso on this port: pressure and weight over 44.7 s", th["text"], 18, weight=600),
         text(L - 40, 60, "Gaggia Classic Pro, 230 V · upstream profile “Adaptive v3” · 35.8 g out · "
              "pressure from the transducer’s nominal curve, not checked against a gauge", th["text2"], 12)]

    # phase bands (Compressing lasted 0.5 s; it is drawn with Dripping)
    merged = [(t, n) for t, n in phases if n != "Compressing"]
    merged[0] = (0.0, merged[0][1])
    bounds = [t for t, _ in merged] + [rows[-1]["time_s"]]
    for i, (t0, name) in enumerate(merged):
        t1 = bounds[i + 1]
        if i % 2 == 0:
            o.append(f'<rect x="{x(t0):.1f}" y="{p_top - 22}" width="{x(t1) - x(t0):.1f}" '
                     f'height="{w_top + w_h - p_top + 22}" fill="{th["band"]}"/>')
        o.append(text((x(t0) + x(t1)) / 2, p_top - 8, name, th["text2"], 11, "middle"))

    # pressure grid + axis
    for v in (0, 3, 6, 9, 12):
        o.append(f'<line x1="{L}" x2="{W - R}" y1="{yp(v):.1f}" y2="{yp(v):.1f}" stroke="{th["grid"]}"/>')
        o.append(text(L - 8, yp(v) + 4, f"{v}", th["text2"], 11, "end"))
    o.append(text(L - 40, p_top + p_h / 2, "bar", th["text2"], 11))

    # target pressure: dashed, only where the profile sets one
    seg = []
    for r in rows:
        if r["target_bar"] > 0:
            seg.append(f'{x(r["time_s"]):.1f},{yp(r["target_bar"]):.1f}')
        elif seg:
            o.append(f'<polyline points="{" ".join(seg)}" fill="none" stroke="{th["text2"]}" '
                     f'stroke-width="1.5" stroke-dasharray="5 4"/>')
            seg = []
    pts = " ".join(f'{x(r["time_s"]):.1f},{yp(r["pressure_bar"]):.1f}' for r in rows)
    o.append(f'<polyline points="{pts}" fill="none" stroke="{th["s1"]}" stroke-width="2" '
             f'stroke-linejoin="round" stroke-linecap="round"/>')
    # legend for the pressure panel
    lx, ly = W - R - 250, p_top + 14
    o.append(f'<line x1="{lx}" x2="{lx + 22}" y1="{ly}" y2="{ly}" stroke="{th["s1"]}" stroke-width="2"/>')
    o.append(text(lx + 28, ly + 4, "Measured pressure", th["text"], 12))
    o.append(f'<line x1="{lx + 150}" x2="{lx + 172}" y1="{ly}" y2="{ly}" stroke="{th["text2"]}" '
             f'stroke-width="1.5" stroke-dasharray="5 4"/>')
    o.append(text(lx + 178, ly + 4, "Target", th["text"], 12))
    o.append(text(x(30), yp(8.6) + 22, "8.6 bar target held at 8.2–8.9 bar", th["text2"], 11, "middle"))

    # weight panel
    for v in (0, 20, 40):
        o.append(f'<line x1="{L}" x2="{W - R}" y1="{yw(v):.1f}" y2="{yw(v):.1f}" stroke="{th["grid"]}"/>')
        o.append(text(L - 8, yw(v) + 4, f"{v}", th["text2"], 11, "end"))
    o.append(text(L - 40, w_top + w_h / 2 + 4, "g", th["text2"], 11))
    pts = " ".join(f'{x(r["time_s"]):.1f},{yw(r["weight_g"]):.1f}' for r in rows)
    o.append(f'<polyline points="{pts}" fill="none" stroke="{th["s2"]}" stroke-width="2" '
             f'stroke-linejoin="round" stroke-linecap="round"/>')
    last = rows[-1]
    o.append(f'<circle cx="{x(last["time_s"]):.1f}" cy="{yw(last["weight_g"]):.1f}" r="4" fill="{th["s2"]}" '
             f'stroke="{th["surface"]}" stroke-width="2"/>')
    o.append(text(x(last["time_s"]) - 8, yw(last["weight_g"]) - 8, f'{last["weight_g"]:.1f} g in the cup',
                  th["text"], 12, "end"))

    # time axis
    for t in range(0, 45, 10):
        o.append(text(x(t), w_top + w_h + 20, f"{t} s", th["text2"], 11, "middle"))
    o.append("</svg>")
    return "\n".join(o)


def box(o, th, x0, y0, w, h, title, lines, strong=False):
    o.append(f'<rect x="{x0}" y="{y0}" width="{w}" height="{h}" rx="10" fill="{th["box"]}" '
             f'stroke="{th["accent"] if strong else th["border"]}" stroke-width="{2 if strong else 1}"/>')
    o.append(text(x0 + w / 2, y0 + 28, title, th["text"], 14, "middle", 600))
    for i, s in enumerate(lines):
        o.append(text(x0 + w / 2, y0 + 52 + 19 * i, s, th["text2"], 12, "middle"))


def arrow(o, th, x1, x2, y, label, sub=None):
    o.append(f'<line x1="{x1 + 6}" x2="{x2 - 6}" y1="{y}" y2="{y}" stroke="{th["text2"]}" stroke-width="1.5"/>')
    for xa, d in ((x1 + 6, 1), (x2 - 6, -1)):
        o.append(f'<path d="M{xa},{y} l{8 * d},-5 l0,10 z" fill="{th["text2"]}"/>')
    o.append(text((x1 + x2) / 2, y - 10, label, th["text"], 12, "middle", 600))
    if sub:
        o.append(text((x1 + x2) / 2, y + 20, sub, th["text2"], 11, "middle"))


def connect_svg(th):
    W, H = 860, 300
    o = [f'<svg xmlns="http://www.w3.org/2000/svg" width="{W}" height="{H}" viewBox="0 0 {W} {H}" '
         f'font-family="{FONT}">',
         f'<rect x="0.5" y="0.5" width="{W-1}" height="{H-1}" rx="12" fill="{th["surface"]}" stroke="{th["border"]}"/>',
         text(W / 2, 38, "Your Gaggiuino hardware stays as it is: only the firmware changes", th["text"], 18, "middle", 600)]
    y0, h, w = 76, 150, 196
    xs = [24, 332, 640]
    box(o, th, xs[0], y0, w, h, "Your machine",
        ["Boiler · pump · solenoid", "Thermocouple", "Pressure transducer", "Brew and steam switches"])
    box(o, th, xs[1], y0, w, h, "Gaggiuino PCB v3.0",
        ["STM32U585 Black Pill", "GaggiMate controller", "PID · pump phase control", "safe-off · watchdog"], True)
    box(o, th, xs[2], y0, w, h, "Sunton 8048S043C",
        ["ESP32-S3 · 4.3″ touch", "GaggiMate display", "profiles · shot history", "web UI · Bluetooth scale"], True)
    arrow(o, th, xs[0] + w, xs[1], y0 + h / 2, "original wiring", "unchanged")
    arrow(o, th, xs[1] + w, xs[2], y0 + h / 2, "original cable", "unchanged")
    o.append(text(xs[2] + w / 2, y0 + h + 34, "Wi-Fi: phone or browser,", th["text2"], 12, "middle"))
    o.append(text(xs[2] + w / 2, y0 + h + 52, "controller log and updates", th["text2"], 12, "middle"))
    o.append(f'<line x1="{xs[2] + w / 2}" x2="{xs[2] + w / 2}" y1="{y0 + h + 4}" y2="{y0 + h + 18}" '
             f'stroke="{th["text2"]}" stroke-width="1.5" stroke-dasharray="3 3"/>')
    lx = xs[0] + 16
    o.append(f'<rect x="{lx}" y="{y0 + h + 22}" width="14" height="14" rx="3" fill="{th["box"]}" '
             f'stroke="{th["border"]}"/>')
    o.append(text(lx + 22, y0 + h + 34, "untouched", th["text2"], 12))
    o.append(f'<rect x="{lx + 110}" y="{y0 + h + 22}" width="14" height="14" rx="3" fill="{th["box"]}" '
             f'stroke="{th["accent"]}" stroke-width="2"/>')
    o.append(text(lx + 132, y0 + h + 34, "reflashed over USB once, then updated over Wi-Fi", th["text2"], 12))
    o.append("</svg>")
    return "\n".join(o)


if __name__ == "__main__":
    for mode, th in THEMES.items():
        for name, fn in (("first-shot", shot_svg), ("how-it-connects", connect_svg)):
            with open(os.path.join(HERE, f"{name}-{mode}.svg"), "w") as f:
                f.write(fn(th) + "\n")
