#!/usr/bin/env python3
"""Generates every environment texture (all original, procedural): assets/tex/mat_NN.jpg (colour), nrm_NN.jpg (normal xy + roughness)
and dec_NN.png (decals with alpha). Needs numpy + pillow. Layer order must match enum MatLayer / DecalLayer in src/render/materials.h."""
import numpy as np, sys, os, math
from multiprocessing import Pool
from PIL import Image, ImageDraw, ImageFont, ImageFilter
N = 512
OUT = sys.argv[1] if len(sys.argv) > 1 else "assets/tex"
Y, X = np.mgrid[0:N, 0:N] / N

def fbm(seed, beta=1.8, lo=1, hi=N):
    r = np.random.default_rng(seed)
    f = np.fft.fft2(r.standard_normal((N, N)))
    k = np.hypot(np.fft.fftfreq(N)[:, None] * N, np.fft.fftfreq(N)[None] * N); k[0, 0] = 1
    a = k ** (-beta); a[(k < lo) | (k > hi)] = 0; a[0, 0] = 0
    o = np.fft.ifft2(f * a).real
    return np.clip(o / (o.std() * 5) + .5, 0, 1)
def streak(seed, sx, sy, beta=1.2):
    r = np.random.default_rng(seed); f = np.fft.fft2(r.standard_normal((N, N)))
    k = np.hypot(np.fft.fftfreq(N)[:, None] * N * sx, np.fft.fftfreq(N)[None] * N * sy); k[0, 0] = 1
    o = np.fft.ifft2(f * np.where(k < 1, 1, k) ** (-beta)).real
    return np.clip((o - o.mean()) / (o.std() * 5) + .5, 0, 1)
def ss(a, b, x): t = np.clip((x - a) / (b - a), 0, 1); return t * t * (3 - 2 * t)
def lerp(a, b, t): t = t[..., None] if np.ndim(t) == 2 and np.ndim(a) != 2 else t; return a * (1 - t) + b * t
def rgb(r, g, b): return np.ones((N, N, 3)) * np.array([r, g, b])
def edge(nx, ny, ox=0.0):
    """distance to the nearest cell border in cell-height units, plus cell ids; ox shifts odd rows"""
    v = Y * ny; row = np.floor(v); u = X * nx + ox * (row % 2); col = np.floor(u)
    fu, fv = u - col, v - row
    return np.minimum(np.minimum(fu, 1 - fu) * ny / nx, np.minimum(fv, 1 - fv)), col % nx, row, fu, fv
def cellrand(c, r, seed): 
    t = np.random.default_rng(seed).random((64, 64)); return t[r.astype(int) % 64, c.astype(int) % 64]
def dots(points, rad):
    d = np.full((N, N), 9.0)
    for px, py in points:
        dx = np.abs(X - px); dy = np.abs(Y - py); d = np.minimum(d, np.hypot(np.minimum(dx, 1 - dx), np.minimum(dy, 1 - dy)))
    return ss(rad, rad * .75, d)

def plain(): f = fbm(1, 1.0); return rgb(.86, .86, .86) * (.95 + .1 * f)[..., None], f * .15, .55 + .1 * f
def concrete_wall():
    a, b, c = fbm(2, 1.6), fbm(3, .8, 8), streak(4, 24, 2)
    e, *_ = edge(1, 2); seam = ss(.012, .004, e)
    holes = dots([(x, y) for x in (.18, .82) for y in (.12, .38, .62, .88)], .014)
    al = rgb(.68, .67, .65) * (.72 + .36 * a + .18 * b)[..., None] * (1 - .22 * ss(.5, .8, c))[..., None]
    al = al * (1 - .55 * seam - .6 * holes)[..., None]
    return al, a * .5 + b * .25 - seam * .9 - holes * 1.3, .85 - .1 * a
def concrete_floor():
    a, b, c = fbm(5, 1.7), fbm(6, .7, 10), fbm(7, 2.2)
    e, *_ = edge(1, 1); seam = ss(.008, .003, e)
    r = np.abs(fbm(8, 1.7, 2) - .5); crack = ss(.006, .001, r) * ss(.52, .62, c)
    al = rgb(.60, .59, .57) * (.7 + .4 * a + .16 * b)[..., None] * (1 - .5 * seam - .5 * crack)[..., None]
    return al, a * .3 + b * .2 - seam * 1.0 - crack * .7, np.clip(.32 + .55 * ss(.35, .75, c) + .1 * b, 0, 1)
def panel():
    e, c, r, fu, fv = edge(2, 2); bev = ss(.0, .022, e)
    rv = np.zeros((N, N)); d = np.hypot(np.minimum(fu, 1 - fu) - .07, np.minimum(fv, 1 - fv) - .07); rv = ss(.018, .012, d)
    a, b = fbm(9, 1.5), streak(10, 30, 2); chip = ss(.80, .84, fbm(11, 1.1, 4) + .17 * ss(.09, 0, e))
    al = rgb(.82, .83, .83) * (.86 + .16 * a)[..., None] * (1 - .16 * ss(.5, .85, b))[..., None] * (.94 + .1 * cellrand(c, r, 5))[..., None]
    al = lerp(al, rgb(.36, .33, .31), chip * .8) * (.35 + .65 * bev)[..., None] * (1 - .25 * rv)[..., None]
    return al, bev * 1.6 + rv * .8 + a * .12 - chip * .3, np.clip(.42 + .2 * a + .3 * chip, 0, 1)
def metal():
    a, b, c = streak(12, 1.2, 60, .9), fbm(13, 1.6), fbm(14, 1.0, 6)
    al = rgb(.70, .71, .73) * (.72 + .3 * a + .22 * b)[..., None]; sc = ss(.70, .74, streak(15, 3, 90, .7)); al = al * (1 + .2 * sc)[..., None]
    return al, a * .3 + b * .15, np.clip(.28 + .25 * b + .15 * c, 0, 1)
def tread():
    n = 8; u = X * n; v = Y * n; cu, cv = np.floor(u), np.floor(v); fu, fv = u - cu - .5, v - cv - .5
    s = np.where((cu + cv) % 2 == 0, 1, -1); p = (fu + s * fv) * .7071; q = (fu - s * fv) * .7071
    k = ss(1.0, .75, np.hypot(p / .44, q / .12)); a, b = fbm(16, 1.5), fbm(17, .9, 8)
    al = rgb(.52, .53, .55) * (.62 + .3 * a + .1 * b)[..., None] * (1 + .5 * k)[..., None]
    return al, k * 2.2 + b * .2, np.clip(.55 - .28 * k + .2 * a, 0, 1)
def grate():
    e, *_ = edge(16, 8); bar = ss(.13, .08, e); a = fbm(18, 1.5)
    al = rgb(.55, .55, .56) * (.7 + .4 * a)[..., None]; al = lerp(rgb(.015, .016, .02), al, bar)
    return al, bar * 3, .4 + .5 * (1 - bar)
def tile_floor():
    e, c, r, *_ = edge(4, 4); g = ss(.018, .034, e); a, b = fbm(19, 1.8), fbm(20, .8, 10); h = cellrand(c, r, 8)
    al = rgb(.82, .83, .81) * (.84 + .13 * h + .1 * a)[..., None]; al = lerp(rgb(.24, .23, .21), al, g) * (.9 + .12 * b)[..., None]
    return al, g * 1.2 + h * .25, np.clip(.16 + .16 * a + .7 * (1 - g) + .25 * ss(.6, .8, a), 0, 1)
def tile_wall():
    e, c, r, *_ = edge(4, 8, .5); g = ss(.03, .075, e); a = streak(21, 20, 2); h = cellrand(c, r, 9)
    al = rgb(.86, .88, .85) * (.86 + .13 * h)[..., None]; al = lerp(rgb(.34, .32, .28), al, g) * (1 - .18 * ss(.5, .8, a))[..., None]
    return al, g * 1.5 + h * .2, np.clip(.14 + .7 * (1 - g) + .2 * a, 0, 1)
def rust():
    a, b, c = fbm(22, 1.5), fbm(23, .9, 6), streak(24, 18, 2); m = ss(.38, .62, a * .7 + c * .3)
    al = lerp(rgb(.30, .15, .08), rgb(.62, .33, .15), b); al = lerp(al, rgb(.36, .35, .35), m * .75) * (.75 + .5 * b)[..., None]
    return al, b * .9 + (1 - m) * .5, .9 - .35 * m
def wood():
    v = X * 4; c = np.floor(v); f = v - c; e = np.minimum(f, 1 - f); g = ss(.012, .035, e)
    n = streak(25, 50, 1.6, .9); w = np.sin((n * 9 + f * 3 + c * 2.1) * 6.28) * .5 + .5; h = cellrand(c, c * 0, 11)
    al = lerp(rgb(.42, .27, .15), rgb(.66, .46, .27), n * .7 + w * .3) * (.75 + .4 * h)[..., None] * (.25 + .75 * g)[..., None]
    nails = dots([((i + .5) / 4 + d, y) for i in range(4) for d in (-.07, .07) for y in (.05, .95)], .008); al *= (1 - .6 * nails)[..., None]
    return al, g * 1.4 + n * .7 + w * .2, .72 + .15 * n
def hazard():
    s = ((X + Y) * 4) % 1; k = ss(.0, .02, s) * ss(.52, .5, s); a = fbm(26, 1.4); chip = ss(.60, .66, fbm(27, 1.0, 4))
    al = lerp(rgb(.06, .06, .06), rgb(.93, .68, .08), k) * (.8 + .3 * a)[..., None]; al = lerp(al, rgb(.38, .36, .34), chip * .75)
    return al, a * .2 - chip * .5, np.clip(.45 + .3 * chip + .1 * a, 0, 1)
def corrugated():
    v = (X * 8) % 1; h = ss(.08, .22, v) * ss(.92, .78, v); a, b = fbm(28, 1.6), streak(29, 40, 2); r = ss(.66, .76, fbm(30, 1.3, 2) * .7 + b * .35)
    al = rgb(.80, .80, .80) * (.78 + .22 * a)[..., None] * (.8 + .25 * h)[..., None]; al = lerp(al, rgb(.42, .22, .12), r * .8)
    return al, h * 5 + a * .1, np.clip(.45 + .4 * r, 0, 1)
def ceiling():
    e, c, r, *_ = edge(2, 2); g = ss(.012, .03, e); holes = ss(.60, .68, fbm(31, .4, 24)); a = fbm(32, 1.9); st = ss(.70, .82, fbm(33, 2.0))
    al = rgb(.82, .81, .77) * (.88 + .12 * a - .4 * holes)[..., None]; al = lerp(al, rgb(.52, .40, .24), st * .55); al = lerp(rgb(.6, .6, .6), al, g)
    return al, g * .9 - holes * .8, np.ones((N, N)) * .92
def cardboard():
    a, b = fbm(34, 1.4), streak(35, 1, 40, .8); t = ss(.05, .046, np.abs(X - .5)); e, *_ = edge(1, 1)
    al = rgb(.66, .50, .33) * (.8 + .22 * a + .1 * b)[..., None]; al = lerp(al, rgb(.80, .70, .50), t * .7) * (.7 + .3 * ss(0, .02, e))[..., None]
    return al, b * .4 + t * .3 + ss(0, .02, e), .86 - .35 * t
def fabric():
    w = np.sin(X * N * 6.283 / 8) * np.sin(Y * N * 6.283 / 8); a = fbm(36, 1.6); b = fbm(37, .2, 60)
    return rgb(.72, .72, .72) * (.72 + .16 * w + .2 * a + .16 * b)[..., None], w * .8 + b * .5, np.ones((N, N)) * .96
def brick():
    e, c, r, *_ = edge(4, 8, .5); g = ss(.05, .11, e + (fbm(38, 1.0, 8) - .5) * .06); h = cellrand(c, r, 13); a, b = fbm(39, 1.0, 4), fbm(40, 1.8)
    al = lerp(rgb(.40, .20, .15), rgb(.62, .34, .25), h) * (.68 + .5 * a)[..., None]; al = lerp(rgb(.42, .40, .37) * (.7 + .5 * a)[..., None], al, g) * (.7 + .5 * b)[..., None]
    return al, g * 2 + a * .7, .9 - .1 * g
def vent():
    v = (Y * 10) % 1; k = ss(.0, .5, v) * ss(1.0, .9, v); e, *_ = edge(1, 1); fr = ss(.06, .05, e); a = fbm(41, 1.5)
    k = np.where(fr > .5, .8, k); al = rgb(.68, .69, .70) * (.7 + .3 * a)[..., None] * (.12 + .88 * k)[..., None]
    return al, k * 3 + fr, .45 + .2 * a
def rubber():
    v = (Y * 24) % 1; k = ss(0, .3, v) * ss(1, .7, v); a = fbm(42, 1.5); return rgb(.62, .62, .62) * (.55 + .45 * k + .12 * a)[..., None], k * 2, .7 - .15 * k
def rock():
    a, b, c = fbm(43, 1.35), np.abs(fbm(44, 1.6, 2) - .5) * 2, fbm(45, .8, 10); h = a * 1.2 + b * .8 + c * .25
    al = lerp(rgb(.24, .22, .21), rgb(.58, .54, .49), np.clip(a * .7 + b * .5, 0, 1)) * (.7 + .5 * c)[..., None]
    return al, h * 3, .95 - .1 * b
def server():
    e, c, r, fu, fv = edge(2, 12); g = ss(.02, .06, e); per = ((fu * 26) % 1 > .3) & ((fv * 5) % 1 > .35) & (fu > .3) & (fv > .15) & (fv < .85); h = cellrand(c, r, 15)
    al = rgb(.20, .21, .23) * (.75 + .4 * h)[..., None]; al = np.where(per[..., None], al * .3, al) * (.3 + .7 * g)[..., None]
    for k, col in enumerate(((.1, 1, .4), (1, .6, .1), (.2, .7, 1))):
        m = ss(.055, .035, np.hypot((fu - .06 - .07 * k) * 6, fv - .5)) * (cellrand(c, r, 20 + k) > .45); al = lerp(al, rgb(*col), m)
    return al, g * 1.4 - per * .8, .45 + .1 * h
def flesh():
    a, b, c = fbm(46, 1.4), np.abs(fbm(47, 1.5, 3) - .5) * 2, fbm(48, .9, 8); v = ss(.12, .02, b)
    al = lerp(rgb(.42, .06, .06), rgb(.78, .30, .26), a) * (.75 + .4 * c)[..., None]; al = lerp(al, rgb(.25, .02, .05), v * .8); fat = ss(.68, .76, a); al = lerp(al, rgb(.86, .66, .46), fat * .7)
    return al, a * 1.6 + v * 1.2 + c * .3, .22 + .2 * c
def circuit():
    e, c, r, fu, fv = edge(6, 6); h = cellrand(c, r, 31); g = ss(.03, .06, e); k = ss(.40, .34, np.hypot(fu - .5, fv - .5)); sq = (np.maximum(abs(fu - .5), abs(fv - .5)) < .3)
    al = rgb(.34, .36, .37) * (.55 + .45 * g)[..., None]; pal = np.array([[.75, .12, .1], [.85, .62, .1], [.15, .6, .25], [.15, .35, .7], [.8, .8, .78], [.1, .1, .11]])
    col = pal[(cellrand(c, r, 32) * 6).astype(int)]; m = np.where(h > .55, k, sq * 1.0) * (h > .15); al = lerp(al, col, m)
    return al, g + m * 1.8, .5 - .2 * m
def wallpaper():
    a, b = fbm(50, 1.7), streak(51, 26, 2); s = ss(.45, .5, (X * 8) % 1) * ss(1, .95, (X * 8) % 1); st = np.zeros((N, N))
    for i in range(4):
        for j in range(4):
            cx, cy = (i + .28 + .0) / 4, (j + (.5 if i % 2 else 0) + .25) / 4; dx = (X - cx + .5) % 1 - .5; dy = (Y - cy + .5) % 1 - .5; an = np.arctan2(dy, dx); st = np.maximum(st, ss(.03, .025, np.hypot(dx, dy) * (1 + .35 * np.cos(an * 5))))
    al = lerp(rgb(.80, .72, .58), rgb(.60, .74, .74), s); al = lerp(al, rgb(.82, .42, .34), st) * (.8 + .2 * a)[..., None]; al = lerp(al, rgb(.33, .25, .16), ss(.58, .85, b) * .6)
    return al, a * .3, .8 + .1 * a
def checker():
    c = np.floor(X * 4) + np.floor(Y * 4); e, cc, r, *_ = edge(4, 4); g = ss(.006, .016, e); a, b = fbm(52, 1.7), fbm(53, .8, 8)
    al = np.where((c % 2 == 0)[..., None], rgb(.78, .74, .66), rgb(.62, .16, .14)) * (.76 + .22 * a + .1 * b)[..., None]; al = lerp(rgb(.12, .11, .1), al, g)
    return al, g * .8, np.clip(.2 + .3 * a + .5 * (1 - g), 0, 1)
def soil(): a, b = fbm(54, 1.2), fbm(55, .6, 12); return lerp(rgb(.25, .19, .14), rgb(.46, .37, .28), a) * (.7 + .6 * b)[..., None], a * 1.8 + b * 1.2, np.ones((N, N)) * .97
def gold():
    a, b = fbm(56, 1.6), streak(57, 1.5, 40, .9); return rgb(.96, .74, .26) * (.78 + .24 * a + .14 * b)[..., None], a * .4 + b * .3, .16 + .16 * a
# ---------------------------------------------------------------- whole worlds: longitude across, latitude down, noise on the sphere so there is no seam
def sphere():
    v, u = np.mgrid[0:N, 0:N].astype(float)
    a = np.pi * (v + .5) / N; o = 2 * np.pi * u / N
    return np.stack([np.sin(a) * np.cos(o), np.cos(a), np.sin(a) * np.sin(o)], -1)
def hash3(i, j, k, seed):
    h = (i.astype(np.uint64) * np.uint64(374761393) + j.astype(np.uint64) * np.uint64(668265263) + k.astype(np.uint64) * np.uint64(1442695041) + np.uint64(seed * 7919)) & np.uint64(0xffffffff)
    h = ((h ^ (h >> np.uint64(13))) * np.uint64(1274126177)) & np.uint64(0xffffffff)
    return ((h ^ (h >> np.uint64(16))) & np.uint64(0xffff)).astype(float) / 65535
def vnoise(p, seed):
    f = np.floor(p); t = p - f; s = t * t * (3 - 2 * t); c = f.astype(np.int64) + 1000
    r = 0
    for dx in (0, 1):
        for dy in (0, 1):
            for dz in (0, 1):
                w = (s[..., 0] if dx else 1 - s[..., 0]) * (s[..., 1] if dy else 1 - s[..., 1]) * (s[..., 2] if dz else 1 - s[..., 2])
                r = r + w * hash3(c[..., 0] + dx, c[..., 1] + dy, c[..., 2] + dz, seed)
    return r
TURN = np.array([[.36, .48, -.8], [-.8, .6, 0], [.48, .64, .6]])
def nfbm(p, seed, octaves=6, gain=.55):
    s, a, tot = 0, 1.0, 0
    for i in range(octaves):
        s = s + a * vnoise(p, seed + i); tot += a; a *= gain; p = p @ TURN * 2.07
    return s / tot
def ridged(p, seed, octaves=5): return 1 - np.abs(nfbm(p, seed, octaves) - .5) * 2
def mix(a, b, t): return np.asarray(a) * (1 - t[..., None]) + np.asarray(b) * t[..., None]
def craters(n, cells, seed, share=.4):
    p = n * cells; f = np.floor(p); c = f.astype(np.int64) + 1000; h = np.zeros(n.shape[:2])
    for i in (-1, 0, 1):
        for j in (-1, 0, 1):
            for k in (-1, 0, 1):
                x, y, z = c[..., 0] + i, c[..., 1] + j, c[..., 2] + k
                on = hash3(x, y, z, seed) < share
                centre = np.stack([x - 1000 + hash3(x, y, z, seed + 1), y - 1000 + hash3(x, y, z, seed + 2), z - 1000 + hash3(x, y, z, seed + 3)], -1)
                r = .2 + .6 * hash3(x, y, z, seed + 4) ** 2; d = np.linalg.norm(p - centre, axis=-1) / r
                bowl = np.where(d < .85, -(1 - d * d / .72), 0); rim = np.where((d >= .85) & (d < 1.25), 1 - np.abs(d - 1.02) / .23, 0)
                h += np.where(on, bowl * .7 + np.clip(rim, 0, 1), 0)
    return h
def shade_relief(al, h, k):   # a little hillshade painted in, so mountains and craters read from far off
    dx = np.roll(h, -1, 1) - np.roll(h, 1, 1); dy = np.roll(h, -1, 0) - np.roll(h, 1, 0)
    return al * np.clip(1 + k * (dx + dy), .55, 1.45)[..., None]
def p_moon():
    n = sphere(); v = nfbm(n * 2.4, 201); seas = ss(.50, .40, nfbm(n * 1.6, 202, 5))
    h = craters(n, 3.0, 203) + .55 * craters(n, 7.0, 213) + .3 * craters(n, 17.0, 223, .5) + .2 * craters(n, 40.0, 233, .5)
    al = mix((.50, .49, .50), (.80, .78, .75), ss(.35, .65, v)) * (.82 + .36 * nfbm(n * 22, 204, 3))[..., None]
    al = mix(al, al * np.array([.52, .53, .58]), seas)
    al = al * (1 + .16 * np.clip(h, -1, 1))[..., None]
    rays = ss(.86, .97, ridged(n * 7, 205)) * ss(.55, .7, nfbm(n * 3, 206, 4))
    al = shade_relief(al + .16 * rays[..., None], h, .30)
    return al, 0 * v, 0 * v
def p_earth():
    n = sphere(); warp = np.stack([nfbm(n * 2.0, 210 + i, 4) - .5 for i in range(3)], -1)
    land = nfbm(n * 1.9 + warp * 1.3, 214, 7, .58); sea = .515
    wet = nfbm(n * 3.1, 215, 5); mtn = np.clip((ridged(n * 5.0 + warp, 216) - .80) * 5, 0, 1) * ss(sea + .015, sea + .07, land)
    lat = np.abs(n[..., 1]) + (wet - .5) * .25
    ground = mix((.10, .34, .11), (.30, .46, .14), ss(.45, .6, nfbm(n * 9, 217, 4)))
    ground = mix(ground, (.80, .66, .38), ss(.50, .60, wet) * ss(.55, .25, lat))
    ground = mix(ground, (.04, .24, .09), ss(.52, .40, wet) * ss(.5, .2, lat))
    ground = mix(ground, (.50, .48, .36), ss(.55, .75, lat))
    ground = mix(ground, (.44, .34, .27), ss(.02, .35, mtn))
    ground = mix(ground, (.96, .97, 1.0), ss(.55, .85, mtn))
    ground = shade_relief(ground * (.85 + .3 * nfbm(n * 24, 218, 3))[..., None], mtn + land, 2.2)
    deep = mix((.02, .08, .27), (.04, .26, .52), ss(sea - .14, sea - .015, land))
    deep = mix(deep, (.10, .55, .68), ss(sea - .018, sea, land))
    isl = land > sea
    al = np.where(isl[..., None], mix((.86, .77, .50), ground, ss(sea, sea + .008, land)), deep)
    cap = ss(.83, .87, np.abs(n[..., 1]) + (nfbm(n * 7, 219, 4) - .5) * .22)
    al = mix(al, (.92, .95, .98), cap)
    towns = np.where(isl, ss(.66, .80, vnoise(n * 70, 220)) * ss(.50, .66, nfbm(n * 8, 221, 3)), 0) * (1 - cap) * (1 - ss(.1, .4, mtn))
    towns = np.maximum(towns, np.where(isl, ss(.90, .97, ridged(n * 11, 222, 3)) * ss(.56, .70, nfbm(n * 5, 223, 3)) * .5, 0))
    return al, np.where(isl, 0.0, 1.0) * (1 - cap), towns
def p_ice():
    n = sphere(); v = nfbm(n * 2.2, 230); w = np.stack([nfbm(n * 3, 231 + i, 3) - .5 for i in range(3)], -1)
    al = mix((.46, .70, .86), (.96, .98, 1.0), ss(.36, .66, v)) * (.90 + .2 * nfbm(n * 26, 234, 3))[..., None]
    deep = ss(.93, .985, ridged(n * 3.2 + w, 235)); fine = ss(.94, .99, ridged(n * 9 + w * 2, 236, 4))
    al = mix(al, (.50, .74, .90), fine * .8); al = mix(al, (.04, .22, .48), deep)
    al = shade_relief(al, v - deep * .4, 2.0)
    return al, ss(.42, .30, v) * .7 + deep * .5, deep * ss(.55, .7, nfbm(n * 6, 237, 3)) * .25
def p_lava():
    n = sphere(); v = nfbm(n * 2.4, 240); w = np.stack([nfbm(n * 4, 241 + i, 3) - .5 for i in range(3)], -1)
    rock = mix((.10, .07, .07), (.30, .20, .17), ss(.35, .7, nfbm(n * 8, 244, 5)))
    big = ss(.91, .975, ridged(n * 2.6 + w, 245)); fine = ss(.93, .99, ridged(n * 8 + w * 2, 246, 4)); seas = ss(.42, .36, v)
    hot = np.clip(np.maximum(np.maximum(big, fine * .75), seas), 0, 1)
    fire = mix((.80, .10, .0), (1.0, .82, .18), ss(.35, .75, nfbm(n * 14 + w * 3, 247, 4)) * hot)
    al = shade_relief(rock, v + nfbm(n * 12, 248, 4) * .3, 3.0)
    al = mix(al, (.35, .08, .03), ss(.0, .5, hot)); al = mix(al, fire, ss(.35, .9, hot))
    return al, 0 * v, ss(.3, .9, hot)
def giant(seed, c0, c1, c2, storm, eye):
    n = sphere(); w = nfbm(n * 2.0, seed, 5) - .5; w2 = nfbm(n * 6.0, seed + 9, 4) - .5
    y = n[..., 1] + w * .20 + w2 * .045
    al = mix(c0, c1, .5 + .5 * np.sin(y * 23)); al = mix(al, c2, ss(.3, 1, np.sin(y * 9 + 1.7)) * .8)
    al = al * (1 + .10 * np.sin(y * 71) + .14 * (nfbm(np.stack([n[..., 0] * 5, y * 30, n[..., 2] * 5], -1), seed + 20, 4) - .5) * 2)[..., None]
    e = np.array(eye) / np.linalg.norm(eye); d = (n - e) * np.array([1, 2.1, 1]); d = np.linalg.norm(d, axis=-1)
    swirl = np.sin(d * 60 - np.arctan2(n[..., 1] - e[1], n[..., 0] - e[0]) * 3)
    al = mix(al, storm, ss(.36, .20, d) * (.65 + .35 * swirl)); al = mix(al, (1, .97, .9), ss(.07, .0, np.abs(d - .37)) * .4)
    pole = ss(.70, .95, np.abs(n[..., 1])); al = al * (1 - .35 * pole)[..., None]
    return al, 0 * w, 0 * w
def p_giant(): return giant(250, (.34, .30, .62), (.80, .79, .98), (.18, .42, .70), (.95, .95, 1.0), (-.5, -.3, .7))
def p_giant2(): return giant(270, (.70, .38, .18), (.98, .90, .68), (.55, .22, .12), (.82, .16, .08), (.6, -.3, .7))
def p_dark():
    n = sphere(); v = nfbm(n * 2.4, 260); w = np.stack([nfbm(n * 3.5, 261 + i, 3) - .5 for i in range(3)], -1)
    h = craters(n, 4.0, 264) + .5 * craters(n, 10.0, 274)
    al = mix((.09, .05, .14), (.25, .16, .33), ss(.35, .7, v)) * (.8 + .4 * nfbm(n * 20, 265, 3))[..., None] * (1 + .2 * np.clip(h, -1, 1))[..., None]
    k = ss(.92, .985, ridged(n * 2.8 + w, 266)); fine = ss(.945, .993, ridged(n * 9 + w * 2, 267, 4))
    hot = np.clip(np.maximum(k, fine * .6), 0, 1)
    al = shade_relief(al, h, .25); al = mix(al, (.78, .12, 1.0), hot); al = mix(al, (1.0, .75, 1.0), ss(.75, 1, k))
    return al, 0 * v, hot
PLANETS = [p_moon, p_earth, p_ice, p_lava, p_giant, p_giant2, p_dark]
MATS = [plain, concrete_wall, concrete_floor, panel, metal, tread, grate, tile_floor, tile_wall, rust, wood, hazard, corrugated, ceiling, cardboard, fabric, brick, vent, rubber, rock, server, flesh, circuit, wallpaper, checker, soil, gold] + PLANETS

def do_mat(i):
    if MATS[i] in PLANETS:
        al, water, glow = MATS[i]()
        Image.fromarray((np.clip(al, 0, 1) * 255).astype(np.uint8)).save(f"{OUT}/mat_{i:02d}.jpg", quality=92, subsampling=0)
        Image.fromarray((np.clip(np.stack([water, 0 * water, glow], -1), 0, 1) * 255).astype(np.uint8)).save(f"{OUT}/nrm_{i:02d}.jpg", quality=92, subsampling=0)
        return
    al, h, ro = MATS[i](); s = {"rock": 3.2, "tread": 2.2, "corrugated": 3.0}.get(MATS[i].__name__, 2.0)
    h = np.broadcast_to(h, (N, N)); gx = (np.roll(h, -1, 1) - np.roll(h, 1, 1)) * s; gy = (np.roll(h, -1, 0) - np.roll(h, 1, 0)) * s
    l = np.sqrt(gx * gx + gy * gy + 1); n = np.stack([-gx / l * .5 + .5, -gy / l * .5 + .5, np.broadcast_to(np.clip(ro, 0, 1), (N, N))], -1)
    Image.fromarray((np.clip(al, 0, 1) * 255).astype(np.uint8)).save(f"{OUT}/mat_{i:02d}.jpg", quality=90, subsampling=0)
    Image.fromarray((n * 255).astype(np.uint8)).save(f"{OUT}/nrm_{i:02d}.jpg", quality=90, subsampling=0)

# ---------------------------------------------------------------- decals (straight alpha)
def rgba(c, a): o = np.zeros((N, N, 4)); o[..., :3] = c; o[..., 3] = np.clip(a, 0, 1); return o
R = np.hypot(X - .5, Y - .5) * 2; ANG = np.arctan2(Y - .5, X - .5)
def wob(seed, amt): r = np.random.default_rng(seed); o = np.zeros_like(R)
def d_soft(): return rgba((1, 1, 1), np.clip(1 - R, 0, 1) ** 2.2)
def d_cone(): return rgba((1, 1, 1), ss(1, .2, np.abs(X - .5) * 2) * (1 - Y) ** 1.6 * ss(0, .06, Y))
def d_grime(): a = streak(100, 26, 1.6); return rgba((.10, .08, .06), ss(.42, .8, a) * (1 - Y) ** .8 * .85 * ss(0, .06, X) * ss(1, .94, X))
def d_stain(): a = fbm(101, 1.7); k = R + (a - .5) * 1.1; return rgba((.13, .10, .07), (ss(.95, .55, k) * .5 + ss(.10, .02, abs(k - .72)) * .35) * ss(1, .9, R))
def d_rust(): a = streak(102, 34, 1.2); return rgba((.42, .20, .08), ss(.40, .75, a) * (1 - Y) ** 1.3 * ss(0, .1, X) * ss(1, .9, X))
def blobs(seed, n, spread, big):
    r = np.random.default_rng(seed); d = np.zeros((N, N))
    for i in range(n):
        an = r.random() * 6.283; q = r.random() ** .6 * spread; rad = big * (1 - q / spread * .85) * (.3 + r.random() * .7); cx, cy = .5 + math.cos(an) * q, .5 + math.sin(an) * q
        u = (X - cx) * math.cos(an) + (Y - cy) * math.sin(an); v = -(X - cx) * math.sin(an) + (Y - cy) * math.cos(an); d = np.maximum(d, 1 - np.hypot(u / (rad * (1 + q * 3)), v / rad))
    return np.where(R > .97, -1, d + (fbm(seed + 1, 1.3) - .5) * .25 * ss(1, .8, R)) - ss(.72, .97, R) * .5
def blood(d): t = ss(.0, .06, d); return rgba(lerp(rgb(.33, .008, .01), rgb(.46, .015, .015), ss(.05, .5, d)), t)
def d_blood(): return blood(blobs(103, 90, .46, .15))
def d_smear(): a = streak(104, 40, 1.2); m = ss(.30, .55, a) * ss(.06, .22, X) * ss(.94, .78, X) * ss(.98, .4, Y) * ss(0, .05, Y); return rgba((.33, .012, .012), m * .92)
def d_hand():
    im = Image.new("L", (N, N)); d = ImageDraw.Draw(im); d.ellipse((165, 250, 345, 440), fill=255)
    for x0, y0, x1, y1, w in ((195, 290, 130, 120, 46), (238, 270, 215, 70, 48), (282, 270, 300, 75, 48), (322, 300, 375, 140, 44), (190, 370, 80, 290, 50)):
        d.line((x0, y0, x1, y1), fill=255, width=w); d.ellipse((x1 - w / 2, y1 - w / 2, x1 + w / 2, y1 + w / 2), fill=255)
    m = np.asarray(im.filter(ImageFilter.GaussianBlur(5))) / 255; drip = np.zeros((N, N))
    for x, l in ((210, 480), (260, 505), (310, 470)): drip = np.maximum(drip, ss(9 / N, 5 / N, abs(X - x / N)) * (Y > .75) * (Y < l / N))
    return rgba((.36, .01, .012), np.maximum(ss(.35, .6, m * (.65 + .7 * fbm(105, .9, 3))), drip) * .95)
def d_claw():
    a = np.zeros((N, N))
    for i in range(4): c = .2 + .19 * i + .08 * np.sin(Y * 2.6 + i) ; w = .022 * np.sin(np.clip(Y * 1.1 - .03 * i, 0, 1) * 3.14) ; a = np.maximum(a, ss(w + 1e-4, w * .4, abs(X - c)) * (w > .001))
    return rgba((.03, .025, .025), a * .95)
def d_crack(): r = np.abs(fbm(106, 1.6, 2) - .5); return rgba((.03, .03, .03), ss(.016, .003, r) * ss(1, .3, R) * .95)
def d_scorch(): return rgba((.02, .018, .016), ss(1, .15, R + (fbm(107, 1.2) - .5) * .8) * .9 * ss(1, .85, R))
def d_puddle(): k = ss(.86, .80, R + (fbm(108, 2.1) - .5) * 1.1); return rgba((.05, .06, .065), k * .72)
def d_edge(): return rgba((.02, .018, .015), (1 - Y) ** 2.2 * .8 * (.7 + .6 * streak(109, 6, 1)))
def d_shadow(): return rgba((0, 0, 0), ss(1, .1, R) * .75)
def d_web():
    a = np.zeros((N, N)); r = np.hypot(X, Y); an = np.arctan2(Y, X)
    for t in np.linspace(.06, 1.51, 9): a = np.maximum(a, ss(.0035, .001, np.abs(np.sin(an - t)) * r))
    q = r * (1 + .06 * np.cos((an / 1.57 * 8 % 1 - .5) * 6.28)); a = np.maximum(a, ss(.06, .02, np.abs((q * 11) % 1 - .5) * 1.0) * .9 * (q < .9)); return rgba((.75, .75, .72), a * ss(1, .6, r) * .5)
def font(sz, bold=True):
    for p in ("DejaVuSans-Bold.ttf" if bold else "DejaVuSans.ttf", "LiberationSans-Bold.ttf"):
        for d in ("", "/usr/share/fonts/truetype/dejavu/", "/usr/share/fonts/truetype/liberation/"):
            try: return ImageFont.truetype(d + p, sz)
            except OSError: pass
    return ImageFont.load_default(sz)
def poster(bg, fg, big, small, art, seed, frame=None):
    im = Image.new("RGB", (N, N), bg); d = ImageDraw.Draw(im); art(d)
    y = 300
    for line in big.split("\n"):
        sz = 84
        while d.textlength(line, font=font(sz)) > 460: sz -= 2
        d.text((256, y), line, font=font(sz), fill=fg, anchor="ma"); y += sz + 4
    for line in small.split("\n"): d.text((256, y + 6), line, font=font(24), fill=fg, anchor="ma"); y += 28
    if frame: d.rectangle((8, 8, 503, 503), outline=frame, width=10)
    o = np.zeros((N, N, 4)); a = fbm(seed, 1.6); b = fbm(seed + 1, 1.2, 3)
    o[..., :3] = np.asarray(im) / 255 * (.72 + .36 * a)[..., None]; o[..., 3] = 1
    e = np.minimum(np.minimum(X, 1 - X), np.minimum(Y, 1 - Y)); o[..., 3] = ss(.0, .006, e - np.clip(b - .62, 0, 1) * .5); return o
def husk_face(d):
    d.ellipse((166, 40, 346, 270), fill=(226, 212, 170)); d.ellipse((190, 105, 245, 175), fill=(15, 12, 10)); d.ellipse((267, 105, 322, 175), fill=(15, 12, 10)); d.line((205, 225, 307, 225), fill=(20, 15, 12), width=5)
    for x in range(212, 308, 14): d.line((x, 214, x, 236), fill=(20, 15, 12), width=4)
def ear(d): d.ellipse((176, 40, 336, 270), outline=(240, 240, 235), width=20); d.arc((215, 85, 300, 200), 180, 60, fill=(240, 240, 235), width=16); d.line((130, 280, 385, 30), fill=(220, 40, 30), width=26)
def bear(d):
    d.ellipse((150, 40, 220, 110), fill=(120, 25, 28)); d.ellipse((292, 40, 362, 110), fill=(120, 25, 28)); d.ellipse((150, 60, 362, 275), fill=(140, 30, 34)); d.ellipse((190, 125, 230, 165), fill=(20, 15, 15)); d.ellipse((282, 125, 322, 165), fill=(255, 110, 30)); d.rectangle((185, 200, 327, 240), fill=(15, 8, 8))
    for x in range(188, 325, 20): d.polygon(((x, 200), (x + 18, 200), (x + 9, 232)), fill=(240, 235, 220))
def banana(d): d.arc((130, -60, 390, 240), 20, 160, fill=(250, 214, 60), width=60); d.rectangle((120, 95, 150, 130), fill=(90, 70, 30))
def bolt(d): d.polygon(((256, 30), (90, 285), (422, 285)), fill=(245, 200, 30), outline=(20, 20, 20)); d.polygon(((275, 90), (205, 195), (250, 195), (228, 262), (312, 155), (262, 155)), fill=(20, 20, 20))
def bio(d):
    for k in range(3): a = k * 2.094 - 1.57; cx, cy = 256 + 62 * math.cos(a), 165 + 62 * math.sin(a); d.ellipse((cx - 62, cy - 62, cx + 62, cy + 62), outline=(25, 22, 8), width=20)
    d.ellipse((228, 137, 284, 193), fill=(25, 22, 8))
def arrow(ang):
    def f(d): c, s = math.cos(ang), math.sin(ang); d.polygon([(256 + x * c - y * s, 165 + x * s + y * c) for x, y in ((-130, -28), (20, -28), (20, -90), (140, 0), (20, 90), (20, 28), (-130, 28))], fill=(240, 240, 235))
    return f
def gem(d): d.polygon(((256, 270), (130, 130), (180, 60), (332, 60), (382, 130)), fill=(120, 220, 245), outline=(20, 60, 80)); d.line((130, 130, 382, 130), fill=(20, 60, 80), width=6); d.line((256, 270, 205, 130, 256, 60, 307, 130, 256, 270), fill=(20, 60, 80), width=5)
POST = [((22, 24, 26), (236, 232, 220), "IT CAN HEAR", "MOVE SLOWLY. TOUCH SOFTLY.\nTHE HUSK IS BLIND, NOT DEAF.", husk_face, None), ((26, 60, 92), (240, 240, 235), "QUIET ZONE", "NO SLAPPING BEYOND THIS POINT", ear, (240, 240, 235)),
        ((214, 190, 150), (90, 16, 18), "PLUSHIE LOVES YOU", "SECTOR 9 TOY DIVISION", bear, (90, 16, 18)), ((58, 120, 80), (250, 240, 200), "EAT YOUR FRUIT", "A FULL APE IS A QUIET APE", banana, None),
        ((236, 236, 230), (20, 20, 20), "HIGH VOLTAGE", "AUTHORISED APES ONLY", bolt, (20, 20, 20)), ((238, 186, 30), (25, 22, 8), "BIOHAZARD", "CONTAINMENT LEVEL 4", bio, (25, 22, 8)),
        ((26, 104, 62), (240, 240, 235), "EXIT", "SAFE ZONE", arrow(0), (240, 240, 235)), ((30, 34, 40), (120, 220, 245), "WE BUY GEMS", "ROCKS  GOLD  DIAMONDS  RELICS\nTRADE DEPOT, ATRIUM EAST", gem, (120, 220, 245))]
def d_paper():
    im = Image.new("RGBA", (N, N), (0, 0, 0, 0)); r = np.random.default_rng(5)
    for i in range(6):
        p = Image.new("RGBA", (150, 200), (226, 222, 208, 255)); d = ImageDraw.Draw(p); d.rectangle((14, 14, 100, 24), fill=(60, 60, 60))
        for y in range(38, 185, 11): d.line((14, y, 14 + int(r.integers(60, 122)), y), fill=(120, 118, 112), width=3)
        p = p.rotate(float(r.random() * 360), expand=True); im.alpha_composite(p, (int(r.integers(0, max(1, N - p.width))), int(r.integers(0, max(1, N - p.height)))))
    return np.asarray(im) / 255.0
def d_glass(): a = streak(110, 5, 5, 1.0); g = ss(.46, .5, (X * .8 + Y) % 1) * ss(.62, .58, (X * .8 + Y) % 1); return rgba((.75, .9, .92), .10 + .10 * g + .10 * ss(.6, .9, a))
def d_moss(): a = fbm(111, 1.4); return rgba(lerp(rgb(.10, .16, .05), rgb(.24, .32, .10), fbm(112, 1.0, 5)), ss(.45, .62, a) * ss(1, .5, R) * .9)
def d_spark(): return rgba((1, 1, 1), np.clip(1 - R, 0, 1) ** 6 + np.clip(1 - abs(X - .5) * 40, 0, 1) * np.clip(1 - R, 0, 1) ** 2 * .6 + np.clip(1 - abs(Y - .5) * 40, 0, 1) * np.clip(1 - R, 0, 1) ** 2 * .6)
def d_pool():
    q = R + (fbm(120, 2.4) - .5) * .5; k = ss(.80, .75, q); d = np.clip((.80 - q) * 1.8, 0, 1); a = np.maximum(k, ss(.16, .22, blobs(121, 30, .46, .035)) * ss(.98, .93, R))
    return rgba(lerp(rgb(.30, .008, .01), rgb(.15, .004, .006), np.sqrt(d)), a)
def d_spray():   # flung from the bottom edge upwards: long thin drops that get smaller
    r = np.random.default_rng(122); d = np.zeros((N, N))
    for i in range(420):
        q = r.random() ** 1.2; an = (r.random() - .5) * 1.25; cx, cy = .5 + math.sin(an) * q * .92, 1 - math.cos(an) * q * .95; rad = .017 * (1 - q * .72) * (.25 + r.random())
        u = (X - cx) * math.sin(an) - (Y - cy) * math.cos(an); v = (X - cx) * math.cos(an) + (Y - cy) * math.sin(an); d = np.maximum(d, 1 - np.hypot(u / (rad * (1.4 + q * 4.5)), v / rad))
    e = np.minimum(np.minimum(X, 1 - X), np.minimum(Y, 1 - Y)); return blood(np.where(e < .012, 0, d))
def d_drip():   # a wet patch at the top that runs down the wall
    r = np.random.default_rng(123); d = np.zeros((N, N)); n = fbm(124, 1.6)
    d = np.maximum(d, ss(.17, .09, Y + (n - .5) * .22) * ss(.03, .16, X) * ss(.97, .84, X) * .6)
    for i in range(17):
        x = .10 + .8 * r.random(); l = .22 + .74 * r.random() ** 1.4; w = .006 + .011 * r.random(); wx = x + .006 * np.sin(Y * 23 + i)
        d = np.maximum(d, (1 - np.abs(X - wx) / (w * (1.25 - .5 * Y / l))) * (Y < l) * (Y > .05)); d = np.maximum(d, 1 - np.hypot((X - wx) / (w * 1.35), (Y - l) / (w * 2.2)))
    return blood(np.where(Y < .02 + .07 * n + .10 * np.abs(X - .5), 0, np.clip(d, 0, 1)))
def d_speck():   # mist
    r = np.random.default_rng(125); d = np.zeros((N, N))
    for i in range(420):
        an = r.random() * 6.283; q = r.random() ** .8 * .47; rad = .0016 + .008 * r.random() ** 3; d = np.maximum(d, 1 - np.hypot(X - .5 - math.cos(an) * q, Y - .5 - math.sin(an) * q) / rad)
    return blood(np.clip(d, 0, 1))
def d_trail():   # something was dragged along here (tiles top to bottom)
    a = streak(129, 60, .8); edge = .30 + .05 * np.sin(Y * 6.283 * 2) ; m = ss(edge, edge - .10, np.abs(X - .5)); return rgba(lerp(rgb(.34, .01, .012), rgb(.20, .006, .008), fbm(127, 1.6)), m * (.45 + .55 * ss(.2, .55, a)) * .9)
def d_keep():   # the picture of the facility: a screenshot (--render-scene thumb), cropped to the monster and squeezed to a square
    return np.asarray(Image.open(f"{OUT}/dec_32.png").convert("RGBA")) / 255
def d_keep2():   # the picture of Planets Collide: --render-scene pcthumb, squeezed to a square
    return np.asarray(Image.open(f"{OUT}/dec_34.png").convert("RGBA")) / 255
def d_keep7(): return np.asarray(Image.open(f"{OUT}/dec_42.png").convert("RGBA")) / 255   # scribblethumb, bongothumb, canopythumb
def d_keep8(): return np.asarray(Image.open(f"{OUT}/dec_43.png").convert("RGBA")) / 255
def d_keep9(): return np.asarray(Image.open(f"{OUT}/dec_44.png").convert("RGBA")) / 255
def d_keep3(): return np.asarray(Image.open(f"{OUT}/dec_35.png").convert("RGBA")) / 255   # the monkey games: --render-scene towerthumb etc.
def d_keep4(): return np.asarray(Image.open(f"{OUT}/dec_36.png").convert("RGBA")) / 255
def d_keep5(): return np.asarray(Image.open(f"{OUT}/dec_37.png").convert("RGBA")) / 255
def d_keep6(): return np.asarray(Image.open(f"{OUT}/dec_38.png").convert("RGBA")) / 255
def d_clouds():   # weather round a whole world: swirled, longitude across
    n = sphere(); w = np.stack([nfbm(n * 2.2, 280 + i, 4) - .5 for i in range(3)], -1)
    q = n * np.array([1.0, 2.4, 1.0]) * 2.4 + w * 3.2
    a = ss(.50, .74, nfbm(q, 284, 7, .6)) * (.55 + .45 * ss(.35, .65, nfbm(n * 9, 285, 4)))
    return rgba((1, 1, 1), a)
def d_halo():   # air round a world: fills the disc to 0.8 and dies away outside it
    return rgba((1, 1, 1), np.where(R < .8, ss(.55, .8, R), np.exp(-(R - .8) * 17)) * ss(1.0, .94, R))
def d_nebula():
    a = ss(.42, .80, fbm(286, 1.9)) * ss(1.0, .25, R + (fbm(287, 1.6) - .5) * .9)
    return rgba((1, 1, 1), a * (.6 + .8 * fbm(288, 1.1)) * ss(1.0, .6, R))
def d_pane():   # the pane of a hologram: white, with scan lines
    a = .80 + .20 * (np.floor(Y * 128) % 2) - .10 * np.abs(X - .5)
    return np.dstack([np.ones((N, N))] * 3 + [a])
DECS = [d_soft, d_cone, d_grime, d_stain, d_rust, d_blood, d_smear, d_hand, d_claw, d_crack, d_scorch, d_puddle, d_edge, d_shadow, d_web, d_paper, d_glass, d_moss, d_spark] + [(lambda q, i: (lambda: poster(q[0], q[1], q[2], q[3], q[4], 200 + i * 2, q[5])))(q, i) for i, q in enumerate(POST)] + [d_pool, d_spray, d_drip, d_speck, d_trail, d_keep, d_pane, d_keep2, d_keep3, d_keep4, d_keep5, d_keep6, d_clouds, d_halo, d_nebula, d_keep7, d_keep8, d_keep9] + [(lambda i: (lambda: np.asarray(Image.open(f"{OUT}/dec_{i}.png").convert("RGBA")) / 255))(i) for i in range(45, 61)]   # the last sixteen: --render-scene more0_9 .. more15_9
def do_dec(i):
    o = DECS[i](); im = Image.fromarray((np.clip(o, 0, 1) * 255).astype(np.uint8), "RGBA")
    im.save(f"{OUT}/dec_{i:02d}.png", optimize=True)
def job(t): (do_mat if t[0] == 0 else do_dec)(t[1])
def make_font():
    """16 x 6 cells of 64 x 85 px holding a signed distance field; advances go to src/render/font_adv.h"""
    W, H = 1024, 512; big = 4; im = Image.new("L", (W * big, H * big), 0); d = ImageDraw.Draw(im); f = font(56 * big); adv = []
    for c in range(32, 127):
        i = c - 32; x, y = (i % 16) * 64 * big, (i // 16) * 85 * big; w = d.textlength(chr(c), font=f); sc = min(1, 58 * big / max(w, 1)); g = f if sc == 1 else font(int(56 * big * sc)); w = d.textlength(chr(c), font=g)
        d.text((x + 3 * big, y + 66 * big), chr(c), font=g, fill=255, anchor="ls"); adv.append(w / big / 64)
    a = np.asarray(im) > 127
    def dist(m):  # chamfer distance, enough for a 6 px field
        o = np.where(m, 0, 1e3).astype(np.float32)
        for _ in range(26):
            p = np.pad(o, 1, constant_values=1e3)
            o = np.minimum.reduce([o, p[:-2, 1:-1] + 1, p[2:, 1:-1] + 1, p[1:-1, :-2] + 1, p[1:-1, 2:] + 1, p[:-2, :-2] + 1.414, p[:-2, 2:] + 1.414, p[2:, :-2] + 1.414, p[2:, 2:] + 1.414])
        return np.minimum(o, 24)
    s = np.clip(.5 + (dist(~a) - dist(a)) / 48, 0, 1); s = s.reshape(H, big, W, big).mean((1, 3))
    Image.fromarray((s * 255).astype(np.uint8)).save(f"{OUT}/font.png", optimize=True)
    open(os.path.join(os.path.dirname(os.path.abspath(__file__)), "../src/render/font_adv.h"), "w").write("#pragma once\n// Generated by tools/make_textures.py: glyph advances (ASCII 32..126) in cell widths.\nconst float kFontAdv[95] = {" + ", ".join("%.3ff" % v for v in adv) + "};\n")
if __name__ == "__main__":
    os.makedirs(OUT, exist_ok=True); make_font()
    with Pool(4) as p: p.map(job, [(0, i) for i in range(len(MATS))] + [(1, i) for i in range(len(DECS))], chunksize=1)
    print(len(MATS), "materials,", len(DECS), "decals")
