#!/usr/bin/env python3
"""The worlds of the Incursion, 2048 x 1024, wrapped round a sphere: assets/tex/pl_N.jpg (colour) and pd_N.jpg (r, g = slope, b = water below
a quarter, or light of its own above it).   python3 tools/make_planets.py <three-globe>/example assets/tex
0 is the real Earth: NASA's Blue Marble, night lights and topography (public domain), as packed with the npm module three-globe (MIT), which also has
the clouds (pd_4). 1 lava, 2 ice, 3 the dark world and 4 the sky are worked out here."""
import os, sys
import numpy as np
from PIL import Image
Image.MAX_IMAGE_PIXELS = None
src, out = sys.argv[1], sys.argv[2]
W, H = 2048, 1024
lon = (np.arange(W) + 0.5) / W * 2 * np.pi; lat = (np.arange(H) + 0.5) / H * np.pi
P = np.stack([np.sin(lat)[:, None] * np.cos(lon)[None], np.repeat(np.cos(lat)[:, None], W, 1), np.sin(lat)[:, None] * np.sin(lon)[None]], -1).astype(np.float32)

def hsh(x, y, z, s):
    h = (x * 374761393 + y * 668265263 + z * 1442695041 + s * 1274126177) & 0xffffffff
    h = ((h ^ (h >> 13)) * 1274126177) & 0xffffffff
    return ((h ^ (h >> 16)) & 0xffff).astype(np.float32) / 65535
def noise(p, s=0):
    f = np.floor(p); t = p - f; t = t * t * t * (t * (t * 6 - 15) + 10); i = f.astype(np.int64) + 1000
    r = 0
    for a in (0, 1):
        for b in (0, 1):
            for c in (0, 1):
                w = (t[..., 0] if a else 1 - t[..., 0]) * (t[..., 1] if b else 1 - t[..., 1]) * (t[..., 2] if c else 1 - t[..., 2])
                r = r + w * hsh(i[..., 0] + a, i[..., 1] + b, i[..., 2] + c, s)
    return r
R = np.array([[0.36, 0.48, -0.8], [-0.8, 0.6, 0], [0.48, 0.64, 0.6]], np.float32)
def fbm(p, n=9, s=0, gain=0.52, ridged=False):
    r, a, t = 0, 1.0, 0
    for k in range(n):
        p = p @ R.T; v = noise(p, s + k)
        if ridged: v = (1 - np.abs(v * 2 - 1)) ** 2
        r = r + a * v; t += a; a *= gain; p = p * 2.03 + 3.7
    return r / t
def warp(p, k, f, s): return p + k * (np.stack([fbm(p * f, 5, s), fbm(p * f + 9, 5, s + 20), fbm(p * f + 21, 5, s + 40)], -1) - 0.5)
def step(a, b, x): t = np.clip((x - a) / (b - a), 0, 1); return t * t * (3 - 2 * t)
def mix(a, b, t): t = t[..., None]; return np.asarray(a, np.float32) * (1 - t) + np.asarray(b, np.float32) * t
def craters(n, big, small, seed):   # bowls with a rim, thrown out rays round the youngest
    rng = np.random.default_rng(seed); h = np.zeros((H, W), np.float32); ray = np.zeros((H, W), np.float32)
    for i in range(n):
        d = rng.normal(size=3); d /= np.linalg.norm(d); r = min(big, small * (rng.random() + 1e-3) ** -0.55)
        th = np.arccos(np.clip(d[1], -1, 1)); y0, y1 = int(max(0, (th - 5 * r) / np.pi * H)), int(min(H, (th + 5 * r) / np.pi * H + 1))
        q = np.arccos(np.clip(P[y0:y1] @ d.astype(np.float32), -1, 1)) / r
        b = np.where(q < 1, (q * q - 1) * 0.9 + 0.35 * step(0.7, 1, q), 0.35 * np.exp(-(q - 1) * 3.2))
        h[y0:y1] += b * r ** 0.8 * (q < 5)
        if i % 9 == 0 and r > small * 1.8: ray[y0:y1] += np.exp(-q * 0.9) * (q > 0.9)
    return h, ray
def save(k, col, high=None, own=None, slope=1.0):
    if col is not None: Image.fromarray((np.clip(col, 0, 1) * 255 + 0.5).astype(np.uint8)).save(f"{out}/pl_{k}.jpg", quality=90)
    if high is None: return
    dx = (np.roll(high, -1, 1) - np.roll(high, 1, 1)) * W / (4 * np.pi) / np.maximum(0.12, np.sin(lat))[:, None]
    dy = np.gradient(high, axis=0) * H / np.pi
    m = 1 / np.sqrt(1 + (dx * dx + dy * dy) * slope * slope)
    d = np.stack([0.5 - 0.5 * dx * slope * m, 0.5 - 0.5 * dy * slope * m, own], -1)
    Image.fromarray((np.clip(d, 0, 1) * 255 + 0.5).astype(np.uint8)).save(f"{out}/pd_{k}.jpg", quality=92, subsampling=0)
def load(f, mode="RGB"): return np.asarray(Image.open(os.path.join(src, f)).convert(mode).resize((W, H), Image.LANCZOS), np.float32) / 255

# ---- 0: Earth
day, night, topo, water = load("img/earth-blue-marble.jpg"), load("img/earth-night.jpg"), load("img/earth-topology.png", "L"), load("img/earth-water.png", "L")
fine = fbm(P * 60, 5, 3) - 0.5
city = np.clip((night[..., 0] - night[..., 2] * 0.62) * 2.6, 0, 1)
sea = step(0.4, 0.6, water) * step(-0.02, 0.06, day[..., 2] - day[..., 0])
col = day * (1 + fine[..., None] * 0.25 * (1 - sea[..., None])); col = mix(col, day * [0.85, 0.95, 1.0] + [0.0, 0.012, 0.03], sea)
save(0, col, topo * 0.085 + fine * 0.004 * (1 - sea), np.where(sea > 0.5, 0.0, 0.25 + 0.75 * city), 1.0)
# ---- pd_4: clouds
cl = np.asarray(Image.open(os.path.join(src, "clouds/clouds.png")).convert("RGBA").resize((W, H), Image.LANCZOS), np.float32) / 255
c = np.clip(cl[..., 3], 0, 1); edge = step(0, 24, np.arange(H)) * step(0, 24, H - 1 - np.arange(H)); c = c * edge[:, None]
c = np.clip(c * (0.85 + 0.5 * (fbm(P * 28, 6, 60) - 0.35)), 0, 1); Image.fromarray((c * 255).astype(np.uint8)).convert("RGB").save(f"{out}/pd_4.jpg", quality=90)
# ---- 1: lava
q = warp(P * 2.2, 0.9, 1.6, 100); land = fbm(q, 9, 110); cr, _ = craters(260, 0.10, 0.012, 5)
vein = fbm(warp(P * 3.4, 0.7, 2.0, 130), 7, 140, ridged=True); thin = fbm(warp(P * 9, 0.5, 2.0, 150), 6, 160, ridged=True)
high = (land - 0.5) * 0.30 + cr * 0.22 + fbm(P * 14, 7, 170, ridged=True) * 0.035
low = 1 - step(0.40, 0.56, land)
seas = 1 - step(0.385, 0.42, land + 0.05 * (fbm(P * 11, 5, 180) - 0.5)); crust = step(0.45, 0.62, fbm(warp(P * 16, 0.6, 1.5, 190), 6, 195))
fire = np.clip(seas * (1 - 0.8 * crust) + step(0.57, 0.72, vein) * (0.25 + 0.75 * low) + step(0.60, 0.76, thin) * low * 0.5, 0, 1)
col = mix([0.10, 0.085, 0.08], [0.34, 0.25, 0.20], step(0.42, 0.66, land + 0.10 * (fbm(P * 20, 6, 200) - 0.5))); col = mix(col, [0.40, 0.33, 0.26], step(0.55, 0.75, fbm(P * 5, 8, 210)) * 0.5)
col = mix(col, [0.05, 0.04, 0.04], np.clip(seas * 0.9 + fire * 0.4, 0, 1)); save(1, col * (0.75 + 0.5 * fbm(P * 40, 5, 220))[..., None], high, 0.25 + 0.75 * fire, 0.40)
# ---- 2: ice
cr, ray = craters(130, 0.07, 0.010, 9); q = warp(P * 2.0, 0.6, 1.5, 300); land = fbm(q, 9, 310); line = np.zeros((H, W), np.float32); rng = np.random.default_rng(3)
wob = fbm(P * 3, 6, 320) - 0.5
for i in range(85):   # long arcs across half the world: the ice has broken and healed
    n = rng.normal(size=3); n /= np.linalg.norm(n); o = rng.uniform(-0.5, 0.5); w = rng.uniform(0.0016, 0.006); m = rng.normal(size=3); m /= np.linalg.norm(m)
    d = np.abs(P @ n.astype(np.float32) - o + wob * rng.uniform(0.05, 0.22)); line = np.maximum(line, np.exp(-(d / w) ** 2) * step(-0.5, 0.2, P @ m.astype(np.float32)) * rng.uniform(0.35, 1))
mott = step(0.52, 0.66, fbm(warp(P * 6, 0.8, 1.5, 330), 8, 340))
col = mix([0.60, 0.73, 0.82], [0.90, 0.94, 0.96], step(0.38, 0.62, land)); col = mix(col, [0.62, 0.52, 0.44], mott * 0.40); col = mix(col, [0.36, 0.25, 0.20], line * 0.62); col = mix(col, [0.96, 0.98, 1.0], np.clip(ray, 0, 0.7))
high = (land - 0.5) * 0.12 + cr * 0.20 - line * 0.006 + fbm(P * 22, 7, 350, ridged=True) * 0.016
save(2, col * (0.86 + 0.28 * fbm(P * 50, 5, 360))[..., None], high, np.full((H, W), 0.27), 0.55)
# ---- 3: the dark world
cr, ray = craters(900, 0.16, 0.012, 21); land = fbm(warp(P * 2.4, 0.8, 1.5, 400), 9, 410); vein = fbm(warp(P * 2.6, 1.0, 1.7, 420), 7, 430, ridged=True)
col = mix([0.085, 0.075, 0.10], [0.30, 0.27, 0.33], step(0.38, 0.66, land)); col = mix(col, [0.44, 0.40, 0.46], np.clip(ray, 0, 0.6))
glow = step(0.58, 0.74, vein) * step(0.42, 0.56, fbm(P * 2, 5, 440)); save(3, col * (0.7 + 0.6 * fbm(P * 40, 6, 450))[..., None], (land - 0.5) * 0.2 + cr * 0.30 + fbm(P * 18, 6, 460) * 0.03, 0.25 + 0.75 * glow, 0.45)
# ---- 4: the sky: the band of the galaxy with its dust, and far too many stars
ax = np.array([0.42, 0.62, 0.66], np.float32); ax /= np.linalg.norm(ax); s = P @ ax + 0.10 * (fbm(P * 2, 5, 500) - 0.5); core = 0.45 + 0.55 * step(-0.6, 1, P @ np.array([0.75, -0.65, 0.13], np.float32))
band = np.exp(-(s / 0.20) ** 2) * core; dust = step(0.44, 0.64, fbm(warp(P * 4, 0.8, 1.5, 510), 8, 520)) * np.exp(-(s / 0.10) ** 2)
c = band * (0.35 + 0.9 * fbm(P * 7, 7, 530)) * (1 - 0.85 * dust); col = c[..., None] * np.array([0.30, 0.29, 0.31]) + (np.exp(-(s / 0.08) ** 2) * core * (1 - dust))[..., None] * np.array([0.10, 0.075, 0.05])
rng = np.random.default_rng(8); dens = 0.0045 + 0.03 * band; area = np.sin(lat)[:, None]; st = (rng.random((H, W)) < dens * area) * (0.15 + 0.85 * rng.random((H, W)) ** 7); tint = 0.85 + 0.3 * (rng.random((H, W, 1)) - 0.5) * np.array([1, 0.1, -1])
save(4, col + st[..., None] * tint * 0.9)
