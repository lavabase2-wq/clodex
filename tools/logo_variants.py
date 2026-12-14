"""Variantes du logo Clodex (deux personnages qui se tiennent la main).

Usage : python logo_variants.py <dessin.png> <logo-glyphs.png> <dossier de sortie>
Produit une image par variante (512 px) et une planche « planche.png ».
"""
import os
import sys

import numpy as np
from PIL import Image, ImageDraw, ImageFilter, ImageFont
from scipy import ndimage

SRC, GLYPHS, OUT = sys.argv[1], sys.argv[2], sys.argv[3]
os.makedirs(OUT, exist_ok=True)

# ---------------------------------------------------------------- formes de base
a = np.array(Image.open(SRC).convert('L')).astype(np.float32) / 255
H, W = a.shape
b = a > 0.5
CUT = 596
bc = b.copy()
bc[780:900, CUT - 2:CUT + 3] = False
lab, n = ndimage.label(bc)
sizes = ndimage.sum(np.ones_like(lab), lab, range(1, n + 1))
big = np.argsort(sizes)[::-1][:2] + 1
left_id = big[int(np.argmin([np.where(lab == k)[1].mean() for k in big]))]
Lm = np.array(Image.fromarray(((lab == left_id) * 255).astype(np.uint8)).filter(ImageFilter.MaxFilter(9))) > 0
yy, xx = np.mgrid[0:H, 0:W]
arm = (yy > 760) & (yy < 900) & (xx > CUT - 70) & (xx < CUT + 70)
s = np.clip((xx - (CUT - 55)) / 110.0, 0, 1)
s = s * s * (3 - 2 * s)
side = np.where(arm, s, np.where(Lm, 0.0, 1.0))  # 0 = personnage de gauche, 1 = de droite

dist = ndimage.distance_transform_edt(b)
def head(x0, x1, y0, y1):
    sub = dist[y0:y1, x0:x1]
    y, x = np.unravel_index(sub.argmax(), sub.shape)
    return x0 + x, y0 + y, float(sub.max())
HEADS = {'left': head(330, 480, 720, 830), 'right': head(740, 880, 630, 760)}
g = Image.open(GLYPHS).convert('RGBA')
gw = g.width // 2
GLYPH = {'claude': g.crop((0, 0, gw, g.height)), 'openai': g.crop((gw, 0, 2 * gw, g.height))}

ys_, xs_ = np.where(a > 0.03)
cx, cy = (xs_.min() + xs_.max()) / 2, (ys_.min() + ys_.max()) / 2
SIDE = int(max(xs_.max() - xs_.min(), ys_.max() - ys_.min()) * 1.16)
BOX = (int(cx - SIDE / 2), int(cy - SIDE / 2), int(cx + SIDE / 2), int(cy + SIDE / 2))

def hexc(h):
    h = h.lstrip('#')
    return np.array([int(h[i:i + 2], 16) for i in (0, 2, 4)], np.float32)

CLAUDE, WHITE, DARK, CREAM = hexc('#D97757'), hexc('#F4F4F1'), hexc('#0E131D'), hexc('#F3EEE6')
OAI_GREEN, GOLD, INK = hexc('#10A37F'), hexc('#F5B942'), hexc('#1B1B1F')

# ---------------------------------------------------------------- rendu des personnages
def figures(left, right, heads=('openai', 'claude'), head_cols=None, alpha=None, blend=True, mirror=False):
    """Calque RGBA (carré) : couleurs par personnage, logos dans les têtes."""
    t = side if blend else (side > 0.5).astype(np.float32)
    if callable(left):
        rgb = left(t)
    else:
        rgb = left[None, None, :] * (1 - t[..., None]) + right[None, None, :] * t[..., None]
    rgb = rgb.copy()
    if heads:
        hc = head_cols or (right, left)
        for (name, col), key in zip(zip(heads, hc), ('left', 'right')):
            if not name:
                continue
            hx, hy, r = HEADS[key]
            size = int(r * 1.5)
            m = np.array(GLYPH[name].resize((size, size), Image.LANCZOS))[..., 3].astype(np.float32) / 255
            y0, x0 = int(hy - size / 2), int(hx - size / 2)
            reg = rgb[y0:y0 + size, x0:x0 + size]
            reg[:] = reg * (1 - m[..., None]) + col[None, None, :] * m[..., None]
    al = a if alpha is None else alpha
    img = Image.fromarray(np.dstack([np.clip(rgb, 0, 255), al * 255]).astype(np.uint8), 'RGBA').crop(BOX)
    if mirror:
        img = img.transpose(Image.FLIP_LEFT_RIGHT)
    return img

def outline_alpha(width=10):
    inner = ndimage.binary_erosion(b, iterations=width)
    return np.clip(a - inner.astype(np.float32), 0, 1)

def tile(fig, bg, size=512, pad=0.07, shape='squircle', grad=None, glow=None, grain=0):
    ss = size * 2
    base = Image.new('RGBA', (ss, ss), (0, 0, 0, 0))
    m = Image.new('L', (ss, ss), 0)
    d = ImageDraw.Draw(m)
    if shape == 'squircle':
        d.rounded_rectangle((0, 0, ss - 1, ss - 1), radius=int(ss * 0.22), fill=255)
    elif shape == 'circle':
        d.ellipse((0, 0, ss - 1, ss - 1), fill=255)
    else:
        d.rectangle((0, 0, ss - 1, ss - 1), fill=255)
    if bg is not None or grad is not None:
        if grad is not None:
            t = np.linspace(0, 1, ss)[:, None, None]
            arr = grad[0][None, None, :] * (1 - t) + grad[1][None, None, :] * t
            fill = Image.fromarray(np.repeat(arr, ss, axis=1).astype(np.uint8), 'RGB').convert('RGBA')
        else:
            fill = Image.new('RGBA', (ss, ss), tuple(int(v) for v in bg) + (255,))
        base.paste(fill, (0, 0), m)
    inner = int(ss * (1 - 2 * pad))
    f = fig.resize((inner, inner), Image.LANCZOS)
    off = ((ss - inner) // 2, (ss - inner) // 2)
    if glow is not None:
        gl = Image.new('RGBA', (ss, ss), (0, 0, 0, 0))
        gl.alpha_composite(f, off)
        gl = gl.filter(ImageFilter.GaussianBlur(ss * 0.03))
        for _ in range(glow):
            base.alpha_composite(gl)
    base.alpha_composite(f, off)
    if grain:
        rng = np.random.default_rng(3)
        arr = np.array(base).astype(np.float32)
        noise = rng.normal(0, grain, (ss, ss, 1))
        arr[..., :3] = np.clip(arr[..., :3] + noise * (arr[..., 3:4] / 255), 0, 255)
        base = Image.fromarray(arr.astype(np.uint8), 'RGBA')
    return base.resize((size, size), Image.LANCZOS)

FONT = 'C:/Windows/Fonts/segoeuib.ttf'
def lockup(fig, bg, text_col, vertical=False, size=(1024, 512)):
    w, h = size if not vertical else (512, 640)
    img = Image.new('RGBA', (w * 2, h * 2), tuple(int(v) for v in bg) + (255,))
    d = ImageDraw.Draw(img)
    font = ImageFont.truetype(FONT, 150 if not vertical else 120)
    if vertical:
        s = int(w * 2 * 0.72)
        img.alpha_composite(fig.resize((s, s), Image.LANCZOS), ((w * 2 - s) // 2, 40))
        tw = d.textlength('Clodex', font=font)
        d.text(((w * 2 - tw) / 2, s + 40), 'Clodex', font=font, fill=tuple(int(v) for v in text_col))
    else:
        s = int(h * 2 * 0.86)
        img.alpha_composite(fig.resize((s, s), Image.LANCZOS), (40, (h * 2 - s) // 2))
        d.text((s + 70, h - 105), 'Clodex', font=font, fill=tuple(int(v) for v in text_col))
    return img.resize((w, h), Image.LANCZOS)

# ---------------------------------------------------------------- variantes
grad_lr = lambda c1, c2: (lambda t: None)
def continuous(c1, c2):
    # Dégradé horizontal continu sur les deux personnages.
    tx = np.clip((xx - 170) / (980 - 170), 0, 1)[..., None]
    return lambda t: c1[None, None, :] * (1 - tx) + c2[None, None, :] * tx

V = []
def add(name, img):
    V.append((name, img))
    img.save(os.path.join(OUT, f'{len(V):02d}-{name}.png'))

base = figures(CLAUDE, WHITE)
add('original-sombre', tile(base, DARK))
add('couleurs-inversees', tile(figures(WHITE, CLAUDE, head_cols=(CLAUDE, WHITE), heads=('openai', 'claude')), DARK))
add('miroir', tile(figures(CLAUDE, WHITE, mirror=True), DARK))
add('sans-logos', tile(figures(CLAUDE, WHITE, heads=None), DARK))
add('logos-a-leur-place', tile(figures(CLAUDE, WHITE, heads=('claude', 'openai'), head_cols=(WHITE, CLAUDE)), DARK))
add('fond-creme', tile(figures(CLAUDE, INK, head_cols=(CREAM, CREAM)), CREAM))
add('fond-orange', tile(figures(WHITE, INK, head_cols=(CLAUDE, CLAUDE)), CLAUDE))
add('monochrome-blanc', tile(figures(WHITE, WHITE, head_cols=(DARK, DARK)), DARK))
add('monochrome-noir', tile(figures(INK, INK, head_cols=(WHITE, WHITE)), WHITE))
add('claude-vs-openai-vert', tile(figures(CLAUDE, OAI_GREEN, head_cols=(WHITE, WHITE)), DARK))
add('degrade-continu', tile(figures(continuous(CLAUDE, WHITE), None, head_cols=(DARK, DARK)), DARK))
add('fond-degrade', tile(figures(WHITE, WHITE, head_cols=(CLAUDE, hexc('#3a2a5e'))), None, grad=(hexc('#E58A5F'), hexc('#3A2A5E'))))
add('neon', tile(figures(hexc('#FF8A4C'), hexc('#FFFFFF'), head_cols=(DARK, DARK)), hexc('#07090E'), glow=3))
add('contour', tile(figures(CLAUDE, WHITE, heads=None, alpha=outline_alpha(9)), DARK))
add('badge-rond', tile(figures(CLAUDE, WHITE), DARK, shape='circle', pad=0.12))
add('papier-grain', tile(figures(CLAUDE, INK, head_cols=(CREAM, CREAM)), CREAM, grain=14))
add('or-et-encre', tile(figures(GOLD, WHITE, head_cols=(INK, INK)), INK))
add('sans-fond', tile(base, None, pad=0.02))

lock_h = lockup(base, DARK, WHITE)
lock_h.save(os.path.join(OUT, f'{len(V) + 1:02d}-lockup-horizontal.png'))
lock_v = lockup(base, DARK, WHITE, vertical=True)
lock_v.save(os.path.join(OUT, f'{len(V) + 2:02d}-lockup-vertical.png'))
lock_l = lockup(figures(CLAUDE, INK, head_cols=(CREAM, CREAM)), CREAM, INK)
lock_l.save(os.path.join(OUT, f'{len(V) + 3:02d}-lockup-clair.png'))

# ---------------------------------------------------------------- planche
cols, cell, lab_h = 6, 240, 34
rows = (len(V) + cols - 1) // cols
sheet = Image.new('RGB', (cols * cell, rows * (cell + lab_h) + 320), (22, 26, 34))
d = ImageDraw.Draw(sheet)
f = ImageFont.truetype('C:/Windows/Fonts/segoeui.ttf', 15)
checker = Image.new('RGB', (cell - 30, cell - 30), (60, 66, 78))
for i, (name, img) in enumerate(V):
    x, y = (i % cols) * cell, (i // cols) * (cell + lab_h)
    sheet.paste(checker, (x + 15, y + 15))
    im = img.resize((cell - 30, cell - 30), Image.LANCZOS)
    sheet.paste(im, (x + 15, y + 15), im)
    label = f'{i + 1}. {name}'
    d.text((x + 15, y + cell - 8), label, font=f, fill=(200, 206, 218))
y = rows * (cell + lab_h) + 10
for k, im in enumerate((lock_h, lock_l)):
    t = im.resize((560, 280), Image.LANCZOS)
    sheet.paste(t, (15 + k * 580, y), t)
d.text((15, y + 284), f'{len(V) + 1}. lockup horizontal', font=f, fill=(200, 206, 218)); d.text((595, y + 284), f'{len(V) + 3}. lockup clair', font=f, fill=(200, 206, 218))
sheet.save(os.path.join(OUT, 'planche.png'))
print('variantes', len(V) + 3)
