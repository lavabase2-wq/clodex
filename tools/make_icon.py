"""Génère res/app.ico (logo Clodex) sans dépendance : deux anneaux entrelacés,
orange (Claude) et menthe (Codex), sur un carré arrondi sombre."""
import math, struct, sys, zlib

def lerp(a, b, t): return a + (b - a) * t

def sample(x, y):
    """Couleur RGBA (0..1) au point (x, y) dans [0,1]^2."""
    # Carré arrondi.
    r = 0.22
    dx = max(abs(x - 0.5) - (0.5 - r), 0); dy = max(abs(y - 0.5) - (0.5 - r), 0)
    if math.hypot(dx, dy) > r: return (0, 0, 0, 0)
    t = y
    bg = (lerp(0.075, 0.043, t), lerp(0.098, 0.059, t), lerp(0.149, 0.090, t))
    col = list(bg)
    ring_r, ring_w = 0.205, 0.075
    c1, c2 = (0.385, 0.5), (0.615, 0.5)
    orange, mint = (0.851, 0.467, 0.341), (0.204, 0.827, 0.600)
    d1 = abs(math.hypot(x - c1[0], y - c1[1]) - ring_r)
    d2 = abs(math.hypot(x - c2[0], y - c2[1]) - ring_r)
    in1, in2 = d1 < ring_w / 2, d2 < ring_w / 2
    # Entrelacement : en haut l'orange passe devant, en bas le menthe.
    if in1 and in2:
        front = orange if y < 0.5 else mint
        col = list(front)
    elif in1: col = list(orange)
    elif in2: col = list(mint)
    else:
        # Liseré sombre autour des anneaux pour l'effet « dessus/dessous ».
        pass
    if (in1 and in2) is False and (in1 or in2):
        # Ombre de croisement : assombrit l'anneau du dessous près de l'autre.
        other = d2 if in1 else d1
        under = (in1 and y >= 0.5) or (in2 and y < 0.5)
        if under and other < ring_w / 2 + 0.025:
            col = [c * 0.45 for c in col]
    return (col[0], col[1], col[2], 1.0)

def render(size, ss=4):
    rows = []
    for py in range(size):
        row = bytearray([0])
        for px in range(size):
            acc = [0.0] * 4
            for sy in range(ss):
                for sx in range(ss):
                    r, g, b, a = sample((px + (sx + .5) / ss) / size, (py + (sy + .5) / ss) / size)
                    acc[0] += r * a; acc[1] += g * a; acc[2] += b * a; acc[3] += a
            n = ss * ss; a = acc[3] / n
            if a > 0:
                row += bytes([round(acc[0] / acc[3] * 255), round(acc[1] / acc[3] * 255), round(acc[2] / acc[3] * 255), round(a * 255)])
            else:
                row += bytes(4)
        rows.append(bytes(row))
    raw = b"".join(rows)
    def chunk(t, d): return struct.pack(">I", len(d)) + t + d + struct.pack(">I", zlib.crc32(t + d) & 0xffffffff)
    return (b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", struct.pack(">IIBBBBB", size, size, 8, 6, 0, 0, 0))
            + chunk(b"IDAT", zlib.compress(raw, 9)) + chunk(b"IEND", b""))

def main(out_ico, out_png):
    sizes = [16, 24, 32, 48, 64, 256]
    pngs = [render(s) for s in sizes]
    header = struct.pack("<HHH", 0, 1, len(sizes))
    offset = 6 + 16 * len(sizes)
    entries, data = b"", b""
    for s, p in zip(sizes, pngs):
        entries += struct.pack("<BBBBHHII", s % 256, s % 256, 0, 0, 1, 32, len(p), offset + len(data))
        data += p
    open(out_ico, "wb").write(header + entries + data)
    open(out_png, "wb").write(render(128))

if __name__ == "__main__":
    main(sys.argv[1], sys.argv[2])
