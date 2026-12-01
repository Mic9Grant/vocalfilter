# © 2026 Danvion Michael Grant — all rights reserved
# Generates Assets/background.jpg (2x window size) for Vocal Filter
import numpy as np
from PIL import Image, ImageDraw, ImageFilter
W, H = 2000, 1280
y, x = np.mgrid[0:H, 0:W].astype(np.float32)
img = np.zeros((H, W, 3), np.float32)
# deep blue-black base gradient
img[..., 0] = 8 + 6 * (y / H); img[..., 1] = 12 + 10 * (y / H); img[..., 2] = 22 + 18 * (y / H)
def glow(cx, cy, r, col, a):
    d = np.sqrt((x - cx) ** 2 + (y - cy) ** 2) / r
    g = np.exp(-d * d) * a
    for i in range(3): img[..., i] += g * col[i]
glow(1500, 180, 700, (31, 230, 245), 0.36)   # cyan
glow(300, 1150, 800, (255, 61, 142), 0.30)   # pink
glow(1000, 700, 900, (60, 40, 160), 0.22)    # violet core
# vocal waveform ribbons
rng = np.random.default_rng(3)
lay = Image.new('RGBA', (W, H), (0, 0, 0, 0)); d = ImageDraw.Draw(lay)
for k in range(9):
    pts = []
    amp = 60 + 25 * k; ph = rng.uniform(0, 6.28); f = 0.004 + 0.0007 * k
    for xx in range(0, W + 10, 8):
        env = max(0.0, np.sin(np.pi * min(xx, W) / W)) ** 1.5
        yy = 720 + (k - 4) * 18 + amp * env * np.sin(xx * f + ph) * np.sin(xx * 0.0011 + k)
        pts.append((xx, yy))
    col = (31, 230, 245, 60) if k % 2 == 0 else (255, 61, 142, 50)
    d.line(pts, fill=col, width=4)
lay = lay.filter(ImageFilter.GaussianBlur(1.5))
# subtle grid
grid = Image.new('RGBA', (W, H), (0, 0, 0, 0)); g = ImageDraw.Draw(grid)
for gx in range(0, W, 80): g.line([(gx, 0), (gx, H)], fill=(255, 255, 255, 7), width=1)
for gy in range(0, H, 80): g.line([(0, gy), (W, gy)], fill=(255, 255, 255, 7), width=1)
base = Image.fromarray(np.clip(img, 0, 255).astype(np.uint8)).convert('RGBA')
base = Image.alpha_composite(base, grid); base = Image.alpha_composite(base, lay)
# vignette
v = np.sqrt(((x - W / 2) / (W / 2)) ** 2 + ((y - H / 2) / (H / 2)) ** 2)
vig = np.clip(1.0 - 0.35 * v ** 2, 0.45, 1.0)
arr = np.asarray(base.convert('RGB')).astype(np.float32) * vig[..., None]
Image.fromarray(np.clip(arr, 0, 255).astype(np.uint8)).save('../Assets/background.jpg', quality=88)
print('ok')
