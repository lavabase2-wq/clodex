import sys, re
# Usage : python make_logo.py <dessin.png> <sortie.png> <inutilisé> tools/logo-glyphs.png
import numpy as np
from PIL import Image, ImageDraw, ImageFilter
SRC, OUT, LOGOS = sys.argv[1], sys.argv[2], sys.argv[3]
a = np.array(Image.open(SRC).convert('L')).astype(np.float32)
H, W = a.shape
b = (a > 128).astype(np.uint8) * 255
CUT = 596
b[780:900, CUT-2:CUT+3] = 0                      # sépare les deux mains
from scipy import ndimage
lab, n = ndimage.label(b > 0)
sizes = ndimage.sum(np.ones_like(lab), lab, range(1, n + 1))
print('composantes', n, sorted(sizes.astype(int))[-4:])
big = np.argsort(sizes)[::-1][:2] + 1
cxs = [np.where(lab == k)[1].mean() for k in big]
L = lab == big[int(np.argmin(cxs))]               # personnage de gauche
Ld = np.array(Image.fromarray((L * 255).astype(np.uint8)).filter(ImageFilter.MaxFilter(9))) > 0
claude = np.array([0xD9, 0x77, 0x57], np.float32)   # terracotta Claude
codex = np.array([0xF4, 0xF4, 0xF1], np.float32)    # blanc
t = np.where(Ld, 0.0, 1.0)
# Poignée de main : passage en douceur d'une couleur à l'autre le long du bras.
yy, xx = np.mgrid[0:H, 0:W]
arm = (yy > 760) & (yy < 900) & (xx > CUT - 70) & (xx < CUT + 70)
s = np.clip((xx - (CUT - 55)) / 110.0, 0, 1); s = s * s * (3 - 2 * s)
t = np.where(arm, s, t)
rgb = claude[None, None, :] * (1 - t[..., None]) + codex[None, None, :] * t[..., None]
# Têtes : logo ChatGPT blanc dans la tête orange (gauche), logo Claude orange dans la tête blanche (droite).
GLYPHS = sys.argv[4] if len(sys.argv) > 4 else None
if GLYPHS:
    from scipy import ndimage
    g = Image.open(GLYPHS).convert('RGBA')
    gw = g.width // 2
    glyph = {'claude': g.crop((0, 0, gw, g.height)), 'openai': g.crop((gw, 0, 2 * gw, g.height))}
    dist = ndimage.distance_transform_edt(a > 128)
    def head(x0, x1, y0, y1):
        sub = dist[y0:y1, x0:x1]; y, x = np.unravel_index(sub.argmax(), sub.shape)
        return x0 + x, y0 + y, float(sub.max())
    for name, color, box in (('openai', codex, (330, 480, 720, 830)), ('claude', claude, (740, 880, 630, 760))):
        hx, hy, r = head(*box)
        size = int(r * 1.5)
        m = np.array(glyph[name].resize((size, size), Image.LANCZOS))[..., 3].astype(np.float32) / 255
        ys, xs = int(hy - size / 2), int(hx - size / 2)
        region = rgb[ys:ys + size, xs:xs + size]
        region[:] = region * (1 - m[..., None]) + color[None, None, :] * m[..., None]
out = np.dstack([rgb, a]).astype(np.uint8)
img = Image.fromarray(out, 'RGBA')
ys, xs = np.where(a > 8)
x0, y0, x1, y1 = xs.min(), ys.min(), xs.max(), ys.max()
cx, cy = (x0 + x1) / 2, (y0 + y1) / 2
side = int(max(x1 - x0, y1 - y0) * 1.16)
img = img.crop((int(cx - side / 2), int(cy - side / 2), int(cx + side / 2), int(cy + side / 2)))
img.save(OUT)
print('ok', img.size)
