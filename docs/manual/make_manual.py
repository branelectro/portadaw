#!/usr/bin/env python3
"""Builds docs/PORTADAW 414 MKII Operation Manual.pdf (Linux app), or with --browser
docs/PORTADAW 414 MKII Browser Manual.pdf (the version that runs in a web page).

Needs reportlab, Pillow, the URW base35 fonts and a built app (for the panel
pictures).  Run:  python3 docs/manual/make_manual.py
"""
import os
import random
import struct
import subprocess
import sys
import tempfile

from PIL import Image, ImageEnhance, ImageOps
from reportlab.lib.colors import HexColor
from reportlab.lib.enums import TA_JUSTIFY
from reportlab.lib.styles import ParagraphStyle
from reportlab.lib.utils import ImageReader
from reportlab.pdfbase import pdfmetrics
from reportlab.platypus import (BaseDocTemplate, CondPageBreak, Flowable, Frame, KeepTogether,
                                NextPageTemplate, PageBreak, PageTemplate, Paragraph, Preformatted, Spacer,
                                Table, TableStyle)
from reportlab.platypus.tableofcontents import TableOfContents

ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
BROWSER = "--browser" in sys.argv          # the edition for the browser version
OUT = os.path.join(ROOT, "docs", "PORTADAW 414 MKII " + ("Browser Manual" if BROWSER else "Operation Manual") + ".pdf")
TMP = tempfile.mkdtemp(prefix="p414-manual-")

PAGE = (516, 729)
WIDE = (729, 516)
PAPER = HexColor("#f3ecd9")
INK = HexColor("#1d1b18")
RED = HexColor("#a8331f")
NAVY = HexColor("#24395c")
TINT = HexColor("#e6ddc4")


# ------------------------------------------------------------------ fonts ----
def pfa_to_pfb(src, dst):
    data = open(src, "rb").read()
    cut = data.index(b"eexec") + 5
    while data[cut:cut + 1] in (b"\r", b"\n", b" "):
        cut += 1
    end = data.rindex(b"cleartomark")
    body = data[cut:end]
    z = body.rindex(b"0" * 64)
    while z > 0 and body[z - 1:z] in (b"0", b"\n", b"\r"):
        z -= 1
    joined = b"".join(body[:z].split())
    hexed = all(c in b"0123456789abcdefABCDEF" for c in joined[:64])
    binary = bytes.fromhex(joined.decode()) if hexed else body[:z]
    tail = body[z:] + data[end:]
    with open(dst, "wb") as f:
        for kind, chunk in ((1, data[:cut]), (2, binary), (1, tail)):
            f.write(struct.pack("<BBI", 128, kind, len(chunk)) + chunk)
        f.write(b"\x80\x03")


def font(name):
    base = "/usr/share/fonts/urw-base35/" + name
    pfb = os.path.join(TMP, name + ".pfb")
    pfa_to_pfb(base + ".t1", pfb)
    face = pdfmetrics.EmbeddedType1Face(base + ".afm", pfb)
    pdfmetrics.registerTypeFace(face)
    pdfmetrics.registerFont(pdfmetrics.Font(name, face.name, "WinAnsiEncoding"))
    return name


HEAD = font("URWGothic-Demi")
BODY = font("C059-Roman")
BOLD = font("C059-Bold")
ITAL = font("C059-Italic")
COND = font("NimbusSansNarrow-Regular")
CONDB = font("NimbusSansNarrow-Bold")
MONO = font("NimbusMonoPS-Bold")
pdfmetrics.registerFontFamily(BODY, normal=BODY, bold=BOLD, italic=ITAL, boldItalic=BOLD)
pdfmetrics.registerFontFamily(COND, normal=COND, bold=CONDB, italic=COND, boldItalic=CONDB)

# ----------------------------------------------------------------- styles ----
body = ParagraphStyle("body", fontName=BODY, fontSize=8.6, leading=11.4, textColor=INK,
                      spaceAfter=5, alignment=TA_JUSTIFY, hyphenationLang="en_US")
small = ParagraphStyle("small", parent=body, fontName=COND, fontSize=8.4, leading=10, spaceAfter=0, alignment=0)
h1 = ParagraphStyle("h1", fontName=HEAD, fontSize=15, leading=17, textColor=INK, spaceAfter=3)
h2 = ParagraphStyle("h2", fontName=HEAD, fontSize=10.5, leading=13, textColor=RED, spaceBefore=6, spaceAfter=3)
h3 = ParagraphStyle("h3", fontName=CONDB, fontSize=9.6, leading=11.5, textColor=INK, spaceBefore=3, spaceAfter=2)
bullet = ParagraphStyle("bullet", parent=body, leftIndent=10, bulletIndent=1, spaceAfter=2.5, alignment=0)


def P(t, s=body):
    return Paragraph(t, s)


def bullets(*items):
    return [Paragraph(i, bullet, bulletText="•") for i in items]


class Rule(Flowable):
    def __init__(self, thick=2.4, color=INK, gap=5):
        super().__init__()
        self.thick, self.color, self.gap = thick, color, gap

    def wrap(self, w, h):
        self.width = w
        return w, self.thick + self.gap

    def draw(self):
        self.canv.setFillColor(self.color)
        self.canv.rect(0, self.gap, self.width, self.thick, stroke=0, fill=1)


section_no = [0]


def chapter(title, newpage=True):
    section_no[0] += 1
    p = Paragraph(title.upper(), h1)
    p.toc = (0, title, section_no[0])
    return ([PageBreak()] if newpage else [CondPageBreak(160), Spacer(1, 8)]) + [p, Rule()]


def sub(title):
    p = Paragraph(title, h2)
    p.toc = (1, title, None)
    return p


def step_list(*items, start=1):
    """Numbered steps with black square numbers."""
    out = []
    for n, text in enumerate(items, start):
        t = Table([[StepNo(n), Paragraph(text, ParagraphStyle("s", parent=body, spaceAfter=0, alignment=0))]],
                  colWidths=[18, None])
        t.setStyle(TableStyle([("VALIGN", (0, 0), (-1, -1), "TOP"), ("LEFTPADDING", (0, 0), (-1, -1), 0),
                               ("RIGHTPADDING", (0, 0), (-1, -1), 0), ("TOPPADDING", (0, 0), (-1, -1), 1.5),
                               ("BOTTOMPADDING", (0, 0), (-1, -1), 2.5)]))
        out.append(t)
    return out


class StepNo(Flowable):
    def __init__(self, n):
        super().__init__()
        self.n = n

    def wrap(self, w, h):
        return 13, 11

    def draw(self):
        c = self.canv
        c.setFillColor(INK)
        c.rect(0, 0, 12, 11, stroke=0, fill=1)
        c.setFillColor(PAPER)
        c.setFont(CONDB, 8.5)
        c.drawCentredString(6, 2.6, str(self.n))


def boxed(label, text, color=INK):
    head = Paragraph(label, ParagraphStyle("bh", fontName=HEAD, fontSize=8.4, textColor=PAPER, leading=10))
    t = Table([[head], [Paragraph(text, ParagraphStyle("bt", parent=body, spaceAfter=0, alignment=0))]], colWidths=["100%"])
    t.setStyle(TableStyle([("BACKGROUND", (0, 0), (-1, 0), color), ("BOX", (0, 0), (-1, -1), 1, color),
                           ("LEFTPADDING", (0, 0), (-1, -1), 5), ("RIGHTPADDING", (0, 0), (-1, -1), 5),
                           ("TOPPADDING", (0, 0), (-1, -1), 2.5), ("BOTTOMPADDING", (0, 0), (-1, -1), 4)]))
    return KeepTogether([Spacer(1, 3), t, Spacer(1, 7)])


def CMD(*lines):
    """Something to type in a terminal."""
    style = ParagraphStyle("cmd", fontName=MONO, fontSize=7.4, leading=9.6, textColor=INK)
    t = Table([[Preformatted("\n".join(lines), style)]], colWidths=["100%"])
    t.setStyle(TableStyle([("BACKGROUND", (0, 0), (-1, -1), TINT), ("LINEBEFORE", (0, 0), (0, -1), 2.4, INK),
                           ("LEFTPADDING", (0, 0), (-1, -1), 7), ("TOPPADDING", (0, 0), (-1, -1), 3),
                           ("BOTTOMPADDING", (0, 0), (-1, -1), 5)]))
    return KeepTogether([t, Spacer(1, 6)])


def NOTE(t):
    return boxed("NOTE", t, NAVY)


def CAUTION(t):
    return boxed("CAUTION", t, RED)


def grid(rows, widths, head=True):
    data = [[Paragraph(c, small) for c in r] for r in rows]
    t = Table(data, colWidths=widths, repeatRows=1 if head else 0)
    st = [("VALIGN", (0, 0), (-1, -1), "TOP"), ("LINEBELOW", (0, 0), (-1, -1), 0.4, INK),
          ("LEFTPADDING", (0, 0), (-1, -1), 3), ("RIGHTPADDING", (0, 0), (-1, -1), 3),
          ("TOPPADDING", (0, 0), (-1, -1), 2), ("BOTTOMPADDING", (0, 0), (-1, -1), 3.5)]
    if head:
        st += [("BACKGROUND", (0, 0), (-1, 0), TINT), ("LINEABOVE", (0, 0), (-1, 0), 1.6, INK)]
    else:
        st += [("LINEABOVE", (0, 0), (-1, 0), 1.6, INK)]
    t.setStyle(TableStyle(st))
    return t


class Draw(Flowable):
    """A drawing made with a function(canvas, width, height)."""

    def __init__(self, height, fn, caption=None):
        super().__init__()
        self.h, self.fn, self.caption = height, fn, caption

    def wrap(self, w, h):
        self.width = w
        self.height = self.h + (14 if self.caption else 4)
        return w, self.height

    def draw(self):
        c = self.canv
        c.saveState()
        c.translate(0, 12 if self.caption else 2)
        self.fn(c, self.width, self.h)
        c.restoreState()
        if self.caption:
            c.setFont(ITAL, 7.4)
            c.setFillColor(INK)
            c.drawCentredString(self.width / 2, 2, self.caption)


# --------------------------------------------------------------- pictures ----
def panel_image():
    shot = os.path.join(TMP, "panel.png")
    subprocess.run([os.path.join(ROOT, "build", "portadaw414"), "--screenshot", shot, "--no-version"], check=True,
                   env=dict(os.environ, HOME=tempfile.mkdtemp(prefix="p414-home-")))
    im = Image.open(shot).convert("RGB")
    g = ImageEnhance.Contrast(ImageOps.grayscale(im)).enhance(1.12)
    g = ImageOps.colorize(g, black="#171a22", white="#f6f0de", mid="#77808c")
    return g


PANEL = panel_image()


VX, VY = 108, 362          # panel coordinates of the picture's top-left corner


def crop(x0, y0, x1, y1):
    return PANEL.crop((x0 - VX, y0 - VY, x1 - VX, y1 - VY))


class Figure(Flowable):
    def __init__(self, box, caption, width=None, marks=()):
        super().__init__()
        self.box, self.caption, self.fixed, self.marks = box, caption, width, marks
        self.img = ImageReader(crop(*box))

    def wrap(self, w, h):
        x0, y0, x1, y1 = self.box
        self.w = min(w, self.fixed or w)
        self.h = self.w * (y1 - y0) / (x1 - x0)
        self.avail = w
        return w, self.h + 18

    def draw(self):
        c = self.canv
        x0, y0, x1, y1 = self.box
        left = (self.avail - self.w) / 2
        c.drawImage(self.img, left, 14, self.w, self.h)
        c.setStrokeColor(INK)
        c.setLineWidth(1)
        c.rect(left, 14, self.w, self.h)
        k = self.w / (x1 - x0)
        for label, x, y in self.marks:
            mark(c, left + (x - x0) * k, 14 + (y1 - y) * k, label)
        c.setFont(ITAL, 7.4)
        c.setFillColor(INK)
        c.drawCentredString(self.avail / 2, 3, self.caption)


def mark(c, x, y, label, r=6.2):
    c.setFillColor(RED)
    c.setStrokeColor(PAPER)
    c.setLineWidth(1)
    c.circle(x, y, r, stroke=1, fill=1)
    c.setFillColor(PAPER)
    c.setFont(CONDB, 7.6)
    c.drawCentredString(x, y - 2.6, str(label))


def block(c, x, y, w, h, text, fill=TINT, size=7):
    c.setFillColor(fill)
    c.setStrokeColor(INK)
    c.setLineWidth(0.9)
    c.rect(x, y, w, h, stroke=1, fill=1)
    c.setFillColor(PAPER if fill in (INK, NAVY, RED) else INK)
    c.setFont(CONDB, size)
    lines = text.split("\n")
    for i, t in enumerate(lines):
        c.drawCentredString(x + w / 2, y + h / 2 + (len(lines) - 1) * size * 0.55 - i * size * 1.1 - size * 0.35, t)


def arrow(c, *pts, dash=False):
    import math
    c.setStrokeColor(INK)
    c.setFillColor(INK)
    c.setLineWidth(0.9)
    c.setDash(*((3, 2) if dash else ()))
    for a, b in zip(pts, pts[1:]):
        c.line(*a, *b)
    c.setDash()
    (x0, y0), (x1, y1) = pts[-2], pts[-1]
    a = math.atan2(y1 - y0, x1 - x0)
    p = c.beginPath()
    p.moveTo(x1, y1)
    p.lineTo(x1 - 5 * math.cos(a - 0.45), y1 - 5 * math.sin(a - 0.45))
    p.lineTo(x1 - 5 * math.cos(a + 0.45), y1 - 5 * math.sin(a + 0.45))
    p.close()
    c.drawPath(p, stroke=0, fill=1)


def draw_system(c, w, h):
    block(c, 0, h - 30, w * .3, 26, "MICS &\nINSTRUMENTS")
    block(c, 0, 8, w * .3, 26, "AUDIO\nINTERFACE IN")
    block(c, w * .39, h / 2 - 26, w * .24, 52, "PORTADAW 414\nMIXER +\n4-TRACK", NAVY, 7.5)
    block(c, w * .72, h - 30, w * .28, 26, "HEADPHONES /\nSPEAKERS")
    block(c, w * .72, 8, w * .28, 26, "EXPORTED\nSTEREO FILE")
    arrow(c, (w * .15, h - 30), (w * .15, 34))
    arrow(c, (w * .3, 21), (w * .345, 21), (w * .345, h / 2), (w * .39, h / 2))
    arrow(c, (w * .63, h / 2 + 10), (w * .675, h / 2 + 10), (w * .675, h - 17), (w * .72, h - 17))
    arrow(c, (w * .63, h / 2 - 10), (w * .675, h / 2 - 10), (w * .675, 21), (w * .72, 21))


def draw_tracks(c, w, h):
    c.setFillColor(HexColor("#6b4a38"))
    c.rect(0, 6, w * .84, h - 12, stroke=0, fill=1)
    th = (h - 12) / 4
    c.setFont(CONDB, 7)
    for i in range(4):
        y = 6 + (3 - i) * th
        c.setFillColor(PAPER)
        c.rect(0, y + th - 1, w * .84, 1, stroke=0, fill=1)
        c.drawString(6, y + th / 2 - 3, "TRACK %d" % (i + 1))
        arrow(c, (w * .86, y + th / 2), (w * .99, y + th / 2))


def draw_tabs(c, w, h):
    c.setFillColor(TINT)
    c.setStrokeColor(INK)
    c.roundRect(w / 2 - 70, 2, 140, h - 8, 7, stroke=1, fill=1)
    c.setFillColor(PAPER)
    c.rect(w / 2 - 52, 12, 104, h - 36, stroke=1, fill=1)
    for x in (-28, 28):
        c.circle(w / 2 + x, 12 + (h - 36) / 2, 8, stroke=1, fill=0)
    c.setFillColor(INK)
    for x in (-62, 46):
        c.rect(w / 2 + x, h - 14, 16, 8, stroke=0, fill=1)
    c.setFont(CONDB, 7)
    c.drawString(w / 2 + 74, h - 13, "PROTECT TABS")
    arrow(c, (w / 2 + 72, h - 11), (w / 2 + 64, h - 11))


def draw_flow(c, w, h):
    # one channel strip, left to right, then the buses
    u = w / 432.0
    def B(x, y, bw, bh, t, fill=TINT):
        block(c, x * u, y, bw * u, bh, t, fill, 6.6)
    def A(*pts, dash=False):
        arrow(c, *[(x * u, y) for x, y in pts], dash=dash)
    B(0, 226, 62, 22, "MIC/LINE IN\nor XLR")
    B(72, 226, 36, 22, "TRIM")
    B(0, 194, 62, 22, "GUITAR IN")
    B(72, 194, 36, 22, "G. TRIM")
    B(128, 186, 44, 66, "INPUT\nSELECT", INK)
    B(184, 208, 38, 22, "FADER")
    B(232, 208, 34, 22, "EQ")
    B(280, 208, 34, 22, "PAN")
    B(324, 196, 48, 46, "L / R\nSTEREO\nBUS", NAVY)
    B(384, 208, 48, 22, "MASTER")
    A((62, 237), (72, 237)); A((108, 237), (128, 237)); A((62, 205), (72, 205)); A((108, 205), (128, 205))
    A((172, 219), (184, 219)); A((222, 219), (232, 219)); A((266, 219), (280, 219)); A((314, 219), (324, 219))
    A((372, 219), (384, 219))
    B(384, 162, 48, 22, "LINE OUT")
    A((408, 208), (408, 184))
    B(232, 160, 44, 20, "EFFECT 1")
    A((272, 219), (272, 190), (254, 190), (254, 180))
    B(146, 160, 62, 20, "EFFECT 1 SEND")
    A((232, 170), (208, 170))
    B(324, 140, 48, 34, "MONITOR\nSWITCHES", INK)
    A((348, 196), (348, 174))
    B(324, 100, 48, 22, "PHONES\nMON OUT")
    A((348, 140), (348, 122))
    B(224, 108, 62, 34, "EFFECT 2 /\nTAPE CUE\nknobs")
    A((272, 190), (228, 190), (228, 142))
    A((286, 133), (310, 133), (310, 152), (324, 152))
    B(144, 108, 68, 24, "EFFECT 2 SEND /\nTAPE CUE OUT")
    A((224, 120), (212, 120))
    B(128, 40, 70, 30, "RECORD\nFUNCTION", RED)
    B(212, 44, 52, 22, "BDX\nencode")
    B(278, 36, 60, 38, "4-TRACK\nCASSETTE", INK)
    B(352, 44, 52, 22, "BDX\ndecode")
    A((198, 55), (212, 55)); A((264, 55), (278, 55)); A((338, 55), (352, 55))
    A((278, 219), (278, 148), (116, 148), (116, 62), (128, 62))
    A((420, 162), (420, 16), (150, 16), (150, 40))
    A((404, 55), (414, 55), (414, 90), (136, 90), (136, 186))
    A((264, 90), (264, 108), dash=True)
    c.setFont(ITAL, 6.6)
    c.setFillColor(INK)
    c.drawString(4 * u, 66, "direct (1 2 3 4):")
    c.drawString(4 * u, 58, "that channel")
    c.drawString(226 * u, 20, "L or R position: the stereo mix")
    c.drawString(150 * u, 81, "tape playback (TAPE position / TAPE CUE)")


def draw_fxloop(c, w, h):
    block(c, 0, h - 34, w * .34, 28, "414\nEFFECT 1 SEND", NAVY)
    block(c, w * .66, h - 34, w * .34, 28, "REVERB / DELAY\ninput")
    block(c, w * .66, 6, w * .34, 28, "REVERB / DELAY\noutput L + R")
    block(c, 0, 6, w * .34, 28, "414 STEREO IN\n7-8", NAVY)
    arrow(c, (w * .34, h - 20), (w * .66, h - 20))
    arrow(c, (w * .83, h - 34), (w * .83, 34), dash=True)
    arrow(c, (w * .66, 20), (w * .34, 20))


def draw_switch(c, w, h):
    for i, (title, pos) in enumerate((("TRACKS 1 and 3", ("1 or 3", "SAFE", "L")),
                                      ("TRACKS 2 and 4", ("2 or 4", "SAFE", "R")))):
        x = w * (0.22 + 0.5 * i)
        c.setFillColor(INK)
        c.rect(x - 7, 8, 14, 46, stroke=0, fill=1)
        c.setFillColor(PAPER)
        c.rect(x - 5, 24, 10, 14, stroke=0, fill=1)
        c.setFillColor(INK)
        c.setFont(CONDB, 7.6)
        for j, t in enumerate(pos):
            c.drawString(x + 12, 46 - j * 16, t)
        c.drawCentredString(x, 60, title)


def draw_dbx(c, w, h):
    stages = ("SOURCE\n80 dB range", "ENCODE\nsqueeze 2:1", "TAPE\n40 dB range", "DECODE\nexpand 1:2", "OUTPUT\n80 dB range")
    bw = w / 5 - 6
    for i, t in enumerate(stages):
        block(c, i * (bw + 7.5), 8, bw, h - 14, t, NAVY if i == 2 else TINT, 6.4)
        if i:
            arrow(c, (i * (bw + 7.5) - 7.5, 8 + (h - 14) / 2), (i * (bw + 7.5), 8 + (h - 14) / 2))


def draw_levels(c, w, h):
    lo, hi = -60.0, 10.0
    def Y(db):
        return 18 + (db - lo) / (hi - lo) * (h - 30)
    c.setStrokeColor(HexColor("#b8ad90"))
    c.setFont(COND, 7)
    c.setFillColor(INK)
    for db in range(-60, 11, 10):
        c.setLineWidth(0.4)
        c.line(30, Y(db), w, Y(db))
        c.drawRightString(27, Y(db) - 2.5, "%+d" % db if db else "0")
    c.drawString(0, h - 6, "dBV")
    cols = [("MIC\njack", -50), ("GUITAR\njack", -30), ("LINE\njack", -10), ("TAPE\nplayback", -10),
            ("Record\nselector \"0\"", -18), ("LINE OUT\nnominal", -10), ("0 dBFS at\ninterface", 6)]
    cw = (w - 34) / len(cols)
    for i, (name, db) in enumerate(cols):
        x = 34 + i * cw + cw / 2
        c.setFillColor(RED if i == 6 else NAVY)
        c.rect(x - 9, Y(lo), 18, Y(db) - Y(lo), stroke=0, fill=1)
        c.setFillColor(INK)
        c.setFont(CONDB, 7)
        c.drawCentredString(x, Y(db) + 3, "%+d" % db)
        c.setFont(COND, 6.4)
        for j, t in enumerate(name.split("\n")):
            c.drawCentredString(x, 9 - j * 7, t)


class TrackSheet(Flowable):
    def wrap(self, w, h):
        self.width, self.height = w, h - 4
        return self.width, self.height

    def draw(self):
        c, w, h = self.canv, self.width, self.height
        c.setStrokeColor(INK)
        c.setFillColor(INK)
        y = h - 14
        for label in ("SONG", "ARTIST", "TAPE LABEL", "DATE", "PITCH", "BDX"):
            c.setFont(CONDB, 8.5)
            c.drawString(0, y, label)
            c.setLineWidth(0.5)
            c.line(62, y - 2, w, y - 2)
            y -= 19
        cols = ["", "TRACK 1", "TRACK 2", "TRACK 3", "TRACK 4"]
        rows = ["SOURCE", "MIC USED", "TRIM", "FADER", "EQ HIGH", "EQ LOW", "EFFECT 1", "EFFECT 2", "PAN",
                "BOUNCED FROM", "NOTES"]
        first, cw, rh = 72, (w - 72) / 4, 21
        top = y
        c.setFillColor(TINT)
        c.rect(0, top - rh, w, rh, stroke=0, fill=1)
        c.setFillColor(INK)
        for i, t in enumerate(cols[1:]):
            c.drawCentredString(first + cw * i + cw / 2, top - 14, t)
        for i, t in enumerate(rows):
            c.drawString(3, top - rh * (i + 2) + 7, t)
        c.setLineWidth(0.6)
        for i in range(len(rows) + 2):
            c.line(0, top - rh * i, w, top - rh * i)
        for x in [0] + [first + cw * i for i in range(5)]:
            c.line(x, top, x, top - rh * (len(rows) + 1))
        y = top - rh * (len(rows) + 1) - 20
        c.setFont(CONDB, 8.5)
        c.drawString(0, y, "COUNTER MARKS")
        for i in range(5):
            y -= 18
            c.line(0, y, 40, y)
            c.line(52, y, w, y)


# ------------------------------------------------------------ page dressing ----
random.seed(414)
SPECKS = [(random.random(), random.random(), random.choice((0.25, 0.35, 0.5))) for _ in range(380)]


def paper(c, size):
    c.setFillColor(PAPER)
    c.rect(0, 0, *size, stroke=0, fill=1)
    c.setFillColor(HexColor("#cfc3a4"))
    for x, y, r in SPECKS:
        c.circle(x * size[0], y * size[1], r, stroke=0, fill=1)


def on_cover(c, doc):
    w, h = PAGE
    paper(c, PAGE)
    for i, col in enumerate((RED, HexColor("#d07a2c"), HexColor("#d9a93a"), NAVY)):
        c.setFillColor(col)
        c.rect(0, h - 150 - i * 17, w, 12, stroke=0, fill=1)
    c.setFillColor(INK)
    c.setFont(HEAD, 40)
    c.drawString(38, h - 66, "PORTADAW")
    c.setFont(HEAD, 17)
    c.drawRightString(w - 38, h - 52, "BRANELECTRO")
    c.setFont(HEAD, 40)
    c.setFont(HEAD, 76)
    c.drawString(36, h - 134, "414")
    c.setFont(HEAD, 24)
    c.drawString(194, h - 90, "MKII")
    c.setFont(CONDB, 13)
    c.drawString(194, h - 106, "SOFTWARE 4-TRACK CASSETTE RECORDER")
    c.drawString(194, h - 123, "IN YOUR WEB BROWSER" if BROWSER else "FOR LINUX")
    img = ImageReader(PANEL)
    pw = w - 64
    ph = pw * PANEL.height / PANEL.width
    c.drawImage(img, 32, 188, pw, ph)
    c.setLineWidth(2)
    c.setStrokeColor(INK)
    c.rect(32, 188, pw, ph)
    c.setFillColor(INK)
    c.rect(0, 92, w, 62, stroke=0, fill=1)
    c.setFillColor(PAPER)
    c.setFont(HEAD, 27)
    c.drawString(38, 112, "OPERATION MANUAL")
    c.setFillColor(INK)
    c.setFont(COND, 8.5)
    c.drawString(38, 62, "Please read this manual before recording your first hit, and keep it near the machine.")
    c.drawRightString(w - 38, 28, "EDITION 1  •  DECEMBER 2026")


def on_page_start(c, doc):
    paper(c, PAGE)


def on_page(c, doc):
    w, h = PAGE
    odd = doc.page % 2 == 1
    c.setFillColor(INK)
    c.rect(36, h - 34, w - 72, 0.8, stroke=0, fill=1)
    c.setFont(CONDB, 7.5)
    c.drawString(36, h - 30, "BRANELECTRO  PORTADAW 414 MKII")
    c.drawRightString(w - 36, h - 30, getattr(doc, "running", "").upper())
    c.setFont(HEAD, 11)
    (c.drawRightString if odd else c.drawString)(w - 36 if odd else 36, 24, str(doc.page))
    n = getattr(doc, "tab", 0)
    if n:
        x = w - 16 if odd else 0
        y = h - 70 - (n - 1) * 36
        c.rect(x, y - 30, 16, 32, stroke=0, fill=1)
        c.setFillColor(PAPER)
        c.setFont(CONDB, 9)
        c.drawCentredString(x + 8, y - 17, str(n))


# the fold-out ------------------------------------------------------------------
CALLOUTS = [
    (1, 128, 390), (2, 381, 366), (3, 640, 378), (4, 1300, 390),
    (5, 259, 431), (6, 408, 446), (7, 492, 431), (8, 625, 431), (9, 846, 424), (10, 946, 424), (11, 1096, 448),
    (12, 142, 522), (13, 142, 604), (14, 142, 683), (15, 142, 776), (16, 142, 860), (17, 301, 629), (18, 320, 772),
    (19, 322, 850), (20, 245, 966), (21, 142, 1140), (22, 318, 1150), (23, 140, 1263),
    (24, 812, 1282), (25, 920, 1263), (26, 912, 537), (27, 920, 833), (28, 990, 960), (29, 868, 693),
    (30, 1085, 672), (31, 1125, 545), (32, 1163, 737), (33, 1272, 583), (34, 1315, 745), (35, 1460, 560),
    (36, 1045, 840), (37, 1056, 1180), (38, 1125, 1180), (39, 1194, 1180), (40, 1263, 1180), (41, 1332, 1180),
    (42, 1401, 1180), (43, 1482, 1180),
]


def on_foldout(c, doc):
    w, h = WIDE
    paper(c, WIDE)
    c.setFillColor(INK)
    c.setFont(HEAD, 14)
    c.drawString(30, h - 30, "THE PANEL AT A GLANCE")
    c.setFont(COND, 8.5)
    c.drawRightString(w - 30, h - 29, "Numbers match “Features and Controls”. Channel 1 is marked; channels 2–4 are the same.")
    ih = h - 66
    iw = ih * PANEL.width / PANEL.height
    x0, y0 = (w - iw) / 2, 24
    c.drawImage(ImageReader(PANEL), x0, y0, iw, ih)
    k = iw / PANEL.width
    for n, x, y in CALLOUTS:
        mark(c, x0 + (x - VX) * k, y0 + ih - (y - VY) * k, n, 6.6)
    c.setFillColor(INK)
    c.setFont(HEAD, 11)
    c.drawRightString(w - 30, 10, str(doc.page))


class Manual(BaseDocTemplate):
    def __init__(self, path):
        super().__init__(path, pagesize=PAGE, title="PORTADAW 414 MKII " + ("Browser Manual" if BROWSER else "Operation Manual"),
                         author="BRANELECTRO", subject="How to use the software 4-track")
        w, h = PAGE
        cw = (w - 72 - 18) / 2
        two = [Frame(36, 44, cw, h - 90, 0, 0, 0, 0, id="l"), Frame(36 + cw + 18, 44, cw, h - 90, 0, 0, 0, 0, id="r")]
        one = [Frame(36, 44, w - 72, h - 90, 0, 0, 0, 0, id="f")]
        self.addPageTemplates([
            PageTemplate("cover", one, onPage=on_cover),
            PageTemplate("one", one, onPage=on_page_start, onPageEnd=on_page),
            PageTemplate("two", two, onPage=on_page_start, onPageEnd=on_page),
            PageTemplate("foldout", [Frame(0, 0, WIDE[0], WIDE[1], id="w")], onPage=on_foldout, pagesize=WIDE),
        ])

    def beforeDocument(self):
        self.running, self.tab = "", 0

    def afterFlowable(self, f):
        toc = getattr(f, "toc", None)
        if not toc:
            return
        level, title, number = toc
        if level == 0:
            self.running, self.tab = title, number
        key = "s%d" % (abs(hash((level, title))) % 10 ** 9)
        self.canv.bookmarkPage(key)
        self.canv.addOutlineEntry(title, key, level, closed=level == 0)
        self.notify("TOCEntry", (level, title, self.page, key))


# ---------------------------------------------------------------- content ----
def story():
    W2 = 212
    s = [Spacer(1, 1), NextPageTemplate("two"), PageBreak()]

    # ---- before you begin
    s += [P("BEFORE YOU BEGIN", h1), Rule()]
    s += [P("Thank you for choosing the BRANELECTRO PORTADAW 414 MKII. Please take a moment with these points before you switch on.")]
    s += [P("Look after your ears", h2)]
    s += bullets("Turn MONITOR fully down before you put headphones on or change a patch, then bring it up slowly.",
                 "A microphone near open speakers will howl. Record with headphones.")
    if not BROWSER:
        s += [P("Look after your equipment", h2)]
        s += bullets("Turn your interface’s own gain down before plugging anything in.",
                     "There is <b>no phantom power</b>. A condenser microphone needs power from the interface or a separate supply.",
                     "Turn off the interface’s direct monitoring unless you want to hear the clean input beside the PORTADAW.")
        s += [P("Look after your recordings", h2)]
        s += bullets("Recording erases what was on the track. There is no undo, exactly as on tape.",
                     "Your cassettes are files on your computer. Back them up.")
    else:
        s += [P("Look after your equipment", h2)]
        s += bullets("Turn your interface’s own gain down before plugging anything in.",
                     "There is <b>no phantom power</b>. A condenser microphone needs power from the interface or a separate supply.",
                     "To hear yourself while you record, use your interface’s own direct monitoring. A browser adds delay to live "
                     "sound, so the PORTADAW leaves the live inputs out of PHONES unless you ask for them (see <i>Setting Up</i>).")
        s += [P("Look after your recordings", h2)]
        s += bullets("Recording erases what was on the track. There is no undo, exactly as on tape.",
                     "Your cassettes are kept inside this browser, on this computer. Clearing the browser’s site data, or "
                     "working in a private window, takes them with it. Export the mixes you want to keep.")

    s += [P("How to read this manual", h2),
          P("Names in capitals, such as RECORD FUNCTION or PAN, are controls and jacks on the panel. "
            "Names joined by &gt;, such as <b>Tape &gt; Label " + ("this tape…" if BROWSER else "/ save tape as…") + "</b>, are menus in the window’s title bar. "
            "Keys on your computer keyboard are written as “the R key”.")]
    # ---- contents
    s += [NextPageTemplate("one"), PageBreak(), P("CONTENTS", h1), Rule()]
    toc = TableOfContents()
    toc.levelStyles = [
        ParagraphStyle("t0", fontName=HEAD, fontSize=9.2, leading=12, spaceBefore=4.5, textColor=INK),
        ParagraphStyle("t1", fontName=COND, fontSize=8.4, leading=9.6, leftIndent=16, textColor=INK),
    ]
    toc.dotsMinLevel = 0
    s += [toc, NextPageTemplate("two"), PageBreak()]

    # ---- 1 welcome
    s += chapter("Welcome", newpage=False)
    if not BROWSER:
        s += [P("The PORTADAW 414 MKII is a complete little studio in one box: an eight-input mixer joined to a four-track "
                "cassette recorder. This edition lives inside your Linux computer. The knobs, switches and sliders do the "
                "jobs you would expect of a cassette 4-track, the tape hisses, wobbles and saturates, and your audio interface supplies the sockets.")]
        s += [sub("The recording system"), P("Besides this program you will need:")]
        s += bullets("a Linux computer with PipeWire (with JACK support) or a JACK server;",
                     "an audio interface (a built-in sound card will work, with more delay);",
                     "microphones or instruments;",
                     "headphones or monitor speakers.")
        s += [P("Effects units are optional. They connect through your interface.")]
    else:
        s += [P("The PORTADAW 414 MKII is a complete little studio in one box: an eight-input mixer joined to a four-track "
                "cassette recorder. This edition runs inside your web browser: there is nothing to install, and nothing is "
                "sent anywhere, because the program and your recordings stay on your computer. The knobs, switches and "
                "sliders do the jobs you would expect of a cassette 4-track, the tape hisses, wobbles and saturates, and "
                "your audio interface supplies the sockets.")]
        s += [sub("The recording system"), P("Besides this page you will need:")]
        s += bullets("a computer with a recent Chrome, Edge or other Chromium-based browser;",
                     "an audio interface (the computer’s own microphone and speakers work too, with more delay);",
                     "microphones or instruments;",
                     "headphones or monitor speakers.")
        s += [P("Effects units are optional. They connect through your interface.")]

    s += [Draw(110, draw_system, "Sound in, sound out, song saved")]
    s += [sub("Three steps to multitrack")]
    s += [P("<b>1. Tracking.</b> Microphones and instruments feed the mixer, and the mixer feeds one or more tracks of the tape.")]
    s += [P("<b>2. Overdubbing.</b> You play the tracks already on tape in your headphones while you record new ones. "
            "Sound travels both ways through the mixer at once.")]
    s += [P("<b>3. Mixdown.</b> All four tracks come back through the mixer, you balance them, and the result becomes a stereo recording.")]

    if not BROWSER:
        # ---- installing
        s += chapter("Installing the Program")
        s += [P("Most people need only the quick install: it downloads a ready-made copy and needs no administrator "
                "password. If your system is too old for it, or you want to change the program, build it from its "
                "folder instead (the second half of this chapter).")]
        s += [sub("Quick install")]
        s += bullets("A 64-bit Linux computer from the last few years (Ubuntu 22.04, Debian 12, Fedora 36 or newer, or similar).",
                     "PipeWire with its JACK support, which current Fedora and Ubuntu have, or a JACK server.",
                     "An internet connection and a terminal window.")
        s += [P("Copy these lines into the terminal and press Enter:")]
        s += [CMD("U=https://github.com/branelectro/portadaw", "curl -fsSL \\", "  $U/releases/latest/download/install.sh \\", "  | bash")]
        s += [P("It ends with the word <i>Installed</i>. Look for <b>PORTADAW 414 MKII</b> in your applications menu; if it is "
                "not there yet, log out and in again. If it says the audio library is missing, run the command it shows, "
                "then start the program.")]
        s += [P("<b>To update</b>, run the same command again. <b>To remove it</b>, run it with the removal option; your "
                "tapes and settings are left alone:")]
        s += [CMD("U=https://github.com/branelectro/portadaw", "curl -fsSL \\", "  $U/releases/latest/download/install.sh \\", "  | bash -s -- --uninstall")]
        s += [sub("Building it yourself")]
        s += [P("This builds the program on your own computer from its folder. It takes a few minutes and is done once. "
                "It has been tried on Fedora 45; other distributions should work but have not been tested.")]
        s += [sub("Before you start")]
        s += bullets("The complete program folder, copied to your computer.",
                     "An internet connection and your administrator password, to fetch the building tools.",
                     "A terminal window. Type each command below and press Enter.")
        s += [sub("1. Open the folder")]
        s += [P("In your file manager, right-click inside the program folder and choose to open a terminal there.")]
        s += [sub("2. Get the building tools")]
        s += [P("Use the one command that matches your system. A backslash means the command carries on; you can "
                "copy all its lines together.")]
        s += [P("Fedora", h3), CMD("sudo dnf install gcc-c++ make \\", "  pkgconf-pkg-config gtk3-devel \\",
                                   "  pipewire-jack-audio-connection-kit-devel \\", "  libsndfile-devel")]
        s += [P("Debian, Ubuntu, Mint", h3), CMD("sudo apt install g++ make pkg-config \\", "  libgtk-3-dev libjack-jackd2-dev \\",
                                                 "  libsndfile1-dev pipewire-jack")]
        s += [P("Arch, Manjaro", h3), CMD("sudo pacman -S --needed base-devel \\", "  gtk3 pipewire-jack libsndfile")]
        s += [P("openSUSE", h3), CMD("sudo zypper install gcc-c++ make \\", "  pkg-config gtk3-devel \\",
                                     "  pipewire-libjack-0_3-devel \\", "  libsndfile-devel")]
        s += [sub("3. Build and install")]
        s += [P("If the folder came from another computer, clear out its old build first:"), CMD("make clean")]
        s += [P("Then build the program and add it to your applications:"), CMD("./build.sh --install")]
        s += [P("It ends with the word <i>Installed</i>. If something is missing it says what, and shows the command to get it. "
                "No administrator password is needed for this step: everything goes into your own home folder.")]
        s += [sub("4. Start it")]
        s += [P("Look for <b>PORTADAW 414 MKII</b> in your applications menu. If it is not there yet, log out and in again. "
                "You can also run it straight from the program folder:"), CMD("./build/portadaw414")]
        s += [P("Only one copy runs at a time. Next, turn to <i>Setting Up</i> to plug in.")]
        s += [sub("Updating a built copy")]
        s += [P("Put the new program folder in place, then run <b>make clean</b> and <b>./build.sh --install</b> again. "
                "Quit and restart a running copy. Your tapes and settings are kept.")]
        s += [sub("Removing a built copy")]
        s += [P("In the program folder, type:"), CMD("make uninstall")]
        s += [P("This takes out the program and its menu entry. Your tapes and settings are left alone.")]
    else:
        # ---- opening
        s += chapter("Opening the Program")
        s += [P("There is nothing to download. The program is a web page, and it works on your computer once the page has loaded.")]
        s += [sub("Opening it")]
        s += step_list("In Chrome, Edge or another Chromium-based browser, go to <b>https://branelectro.github.io/portadaw/</b> "
                       "and, if you like, bookmark it.",
                       "Press <b>Power up and use my microphone / audio interface</b>. The browser asks to use the microphone: "
                       "choose <b>Allow</b>. Browsers only start sound after a click, which is why the button is there.",
                       "To look around without a microphone, press <b>Power up</b> instead. You can open an audio input later "
                       "in <b>Setup &gt; Patch bay…</b>.")
        s += [P("The first time, a blank C-60 is in the deck. Next time, the last tape you used is back in it.")]
        s += [sub("What the browser needs")]
        s += [P("The program uses the browser’s audio engine, its storage and its choice of output device. It has been tried in "
                "Chromium on Linux. Other browsers may lack one of those; if the page says so or stays silent, try Chrome or Edge.")]
        s += [sub("Updating")]
        s += [P("The page is always the newest version. If it looks old, reload it with <b>Ctrl+Shift+R</b>. "
                "Your tapes and settings are kept.")]
        s += [sub("Where your work lives")]
        s += [P("Tapes and settings are kept by the browser for this web address, on this computer. They are not on the web and "
                "other people cannot see them. A different browser, another user account or a private window has its own empty "
                "shelf. Clearing the browser’s site data deletes the tapes. The page asks the browser to keep them, but only "
                "your own copies, made with EJECT, are safe.")]

    # ---- 2 setting up
    s += chapter("Setting Up", newpage=False)
    if not BROWSER:
        s += [sub("Plugging in")]
        s += [P("Every jack on the panel is a real connection point. <b>Click a jack</b> and choose a channel from any audio "
                "interface, or press <b>PATCH BAY</b> to see all the jacks together. Hover over a jack to see what is plugged in.")]
        s += [P("The first time you start, your default interface is patched for you: inputs 1 and 2 to MIC/LINE IN 1 and 2, "
                "and its outputs to PHONES. <b>Setup &gt; Re-patch the default audio interface</b> does this again. "
                "Your patching is remembered.")]
    else:
        s += [sub("Plugging in")]
        s += [P("Every jack on the panel is a real connection point. <b>Click a jack</b> and choose a channel of the audio "
                "device you opened, or press <b>PATCH BAY</b> to pick your audio input and output devices and see all the "
                "jacks together. Some interfaces show fewer channels in a browser than they have.")]
        s += [P("When you open an audio input, its first channels are patched to MIC/LINE IN 1 to 4, and the outputs of the same "
                "interface to PHONES. Click PHONES to send it to your speakers or headphones. Your patching is remembered.")]

    s += [sub("Tell it what you plugged in")]
    s += [P("In the menu of a MIC/LINE, XLR or GUITAR jack, answer <i>What is plugged in?</i> This sets how strong the "
            "signal is when it arrives, and so how much TRIM it needs.")]
    s += [grid([["SETTING", "ARRIVES AS*", "TRIM"], ["Microphone", "-50 dBV", "up"],
                ["Line-level source", "-10 dBV", "down"], ["Instrument / pickup", "-30 dBV", "about half"]],
               [104, 60, 48]), P("*for a signal that reads -18 dBFS at the interface.", small), Spacer(1, 5)]
    s += [P("If your interface has its own gain knobs, set them so peaks reach about -12 dBFS. If the meters then run "
            "hot or cold, use <i>Source level correction</i> in the same menu (-18 to +18 dB).")]
    s += [sub("Working the controls")]
    s += [grid([["TO DO THIS", "DO THIS"],
                ["Turn a knob or move a slider", "Drag up or down, or scroll the wheel"],
                ["Fine adjustment", "Hold Shift while dragging or scrolling"],
                ["Return a knob to its starting point", "Double-click it"],
                ["Set a three-position switch", "Click the top, middle or bottom of it"],
                ["Flip a two-position switch", "Click it"],
                ["Read a setting", "Rest the pointer on the control"],
                ["Zero the panel", "<b>Setup &gt; Zero every control</b>"],
                ["Factory reset (tapes are kept)", "Click the RESET pinhole on the rear strip"]], [98, 114])]
    s += [sub("Keyboard")]
    s += [grid([["KEY", "ACTION"], ["Space", "Play / stop"], ["R", "Record (from stop), or punch in during play"],
                ["S", "Stop"], ["P", "Pause"], ["Left / Right arrow", "Rewind / fast forward"],
                ["F", "Footswitch: punch in and out"], ["E", "Eject (export)"], ["0", "Reset the tape counter"]],
               [84, 128])]

    if BROWSER:
        s += [sub("Hearing yourself, and delay")]
        s += [P("A browser cannot match the speed of a native program. On the machine this was measured on, a sound that "
                "leaves the page and comes back through an interface took roughly 90 to 100 milliseconds (45 at best, "
                "with special settings): enough to hear as an echo. So the PORTADAW <b>leaves the live inputs out of "
                "PHONES and MON OUT</b>. Switch on your interface’s own direct monitoring and you hear yourself with no "
                "delay. Recording, LINE OUT, the meters and the tape are not affected, and the tape is heard as normal.")]
        s += [P("To hear the live inputs through the recorder after all, remove the tick from "
                "<b>Setup &gt; Direct monitoring</b>. Use only one of the two, or you will hear everything twice.")]
        s += [sub("Overdub timing")]
        s += [P("Because of that delay, a new part can land a little late against the tracks already on tape. "
                "<b>Setup &gt; Overdub timing…</b> measures it and corrects for it:")]
        s += step_list("Connect an output of your interface to one of its inputs with a cable, and turn the volume down. "
                       "(Or hold the microphone next to a speaker.)",
                       "Choose that output and that input in the window and press <b>Measure round trip</b>. "
                       "It plays a few short chirps and listens for them.",
                       "The result is kept for this input and output. <b>Extra offset</b> lets you nudge it by ear.")
        s += [NOTE("The figure can differ each time the page is opened, so measure again after reloading.")]
        s += [sub("Hearing the tape")]
        s += [P("As on the real machine, everything starts turned down. To hear a recording, the channel’s INPUT switch "
                "must be at <b>TAPE</b>, its fader up, MASTER up and MONITOR turned up. While the tape plays and "
                "something is missing, a message names it.")]

    # ---- 3 mixer
    s += chapter("Understanding the Mixer", newpage=False)
    s += [P("The mixer has four full channels (1–4), two stereo input pairs (5-6 and 7-8), a SUB IN, two effect "
            "sends, a monitor section and a MASTER fader.")]
    s += [sub("Signal flow")]
    s += [P("In each channel the signal passes, in order: INPUT selector, channel fader, equaliser, then PAN and the "
            "two sends. PAN divides it between the Left and Right mixes. Both go through MASTER to LINE OUT. This is "
            "the <b>main mix</b>. A block diagram is at the back of the book.")]
    s += [P("The stereo inputs pass through their LEVEL knobs straight to the main mix (5 and 7 left, 6 and 8 right). "
            "SUB IN goes to the master section with no level control of its own.")]
    s += [sub("The tape cue system")]
    s += [P("The four EFFECT 2 / TAPE CUE knobs can act as a little second mixer, used only to hear the tape. To use it:")]
    s += step_list("Set the EFFECT 2 / TAPE CUE select switch (right of track 4’s meter) to <b>TAPE CUE</b>.",
                   "Press the lowest MONITOR button, EFFECT 2 / TAPE CUE.",
                   "Turn up MONITOR, then each channel’s EFFECT 2 / TAPE CUE knob. Knob 1 sets how much of track 1 you hear, and so on.")
    s += [P("The cue mix is mono and never reaches the tape. While a track is recording, its cue knob carries the signal "
            "going onto it.")]
    s += [CAUTION("Do not listen to old tracks by setting their channels to TAPE while you record new ones into the "
                  "stereo mix. The old tracks would be recorded again along with the new part. Use TAPE CUE. "
                  "Playing tape through the main mix is correct only for mixdown and bouncing.")]
    s += [sub("The monitor switches")]
    s += [P("Three push buttons choose what reaches PHONES and MON OUT: the <b>L-R</b> mix, the <b>EFFECT 1</b> send, "
            "and <b>EFFECT 2 / TAPE CUE</b>. Press any combination. The more buttons are in, the quieter each one "
            "becomes, so touch up the MONITOR level to suit. Sends and cue are heard equally in both ears.")]

    # ---- 4 recorder and tape
    s += chapter("The Recorder and Your Tapes", newpage=False)
    s += [sub("Speed and track format")]
    s += [P("The tape runs at 9.5 cm/s (3¾ inches per second), twice the speed of an ordinary cassette, and all "
            "four tracks run in one direction. There is no side B. A cassette therefore holds a quarter of its usual time.")]
    s += [Draw(62, draw_tracks, "Four tracks, one direction")]
    s += [sub("Choosing a cassette")]
    s += [P("Open the <b>Tape</b> menu (or click the cassette door) and pick a new blank. All are high-bias Type II.")]
    s += [grid([["CASSETTE", "RECORDING TIME"], ["C-46", "11.5 minutes"], ["C-60 (supplied)", "15 minutes"],
                ["C-90", "22.5 minutes"]], [106, 106]), Spacer(1, 5)]
    s += [P("Use the shortest tape that fits the song: winding is quicker. There is no leader to run off; record from 000.")]
    if not BROWSER:
        s += [sub("Saving, labelling, loading")]
        s += bullets("A tape is saved by itself each time the transport stops, and when you quit. The last one used is back in the deck next time.",
                     "<b>Tape &gt; Label / save tape as…</b> gives it a name. You then work on the new copy and the old file stays as it was: a handy safety copy.",
                     "<b>Tape &gt; Insert a saved tape…</b> loads another cassette.",
                     "Tapes are kept in <i>Documents/PORTADAW Tapes</i> as .p414 files, about 46 MB for each recorded minute.")
    else:
        s += [sub("Saving, labelling, loading")]
        s += bullets("A tape is saved by itself in the browser: about every two seconds while recording, and whenever you stop. The last one used is back in the deck next time.",
                     "<b>Tape &gt; Label this tape…</b> gives it a name.",
                     "<b>Tape &gt; Insert a saved tape…</b> lists your cassettes, loads one, or deletes it (it asks first, and a deleted tape cannot be recovered). It also shows how much of the browser’s storage is used.",
                     "A cassette is not a file you can see. It takes about 46 MB of storage for each recorded minute. Export the mixes you want to keep.",
                     "Recording also needs memory: a full C-90 recorded on all four tracks needs about 1 GB free.")

    s += [sub("Record protection")]
    s += [P("To protect a finished master, choose <b>Tape &gt; Punch out / cover the record-protect tabs</b>. "
            "With the tabs out, RECORD and PLAY together just play. Choose it again to cover the holes." + (" (In the browser the menu item is <b>Tape &gt; Punch out the record-protect tabs</b>, and it changes to <b>Cover the record-protect tabs</b>.)" if BROWSER else ""))]
    s += [Draw(72, draw_tabs, "Tabs out: safe from accidents")]

    # ---- fold-out
    s += [NextPageTemplate("foldout"), PageBreak(), Spacer(1, 1), NextPageTemplate("two")]

    # ---- 5 features and controls
    s += chapter("Features and Controls")

    def item(n, name, text):
        return P("<font name='%s' color='#a8331f'>%s</font> <font name='%s'>%s.</font> %s" % (HEAD, n, BOLD, name, text))

    s += [sub("Rear panel strip"), Figure((110, 364, 700, 415), "Rear strip, left end"),
          item(1, "POWER", "Switches the machine on and off. It always wakes up on."),
          item(2, "INPUT L and R (XLR)", "Balanced microphone inputs. L serves channels 1 and 3, R serves 2 and 4. "
               "They are ignored by a channel whose front MIC/LINE IN has something plugged in."),
          item(3, "GUITAR IN and TRIM", "High-impedance input for electric guitar or bass. Turn TRIM right for more gain (up to 40 dB). "
               "A channel hears it with INPUT at GUITAR. With nothing plugged in, that position is silent."),
          item(4, "PATCH BAY", "Lists every jack and what it is connected to.")]
    s += [sub("Jacks along the top"),
          item(5, "SUB IN L and R", "A direct way into the main mix for another mixer. SUB IN R also takes sync tones for track 4."),
          item(6, "SYNC OUT", "Carries track 4’s tape output, for a sync box."),
          item(7, "LINE OUT L and R", "The stereo mix after MASTER. Feed your mixdown recorder from here."),
          item(8, "MON OUT L and R", "The same mix as PHONES, at line level, for monitor speakers."),
          item(9, "EFFECT 1 SEND", "Output of the EFFECT 1 knobs, to an effects unit."),
          item(10, "EFFECT 2 SEND / TAPE CUE OUT", "Output of the EFFECT 2 knobs: a second effect send, or the tape cue mix, as chosen by switch 27."),
          item(11, "STEREO INPUTS 5-6 and 7-8", "For effect returns, drum machines, keyboards and other line-level sources.")]
    s += [sub("Channel strip (1–4)"), Figure((153, 505, 322, 1285), "One channel strip", width=124),
          item(12, "EQ HIGH", "Boosts (right) or cuts (left) treble, shelving at 10 kHz, about 14 dB each way. Flat at the centre click."),
          item(13, "EQ LOW", "The same for bass, at 100 Hz, about 13 dB each way."),
          item(14, "EFFECT 1", "Sends the channel, after fader and EQ, to EFFECT 1 SEND."),
          item(15, "EFFECT 2 / TAPE CUE", "Second effect send, or the listening level of the same-numbered tape track (see switch 27)."),
          item(16, "PAN", "Places the channel between left and right. For recording, left is tracks 1 and 3 and right is tracks 2 and 4."),
          item(17, "Level meter", "Lights at -10, -5, 0, +3 and +6. An armed track shows what will be recorded; a safe one shows playback."),
          item(18, "REC indicator", "Off: safe. Blinking: ready. Steady: recording."),
          item(19, "RECORD FUNCTION", "Arms the track and chooses its source. See below."),
          item(20, "INPUT", "<b>TAPE</b> (top): the same-numbered track. <b>GUITAR</b> (middle): the guitar jack. "
               "<b>MIC/LINE</b> (bottom): the front jack or XLR."),
          item(21, "TRIM", "Preamp gain for MIC/LINE and XLR. Down for line level, up for microphones (up to 43 dB). Lower it if the sound distorts."),
          item(22, "Channel fader", "Level of the channel. Normal position is the shaded zone, 7–8."),
          item(23, "MIC/LINE IN", "Front input for the channel: microphones and line-level instruments.")]
    s += [P("RECORD FUNCTION positions", h3), Draw(70, draw_switch),
          grid([["POSITION", "TRACK RECORDS"], ["Number (top)", "That one channel, straight from after its EQ. MASTER has no effect."],
                ["SAFE (middle)", "Nothing. The track can only play."],
                ["L or R (bottom)", "The whole left or right mix, through MASTER. Tracks 1 and 3 take L; 2 and 4 take R."]],
               [60, 152]), Spacer(1, 6)]
    s += [sub("Master and monitor"), Figure((812, 505, 1112, 860), "Stereo inputs and monitor", width=190),
          item(24, "PHONES", "Stereo headphones. Patch it to the interface outputs you listen on."),
          item(25, "REMOTE PUNCH IN/OUT", "The footswitch socket. Click it, or press the F key, to punch in and out."),
          item(26, "LEVEL 5-6 and 7-8", "Level of each stereo pair. A usual setting is about 2 o’clock."),
          item(27, "EFFECT 2 / TAPE CUE select", "Left: the knobs send channels to effects. Right: the knobs play the tape for cueing."),
          item(28, "MASTER", "Level of the stereo mix, and of anything recorded through L or R. Normal position 7–8."),
          item(29, "MONITOR switches", "L-R, EFFECT 1, EFFECT 2 / TAPE CUE."),
          item(30, "MONITOR level", "Volume of PHONES and MON OUT. It does not affect recording or LINE OUT.")]
    s += [sub("Tape section"), Figure((1108, 505, 1530, 760), "Noise reduction, counter and pitch"),
          item(31, "BDX", "<b>ON</b>: noise reduction on all tracks, the normal setting. <b>SYNC</b>: on for tracks 1–3, "
               "off for track 4. <b>OFF</b>: none."),
          item(32, "ZERO RETURN", "With it ON, REW stops at counter 000. Its light blinks on the way and glows on arrival. "
               "A little overshoot is normal."),
          item(33, "POWER indicator", "Lit while the machine is on."),
          item(34, "Tape counter and reset", "Counts reel turns, not seconds. Press the button to set 000 at any spot."),
          item(35, "PITCH CONTROL", "Varies tape speed by about 10% either way, in playback <i>and</i> recording. Centre is normal."),
          item(36, "Cassette door", "Click it for the tape menu.")]
    s += [CAUTION("Leave PITCH CONTROL at the centre unless you mean to use it. A part recorded at one speed and played at another changes pitch.")]
    s += [sub("Transport keys"), Figure((1015, 1195, 1520, 1300), "The keys"),
          item(37, "RECORD", "From stop: press it (it waits, half down), then PLAY. During play: punches in at once."),
          item(38, "PLAY", "Starts the tape."),
          item(39, "REW", "Winds back. A full C-60 takes under two minutes."),
          item(40, "F FWD", "Winds forward."),
          item(41, "STOP", "Stops the tape and ends recording."),
          item(42, "PAUSE", "Holds the tape where it is. Press again to carry on with what you were doing, including recording."),
          item(43, "EJECT / export", "An added key: makes your stereo recording, or changes tape.")]
    s += [NOTE("RECORD followed by PLAY records only if at least one RECORD FUNCTION switch is off SAFE. Otherwise the "
               "tape just plays and the panel says <b>No track armed</b>.")]

    # ---- 6 step by step
    s += chapter("Step-by-Step Operation")
    s += [sub("Try the mixer")]
    s += [P("A first run with a microphone on channel 1. Nothing is recorded.")]
    s += step_list("Choose <b>Setup &gt; Zero every control</b>. TRIMs and faders drop, EQ and PAN centre, every track is SAFE.",
                   "Plug the microphone in: patch your interface input to MIC/LINE IN 1 and set it as <i>Microphone</i>.",
                   "Put on headphones, patched to PHONES.",
                   "Set channel 1 INPUT to MIC/LINE and turn PAN fully left.",
                   "Raise channel 1 fader and MASTER to 7–8.",
                   "Press the MONITOR L-R button and turn MONITOR to 12 o’clock.",
                   "Speak, and slowly push TRIM up. You will hear yourself in the left ear." if not BROWSER else
                   "Speak, and slowly push TRIM up. With your interface’s direct monitoring on you hear yourself there. "
                   "To hear yourself through the recorder instead, remove the tick from <b>Setup &gt; Direct monitoring</b>.")
    s += [sub("Record on track 1")]
    s += step_list("Choose a new cassette from the <b>Tape</b> menu and press the counter reset.",
                   "Set RECORD FUNCTION 1 to <b>1</b> (top). The REC light blinks.",
                   "Speak or play your loudest and set TRIM so the meter reaches about 0, with peaks no higher than +6.",
                   "Press <b>RECORD</b>, then <b>PLAY</b>. The REC light glows steadily.",
                   "Perform.",
                   "Press <b>STOP</b>, then set RECORD FUNCTION 1 back to SAFE.")
    s += [sub("Play it back through TAPE CUE")]
    s += step_list("Set the select switch to TAPE CUE and press only the lowest MONITOR button.",
                   "Set ZERO RETURN to ON and press <b>REW</b>.",
                   "Press <b>PLAY</b>.",
                   "Turn channel 1’s EFFECT 2 / TAPE CUE knob to the right. Your take is heard in the centre.")
    s += [sub("Overdub on track 2, same microphone")]
    s += [P("The microphone can stay on channel 1. Any channel can reach any track through PAN and RECORD FUNCTION.")]
    s += step_list("Channel 1: INPUT at MIC/LINE, PAN fully <b>right</b>, fader at 7–8. MASTER at 7–8.",
                   "Set RECORD FUNCTION 2 to <b>R</b> (bottom).",
                   "Press MONITOR L-R as well, leaving TAPE CUE pressed.",
                   "Watch meter 2 and adjust TRIM to peak no higher than +6.",
                   "Rewind, press <b>RECORD</b> then <b>PLAY</b>, and play along with track 1.",
                   "Press <b>STOP</b> and return switch 2 to SAFE.")
    s += [NOTE("To balance the old part against the new in your headphones, move only the TAPE CUE knobs. The fader, "
               "TRIM and MASTER set what goes on tape.")]
    s += [P("If the new part lands early or late against the old, adjust <b>Setup &gt; Overdub timing…</b>")]
    s += [sub("Tracks 3 and 4")]
    s += [P("Carry on the same way. With the L / R method, pan left for track 3 and right for track 4. With the direct "
            "method, plug into channel 3 or 4 and set its switch to the number.")]
    s += [sub("Many sources onto one track")]
    s += step_list("Set each source’s channel INPUT and TRIM, and pan them all fully to the same side (left for track 1 or 3, right for 2 or 4).",
                   "Balance them with the channel faders.",
                   "Set the track’s RECORD FUNCTION to L or R to match.",
                   "Use MASTER to set the overall recording level, then record.")
    s += [P("The stereo inputs join the mix too, hard left and hard right: 5 and 7 on the left, 6 and 8 on the right.")]
    s += [sub("A mix onto two tracks at once")]
    s += [P("Pan some channels left and others right (or anywhere between, for a stereo picture). Set one of tracks 1 "
            "or 3 to L and one of tracks 2 or 4 to R. The channel number has nothing to do with the track it lands on. "
            "Up to six sources can be recorded this way: channels 1–4 and both stereo pairs.")]
    s += [P("Setting both 1 and 3 to L records the same mix twice.")]
    s += [sub("Three or four tracks at once: direct recording")]
    s += step_list("Plug one source into each channel you need.",
                   "Set each RECORD FUNCTION switch to its number.",
                   "Set levels with TRIM and the channel faders. MASTER does not affect them.",
                   "Press <b>RECORD</b>, then <b>PLAY</b>.")
    s += [P("Four tracks is the most that can be recorded at once.")]
    s += [NOTE("A channel recording directly still feeds the L / R mix. If you also record a stereo mix onto another "
               "track, pan the direct channel away from that side. For example: vocal direct to track 3 and a band "
               "mix to track 1 by the left bus means channel 3 must be panned hard right.")]
    s += [sub("Mixdown")]
    s += step_list("Set every RECORD FUNCTION switch to SAFE.",
                   "Set the channels’ INPUT switches to TAPE and press only MONITOR L-R.",
                   "Bring MASTER to 7–8. Press <b>PLAY</b> and set rough levels with the faders.",
                   "Place each track with PAN, shape it with EQ, add effects if you have them.",
                   "Rewind and listen again until you are happy.")
    s += [P("Then make the stereo recording in one of these ways.", body)]
    s += [P("A. EJECT: the whole tape", h3),
          P("Press <b>EJECT</b> and choose <i>Whole tape</i>. The tape is mixed from the start with the panel exactly as "
            "it is set. Only the four tracks are included: no live inputs and no effect returns.")]
    s += [P("B. EJECT: your performance", h3),
          P("Rewind, press <b>PLAY</b> and mix by hand as the song goes: ride faders, sweep pans, bring in effects. "
            "Press <b>STOP</b>, then <b>EJECT</b>, and choose <i>Last playback pass</i>. It holds everything that left "
            "LINE OUT, every move included. A new PLAY starts a fresh pass, so export before playing again.")]
    if not BROWSER:
        s += [P("In both cases pick a format (WAV 24-bit, WAV 16-bit, FLAC or MP3), tick the box if you want the loudest "
                "peak raised to -1 dBFS, press <b>Export…</b> and name the file. It is offered in your Music folder. "
                "<b>Change tape…</b> in the same window swaps cassettes instead.")]
    else:
        s += [P("In both cases pick a format (WAV 24-bit, WAV 16-bit or MP3), tick the box if you want the loudest "
                "peak raised to -1 dBFS and press <b>Export</b>. The browser saves the file to its Downloads folder, "
                "or asks where, depending on how it is set up. To change cassettes use <b>Tape &gt; Insert a saved tape…</b>.")]

    s += [P("C. To another recorder", h3),
          P("Patch LINE OUT L and R to the recorder. Put it in record-ready and set its level, rewind the PORTADAW, "
            "start the recorder, then press PLAY.")]

    # ---- 7 punch in
    s += chapter("Punch-In and Insert Recording", newpage=False)
    s += [P("“Punching in” re-records a short part of a track, to mend a mistake, leaving the rest alone. Set "
            "the mixer as it was for the original take so the join does not show.")]
    s += [CAUTION("A punch-in erases. Before a delicate one, make a safety copy with <b>Tape &gt; Label / save tape as…</b>" if not BROWSER else "A punch-in erases, and there is no undo. Before a delicate one, export the tape with EJECT, so you have a record of what is there.")]
    s += [sub("Getting ready (track 2 shown)")]
    s += step_list("Feed your instrument to the track as before: set switch 2 to <b>2</b> with the instrument on channel 2, "
                   "or to <b>R</b> with its channel panned hard right.",
                   "Select TAPE CUE, press the lowest MONITOR button, and also press L-R to hear your instrument.",
                   "Play the tape and set channel 2’s cue knob, plus any other cue knobs you want to hear.",
                   "Play along and match your level to what is on tape. The REC light blinks: you are ready.")
    s += [sub("With the RECORD key")]
    s += step_list("Wind back to a little before the mistake and press <b>PLAY</b>.",
                   "Just before the spot, press <b>RECORD</b> (or the R key). The REC light turns steady.",
                   "At the end of the phrase press <b>STOP</b>. The light blinks again.")
    s += [sub("With the footswitch")]
    s += [P("Your hands are busy playing? The footswitch is the <b>F key</b> (or the REMOTE PUNCH IN/OUT jack). Press once "
            "to punch in and again to punch out. The tape keeps rolling.")]
    s += [sub("For clean joins")]
    s += bullets("Punch in and out in the gaps between notes or phrases.",
                 "The erase head sits ahead of the record head, so punching out leaves a very short gap after the new part. Aim for a rest.",
                 "Do not punch with the RECORD FUNCTION switches. They work while the tape records, but are meant for arming.",
                 "PAUSE does not punch out: recording resumes when you release it.")

    # ---- 8 bouncing
    s += chapter("Bouncing Tracks (Ping-Pong)", newpage=False)
    s += [P("Four tracks are not the limit. “Bouncing” mixes finished tracks down onto an empty one, freeing "
            "the originals for new parts.")]
    s += [grid([["TRACK", "BEFORE", "AFTER BOUNCE"], ["1", "A", "free (new part D)"], ["2", "B", "free (new part E)"],
                ["3", "C", "free (new part F)"], ["4", "empty", "A + B + C"]], [46, 60, 106]), Spacer(1, 6)]
    s += [sub("Bouncing 1, 2 and 3 onto track 4")]
    s += step_list("Channels 1–3: INPUT at TAPE, PAN fully right, faders 7–8.",
                   "Channel 4: INPUT at MIC/LINE and fader down (unless you are adding a live part on it). MASTER at 7–8.",
                   "Press only MONITOR L-R.",
                   "Set RECORD FUNCTION 4 to <b>R</b>.",
                   "Press <b>PLAY</b> and balance the three with faders and EQ. Repeat until right, peaking no higher than +6 on meter 4.",
                   "Rewind. Press <b>RECORD</b>, then <b>PLAY</b>.",
                   "At the end press <b>STOP</b> and set switch 4 to SAFE.")
    s += [P("A spare channel can add a live part during the bounce: pan it right as well, and that is four parts on one track.")]
    s += [CAUTION("Never let the track being recorded back into its own mix: do not set its channel to TAPE with the "
                  "fader up and panned to the recording side. The loop will howl. Heavy EQ HIGH boost can start one too.")]
    s += [P("Check the bounce before you record over the originals. Better still, save a copy of the tape first.")]

    # ---- 9 effects
    s += chapter("Using Effects", newpage=False)
    s += [P("The PORTADAW has no built-in effects. Send its signals out to hardware units, or to effect programs on "
            "the same computer: both appear in the jack menus.")]
    s += [sub("Two ways to use an effect")]
    s += [P("<b>In line.</b> The instrument plugs into the effect, and the effect into a channel. The whole sound is "
            "processed, one source per unit. Guitar pedals are usually used so. For a blend of dry and treated sound "
            "the unit needs its own mix control.")]
    s += [P("<b>Send and return.</b> Best for reverb and delay. Any channel can send some of itself to one shared unit, "
            "whose output comes back on a stereo input.")]
    s += [Draw(88, draw_fxloop, "A send-and-return loop")]
    s += step_list("Patch EFFECT 1 SEND to an interface output that feeds the unit" + ("" if BROWSER else " (or to the program’s input)") + ".",
                   "Patch the unit’s outputs to STEREO INPUTS 7-8.",
                   "Set the unit’s mix to fully <b>wet</b>. The dry sound already travels down your channel.",
                   "Turn a channel’s EFFECT 1 to about 2 o’clock and LEVEL 7-8 to between 12 and 2 o’clock.")
    s += [sub("Setting the levels")]
    s += [P("Send the unit as strong a signal as it will take without overloading, to stay above its noise. Set its "
            "output high but clean, so that LEVEL 7-8 has a comfortable range. If a tiny LEVEL setting drowns the mix, "
            "turn the unit’s output down. EFFECT 2 works the same way when switch 27 is to the left.")]
    s += [sub("Mono returns")]
    s += [P("A mono effect in the left side of 5-6 reaches both sides. If 7-8 is empty it copies 5-6, so keep LEVEL 7-8 "
            "fully left unless you want that.")]
    s += [sub("Returning to a channel")]
    s += [P("A return may also come into MIC/LINE IN 1–4, where you can EQ it. Turn that channel’s EFFECT "
            "knobs fully left, or the effect feeds itself.")]
    s += [NOTE("To record an effect onto a track, bring the return into the stereo mix and record with L or R. A direct "
               "(numbered) track takes its channel only, without the returns. Effect programs add their own delay, "
               "so listen back to check timing.")]

    # ---- 10 sync
    s += chapter("Tape Sync (MIDI and Time Code)", newpage=False)
    s += [P("Track 4 can carry a sync tone so that a sequencer or drum machine follows the tape. You need a tape-sync "
            "converter, connected through your interface.")]
    s += [NOTE("Sync has not been tried with any converter. Test it before a session depends on it.")]
    s += [sub("Recording the sync tone")]
    s += step_list("Patch the converter’s tape output to <b>SUB IN R</b>, and <b>SYNC OUT</b> to its tape input.",
                   "Set BDX to <b>SYNC</b>, which leaves track 4 without noise reduction.",
                   "Set RECORD FUNCTION 4 to <b>R</b>. Keep channels panned to the right out of the mix.",
                   "Adjust MASTER so meter 4 reads between -10 and 0.",
                   "Start the converter’s tone and record it from before the song begins to after it ends.")
    s += [P("For playback leave BDX at SYNC and switch 4 at SAFE; keep track 4 out of the audible mix. If the converter "
            "loses its place, record the tone again at a slightly different level.")]

    # ---- 11 BDX
    s += chapter("How BDX Noise Reduction Works", newpage=False)
    s += [P("Tape hisses, and it distorts when pushed. BDX (Type II) fits a wide performance into that narrow space. "
            "While recording it <i>compresses</i> the signal 2:1, lifting quiet sounds above the hiss and easing loud "
            "ones down. On playback it <i>expands</i> 1:2, putting everything back and pushing the hiss far down.")]
    s += [Draw(48, draw_dbx)]
    s += [P("Treble is boosted before recording and trimmed back afterwards, and the level sensing follows the average "
            "power of the signal.")]
    s += [P("A tape must be played with the setting it was recorded with. Encoded tape played with BDX OFF sounds "
            "squashed and bright; plain tape played with it ON sounds thin and pumping. Some people like that.")]
    s += [P("Deep rumble, from traffic or a bumped stand, can upset the process during quiet passages. A high-pass "
            "filter at the microphone or interface helps.")]

    # ---- 12 care
    s += chapter("Care and Maintenance", newpage=False)
    s += [P("Good news: there are no heads to clean, no pinch roller to wipe, no capstan to polish and nothing to "
            "demagnetise. A little housekeeping remains.")]
    if not BROWSER:
        s += bullets("<b>Back up</b> <i>Documents/PORTADAW Tapes</i>. Those files are your master tapes.",
                     "<b>Label</b> tapes by song as you go; dated names soon look alike.",
                     "<b>Watch disk space.</b> A full C-90 is about 1 GB. A blank cassette takes no room until you record.",
                     "<b>Protect</b> finished masters by punching out the tabs.",
                     "<b>Settings</b> and patching live in <i>.config/portadaw414/settings.ini</i> in your home folder.")
    else:
        s += bullets("<b>Export</b> the mixes you want to keep with EJECT. Tapes live in the browser, and clearing its site data deletes them.",
                     "<b>Label</b> tapes by song as you go; dated names soon look alike.",
                     "<b>Watch storage.</b> <b>Tape &gt; Insert a saved tape…</b> shows how much is used; delete old tapes you no longer need. A blank cassette takes no room until you record.",
                     "<b>Protect</b> finished masters by punching out the tabs.",
                     "<b>Settings</b> and patching are remembered by the browser too.")

    # ---- 13 troubleshooting
    s += [NextPageTemplate("one")]
    s += chapter("Troubleshooting")
    rows = [
        ["SYMPTOM", "CHECK"],
        ["RECORD and PLAY only plays; “No track armed”", "Move a RECORD FUNCTION switch off SAFE."],
        ["Same, with a switch armed", "The protect tabs are out: see the Tape menu."],
        ["Recorded track is silent or very quiet", "Channel fader up, INPUT at the right source, TRIM up until the meter reads near 0. MASTER up too, if recording by L or R."],
        ["No sound at all", "POWER on; PHONES patched; a MONITOR button pressed; MONITOR turned up; for the main mix, MASTER up."],
        ["“NO AUDIO SERVER”", "Start PipeWire (with JACK support) or JACK, then restart the program."],
        ["A jack does nothing", "Click it and check what it is patched to. Is the right source type chosen?"],
        ["Wrong track recorded, or old sound in the wrong place", "PAN. Left feeds 1 and 3, right feeds 2 and 4."],
        ["Old tracks recorded again with the new part", "Channels at TAPE are in the main mix. Lower them and listen with TAPE CUE."],
        ["Cannot hear old tracks while overdubbing", "Select switch at TAPE CUE, lowest MONITOR button in, cue knobs up."],
        ["New parts early or late", "Setup &gt; Overdub timing…"],
        ["Hearing everything twice, or a phasey echo", "Turn off the interface’s direct monitoring."],
        ["Howl while bouncing", "The recording track is feeding itself, or EQ HIGH is boosted too far."],
        ["Howl with a microphone", "Use headphones; turn the speakers down."],
        ["Pitch is wrong", "PITCH CONTROL to centre. It must match its setting at recording."],
        ["Dull or pumping playback", "BDX must match the setting used to record."],
        ["Noisy recording", "Lower unused faders; turn up the source and use less gain later."],
        ["Distortion", "Lower TRIM first, then the fader. Keep peaks at +6 or less."],
        ["Keys do nothing", "POWER is off."],
        ["“Last playback pass” is greyed out", "Play the tape from stop, then press STOP and EJECT."],
        ["Effect return missing from the export", "Use <i>Last playback pass</i>; the whole-tape export has no live returns."],
        ["Sync will not lock", "Record the tone again with meter 4 between -10 and 0, BDX at SYNC."],
        ["A rebuilt program looks unchanged", "Quit the running copy and start it again."],
        ["The build stops with an error", "Install the tools for your system (see Installing), run make clean, then build again."],
        ["Not in the applications menu", "Run ./build.sh --install, then log out and in."],
    ]
    if BROWSER:
        gone = ("NO AUDIO SERVER", "A rebuilt program", "The build stops", "Not in the applications menu", "Hearing everything twice")
        rows = [r for r in rows if not r[0].lstrip("“").startswith(gone)]
        rows += [
            ["Playing back, the tape is silent (it was heard while recording)", "The channel’s INPUT must be at TAPE. Then channel fader, MASTER and MONITOR up. A message names what is missing."],
            ["Meters stay at zero, or the input list is empty", "The browser has not allowed the microphone. Use the camera or padlock icon in the address bar to allow it, then reload and press <i>Power up and use my microphone</i>."],
            ["No sound, with everything up", "Click PHONES, or use Setup &gt; Patch bay…, and pick the output you listen on."],
            ["Hearing everything twice, or a phasey echo", "Use only one monitor: your interface’s direct monitoring, or the recorder’s (Setup &gt; Direct monitoring unticked)."],
            ["Everything is late", "That is the browser. Use your interface’s direct monitoring and set Setup &gt; Overdub timing…"],
            ["My tapes are gone", "Tapes belong to one browser, one user account and one web address. Check you are in the same one, not a private window, and that site data has not been cleared."],
            ["EJECT saves nothing", "The browser may be blocking downloads for this site: allow them in the address bar."],
            ["The page looks old", "Reload it with Ctrl+Shift+R."],
        ]
    s += [grid(rows, [178, 266])]
    s += [NextPageTemplate("two")]

    # ---- 14 specs
    s += chapter("Specifications")
    s += [P("Figures from the software's own bench tests.")]
    s += [sub("Recorder")]
    s += [grid([["ITEM", "FIGURE"], ["Tape", "Type II, C-46 / C-60 / C-90"], ["Tracks", "4, one direction"],
                ["Speed", "9.5 cm/s"], ["Pitch control", "±10%"], ["Fast wind", "115 s for C-60"],
                ["Noise reduction", "BDX Type II, modelled"],
                ["Response, BDX off", "+1.9 dB at 63 Hz, -1.2 dB at 10 kHz, -2.9 dB at 14 kHz"],
                ["Distortion at 0", "0.9% (BDX off), 1.2% (on)"],
                ["Blank tape noise", "-48 dB (off), -104 dB (on), re 0"],
                ["Wow and flutter", "Modelled within 0.2%; not weighted-measured"],
                ["Erasure", "65 dB"]], [82, 130])]
    s += [sub("Mixer")]
    s += [grid([["ITEM", "FIGURE"], ["Inputs", "4 MIC/LINE, 2 XLR, guitar, 4 stereo, 2 sub"],
                ["Outputs", "Line, monitor, phones, 2 sends, sync"],
                ["TRIM gain", "0 to 43 dB"], ["Guitar TRIM gain", "0 to 40 dB"],
                ["EQ high", "Shelf, 10 kHz, about ±14 dB"], ["EQ low", "Shelf, 100 Hz, about ±13 dB"]],
               [82, 130])]
    if not BROWSER:
        s += [sub("System")]
        s += [grid([["ITEM", "FIGURE"], ["Audio connection", "JACK or PipeWire ports"],
                    ["Tape storage", "4 channels, 48 kHz floating point"],
                    ["Export", "WAV 16 / 24, FLAC 24, MP3"], ["Tested on", "Fedora 45; others build from source"],
                    ["Power", "Whatever your computer drinks"]], [82, 130])]
    else:
        s += [sub("System")]
        s += [grid([["ITEM", "FIGURE"], ["Audio connection", "The browser’s Web Audio, 16 channels each way"],
                    ["Tape storage", "4 tracks, 48 kHz floating point, in browser storage"],
                    ["Export", "WAV 16 / 24, MP3 192 kbps"],
                    ["Round trip delay", "About 45 to 100 ms (one machine)"],
                    ["Tested on", "Chromium on Fedora 45; other browsers not tried"],
                    ["Power", "Whatever your computer drinks"]], [82, 130])]

    s += [NextPageTemplate("one"), PageBreak(), P("Level chart", h2),
          Draw(230, draw_levels, "Nominal levels. The interface’s full scale (0 dBFS) on output is +6 dBV."),
          Spacer(1, 14),
          P("The meters read “0” at the reference recording level. Occasional peaks to +6 are welcome: that "
            "is the sound of tape. Constant +6 is the sound of tape complaining.", body)]

    s += [NextPageTemplate("one"), PageBreak(), P("Block diagram", h2),
          Draw(268, draw_flow, "Channels 1–4 are alike. Stereo and sub inputs join the L / R bus.")]
    s += [Spacer(1, 10), grid([
        ["SOURCE", "WHERE IT GOES"],
        ["MIC/LINE IN 1–4 (front)", "The same-numbered channel, when its INPUT is at MIC/LINE."],
        ["XLR L and R (rear)", "L feeds channels 1 and 3; R feeds 2 and 4. A plug in the channel’s front jack takes priority."],
        ["GUITAR IN (rear)", "Any channel whose INPUT is at GUITAR."],
        ["STEREO INPUTS 5-6, 7-8", "Main mix only. A lone plug in L feeds both sides; an empty 7-8 takes a copy of 5-6."],
        ["SUB IN L and R", "Main mix, ahead of MASTER."]], [130, 314])]

    # ---- track sheet
    s += [PageBreak()]
    t = P("TRACK SHEET", h1)
    t.toc = (0, "Track Sheet", 0)
    s += [t, Rule(), P("Print this page, one to a song. Future you will be grateful."), TrackSheet()]
    return s


def main():
    Manual(OUT).multiBuild(story())
    print(OUT)


if __name__ == "__main__":
    main()
