# Maakt navis-zero.png (90x90, RGBA) voor het startscherm van de CaPuZ: een vorm van gekleurde
# deeltjes met hoekhaken, in de vlakke stijl van de andere iconen. Alleen de standaardbibliotheek.
import math, struct, sys, zlib, colorsys
N, SS = 90, 4                                    # 90x90, 4x4 supersampling
W = N * SS
px = [[(0, 0, 0, 0)] * W for _ in range(W)]

def disc(cx, cy, r, col):
    for y in range(max(0, int(cy - r)), min(W, int(cy + r) + 1)):
        for x in range(max(0, int(cx - r)), min(W, int(cx + r) + 1)):
            if (x - cx) ** 2 + (y - cy) ** 2 <= r * r:
                px[y][x] = col

def rrect(x0, y0, x1, y1, r, col):
    for y in range(y0, y1):
        for x in range(x0, x1):
            dx = max(x0 + r - x, 0, x - (x1 - 1 - r)); dy = max(y0 + r - y, 0, y - (y1 - 1 - r))
            if dx * dx + dy * dy <= r * r:
                px[y][x] = col

def hue(h, l=0.60):
    r, g, b = colorsys.hls_to_rgb(h, l, 0.95)
    return (int(r * 255), int(g * 255), int(b * 255), 255)

S = SS
rrect(4 * S, 4 * S, 86 * S, 86 * S, 18 * S, (17, 20, 31, 255))          # donkere tegel
cx, cy = 45 * S, 45 * S
for i in range(14):                                                    # buitenring (cyaan/groen)
    a = i / 14 * 2 * math.pi
    disc(cx + math.cos(a) * 19 * S, cy + math.sin(a) * 19 * S, 2.6 * S, hue(0.48 if i % 3 else 0.33))
for i in range(8):                                                     # binnenring (blauw)
    a = i / 8 * 2 * math.pi + 0.3
    disc(cx + math.cos(a) * 11 * S, cy + math.sin(a) * 11 * S, 2.6 * S, hue(0.64))
for (dx, dy) in [(0, 0), (-4, 3), (4, -2), (2, 4), (-3, -4)]:          # kern (magenta)
    disc(cx + dx * S, cy + dy * S, 2.6 * S, hue(0.85))
for (x, y, h) in [(16, 22, 0.0), (72, 18, 0.16), (70, 70, 0.0), (20, 68, 0.16), (75, 44, 0.33)]:
    disc(x * S, y * S, 2.2 * S, hue(h))                                # losse soep
br, L, t = (210, 215, 225, 255), 8 * S, int(1.6 * S)                   # hoekhaken
a0, b0, a1, b1 = 20 * S, 20 * S, 70 * S, 70 * S
for (x, y, sx, sy) in [(a0, b0, 1, 1), (a1, b0, -1, 1), (a0, b1, 1, -1), (a1, b1, -1, -1)]:
    for k in range(L):
        for w in range(t):
            for (xx, yy) in [(x + sx * k, y + sy * w), (x + sx * w, y + sy * k)]:
                if 0 <= xx < W and 0 <= yy < W:
                    px[yy][xx] = br

rows = []
for y in range(N):                                                     # terugschalen (gemiddelde)
    row = bytearray([0])
    for x in range(N):
        acc = [0, 0, 0, 0]
        for yy in range(y * SS, y * SS + SS):
            for xx in range(x * SS, x * SS + SS):
                r, g, b, a = px[yy][xx]
                acc[0] += r * a; acc[1] += g * a; acc[2] += b * a; acc[3] += a
        a = acc[3]
        row += bytes((acc[0] // a, acc[1] // a, acc[2] // a, a // (SS * SS))) if a else bytes(4)
    rows.append(bytes(row))
def chunk(t, c): return struct.pack('>I', len(c)) + t + c + struct.pack('>I', zlib.crc32(t + c) & 0xffffffff)
png = b'\x89PNG\r\n\x1a\n' + chunk(b'IHDR', struct.pack('>IIBBBBB', N, N, 8, 6, 0, 0, 0)) + \
      chunk(b'IDAT', zlib.compress(b''.join(rows), 9)) + chunk(b'IEND', b'')
open(sys.argv[1] if len(sys.argv) > 1 else 'navis-zero.png', 'wb').write(png)
