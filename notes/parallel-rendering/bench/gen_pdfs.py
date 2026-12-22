"""Generates images.pdf, vector.pdf, mixed.pdf and text.pdf in the current directory.
Needs reportlab, numpy, pillow. Do not commit the output (tens of MB)."""
import random
import numpy as np
from PIL import Image
from reportlab.lib.colors import CMYKColor, Color
from reportlab.lib.utils import ImageReader
from reportlab.pdfgen import canvas

rng = np.random.default_rng(1)
random.seed(1)
FONTS = ["Helvetica", "Times-Roman", "Courier", "Helvetica-Bold", "Times-Italic"]


def noise(h, w):
    return Image.fromarray(np.cumsum(rng.integers(-3, 4, (h, w, 3)), axis=1).astype("uint8"))


c = canvas.Canvas("images.pdf", pageCompression=1)
for p in range(16):
    c.drawImage(ImageReader(noise(2200, 1600)), 30, 30, 530, 780)
    c.showPage()
c.save()

c = canvas.Canvas("vector.pdf", pageCompression=1)
for p in range(16):
    for i in range(6000):
        x, y = random.random() * 560, random.random() * 800
        c.setStrokeColorRGB(random.random(), 0, 0)
        c.bezier(x, y, x + 20, y + 9, x + 5, y + 30, x + random.random() * 40, y + 20)
    c.showPage()
c.save()

# Transparency, CMYK, text in several fonts, links, annotations and form fields on every page
c = canvas.Canvas("mixed.pdf", pageCompression=1)
for p in range(24):
    c.drawImage(ImageReader(noise(700, 700)), 300, 500, 250, 250)
    for i in range(500):
        x, y, r = random.random() * 560, random.random() * 800, random.random() * 40
        if i % 2:
            c.setFillColor(Color(random.random(), random.random(), random.random(), alpha=0.3))
        else:
            c.setFillColor(CMYKColor(random.random(), random.random(), random.random(), 0.1, alpha=0.5))
        c.circle(x, y, r, stroke=0, fill=1)
    c.setFillColorRGB(0, 0, 0)
    for l in range(60):
        c.setFont(FONTS[l % len(FONTS)], 9)
        c.drawString(40, 780 - l * 12, f"page {p} line {l} " + "".join(random.choice("abcdefgh ijklmnop") for _ in range(80)))
    c.linkURL("https://example.org/%d" % p, (40, 700, 200, 720))
    c.textAnnotation("a note on page %d" % p, Rect=(250, 100, 280, 130))
    c.highlightAnnotation("highlight", Rect=(40, 300, 300, 330))
    c.acroForm.textfield(name="t%d" % p, x=60, y=60, width=200, height=24, value="field %d" % p)
    c.acroForm.checkbox(name="c%d" % p, x=300, y=60, checked=bool(p % 2))
    c.showPage()
c.save()

random.seed(2)
c = canvas.Canvas("text.pdf", pageCompression=1)
for p in range(24):
    for l in range(95):
        c.setFont(FONTS[(l // 19) % 5], 7.5)
        c.drawString(30, 815 - l * 8.3, "".join(random.choice("etaoinshrdlucmfw    ") for _ in range(140)))
    c.showPage()
c.save()
