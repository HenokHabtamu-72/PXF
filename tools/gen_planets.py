#!/usr/bin/env python3
"""Generates the planet surface maps used by Planets (equirectangular, seamless).

For every world: <id>_albedo.jpg (1024x512, except Earth), <id>_height.png (512x256, grey),
plus <id>_clouds.jpg / <id>_emission.jpg where the world has them.
Usage: python3 tools/gen_planets.py [outdir] [only_id ...]
"""
import math
import os
import sys

import numpy as np
from PIL import Image

W, H = 1024, 512


# ------------------------------------------------------------------------------------------
# noise
# ------------------------------------------------------------------------------------------
class Perlin:
    GRADS = np.array([[1, 1, 0], [-1, 1, 0], [1, -1, 0], [-1, -1, 0], [1, 0, 1], [-1, 0, 1], [1, 0, -1], [-1, 0, -1],
                      [0, 1, 1], [0, -1, 1], [0, 1, -1], [0, -1, -1], [1, 1, 0], [-1, 1, 0], [0, -1, 1], [0, -1, -1]],
                     dtype=np.float32)

    def __init__(self, seed):
        r = np.random.default_rng(seed)
        p = r.permutation(256).astype(np.int32)
        self.p = np.concatenate([p, p, p[:2]])
        self.off = r.uniform(-100, 100, size=(32, 3)).astype(np.float32)

    def noise(self, x, y, z):
        xi = np.floor(x).astype(np.int32)
        yi = np.floor(y).astype(np.int32)
        zi = np.floor(z).astype(np.int32)
        xf = (x - xi).astype(np.float32)
        yf = (y - yi).astype(np.float32)
        zf = (z - zi).astype(np.float32)
        xi &= 255
        yi &= 255
        zi &= 255
        u = xf * xf * xf * (xf * (xf * 6 - 15) + 10)
        v = yf * yf * yf * (yf * (yf * 6 - 15) + 10)
        w = zf * zf * zf * (zf * (zf * 6 - 15) + 10)
        p = self.p
        a = p[xi] + yi
        aa = p[a] + zi
        ab = p[a + 1] + zi
        b = p[xi + 1] + yi
        ba = p[b] + zi
        bb = p[b + 1] + zi
        G = self.GRADS

        def gr(h, gx, gy, gz):
            g = G[h & 15]
            return g[..., 0] * gx + g[..., 1] * gy + g[..., 2] * gz

        x1 = gr(p[aa], xf, yf, zf) + u * (gr(p[ba], xf - 1, yf, zf) - gr(p[aa], xf, yf, zf))
        x2 = gr(p[ab], xf, yf - 1, zf) + u * (gr(p[bb], xf - 1, yf - 1, zf) - gr(p[ab], xf, yf - 1, zf))
        y1 = x1 + v * (x2 - x1)
        x3 = gr(p[aa + 1], xf, yf, zf - 1) + u * (gr(p[ba + 1], xf - 1, yf, zf - 1) - gr(p[aa + 1], xf, yf, zf - 1))
        x4 = gr(p[ab + 1], xf, yf - 1, zf - 1) + u * (gr(p[bb + 1], xf - 1, yf - 1, zf - 1) - gr(p[ab + 1], xf, yf - 1, zf - 1))
        y2 = x3 + v * (x4 - x3)
        return y1 + w * (y2 - y1)

    def fbm(self, P, freq=1.0, octaves=6, gain=0.5, lac=2.0, ridged=False, start=0):
        x, y, z = P
        total = np.zeros_like(x, dtype=np.float32)
        amp, norm, f = 1.0, 0.0, freq
        for o in range(octaves):
            ox, oy, oz = self.off[(o + start) % 32]
            n = self.noise(x * f + ox, y * f + oy, z * f + oz)
            if ridged:
                n = 1.0 - np.abs(n) * 1.6
                n = n * n
            total += n * amp
            norm += amp
            amp *= gain
            f *= lac
        return total / norm


def sphere(w=W, h=H):
    lon = (np.arange(w) + 0.5) / w * 2 * np.pi - np.pi
    lat = np.pi / 2 - (np.arange(h) + 0.5) / h * np.pi
    LON, LAT = np.meshgrid(lon.astype(np.float32), lat.astype(np.float32))
    x = np.cos(LAT) * np.cos(LON)
    y = np.cos(LAT) * np.sin(LON)
    z = np.sin(LAT)
    return (x, y, z), LAT, LON


def unit(lat_deg, lon_deg):
    la, lo = math.radians(lat_deg), math.radians(lon_deg)
    return np.array([math.cos(la) * math.cos(lo), math.cos(la) * math.sin(lo), math.sin(la)], dtype=np.float32)


def angdist(P, c):
    d = P[0] * c[0] + P[1] * c[1] + P[2] * c[2]
    return np.arccos(np.clip(d, -1.0, 1.0))


def warp(P, noise, k, freq=1.5, octaves=4):
    qx = noise.fbm(P, freq, octaves, start=3)
    qy = noise.fbm(P, freq, octaves, start=9)
    qz = noise.fbm(P, freq, octaves, start=15)
    return (P[0] + k * qx, P[1] + k * qy, P[2] + k * qz)


def smoothstep(a, b, x):
    t = np.clip((x - a) / (b - a), 0.0, 1.0)
    return t * t * (3 - 2 * t)


def ramp(t, stops):
    t = np.asarray(t, dtype=np.float32)
    pos = [s[0] for s in stops]
    out = np.zeros(t.shape + (3,), dtype=np.float32)
    for c in range(3):
        out[..., c] = np.interp(t, pos, [s[1][c] for s in stops])
    return out


def mix(a, b, t):
    a = np.asarray(a, dtype=np.float32)
    b = np.asarray(b, dtype=np.float32)
    t = np.asarray(t, dtype=np.float32)
    if t.ndim == 2:
        t = t[..., None]
    return a + (b - a) * t


def col(r, g, b):
    return np.array([r, g, b], dtype=np.float32)


def norm01(a, lo=1.0, hi=99.0):
    l, h = np.percentile(a, lo), np.percentile(a, hi)
    return np.clip((a - l) / max(1e-6, h - l), 0.0, 1.0)


def craters(P, n, rmin, rmax, seed, depth=1.0, lat_limit=90.0):
    """Returns (height, freshness) maps. rmin/rmax in degrees."""
    r = np.random.default_rng(seed)
    h = np.zeros_like(P[0])
    fresh = np.zeros_like(P[0])
    for i in range(n):
        while True:
            v = r.normal(size=3)
            v /= np.linalg.norm(v)
            if abs(math.degrees(math.asin(v[2]))) <= lat_limit:
                break
        rad = math.radians(rmin * (rmax / rmin) ** (r.random() ** 2.4))
        dot = P[0] * v[0] + P[1] * v[1] + P[2] * v[2]
        cos_lim = math.cos(min(math.pi, rad * 2.6))
        m = dot > cos_lim
        if not m.any():
            continue
        d = np.arccos(np.clip(dot[m], -1, 1)) / rad
        age = r.random()
        k = depth * (rad ** 0.6) * (0.4 + 0.6 * age)
        bowl = np.where(d < 1.0, (d * d - 1.0) * 0.9, 0.0)
        rim = 0.45 * np.exp(-((d - 1.0) / 0.22) ** 2)
        peak = np.where(rad > math.radians(4.0), 0.25 * np.exp(-(d / 0.18) ** 2), 0.0)
        h[m] += (bowl + rim + peak) * k
        if age > 0.82:
            fresh[m] = np.maximum(fresh[m], np.exp(-np.maximum(d - 1.0, 0.0) * 1.4) * (age - 0.82) * 5.0)
    return h, fresh


def rays(P, n, seed, length=25.0):
    """Bright ejecta rays around a few young craters."""
    r = np.random.default_rng(seed)
    out = np.zeros_like(P[0])
    for i in range(n):
        v = r.normal(size=3)
        v /= np.linalg.norm(v)
        d = np.degrees(angdist(P, v))
        # radial streak pattern from the azimuth around the centre
        e1 = np.cross(v, [0.0, 0.0, 1.0]) if abs(v[2]) < 0.9 else np.cross(v, [1.0, 0.0, 0.0])
        e1 /= np.linalg.norm(e1)
        e2 = np.cross(v, e1)
        a = np.arctan2(P[0] * e2[0] + P[1] * e2[1] + P[2] * e2[2], P[0] * e1[0] + P[1] * e1[1] + P[2] * e1[2])
        streak = np.zeros_like(a)
        for k in range(14):
            ang = r.uniform(-np.pi, np.pi)
            wdt = r.uniform(0.03, 0.09)
            dd = np.angle(np.exp(1j * (a - ang)))
            streak = np.maximum(streak, np.exp(-(dd / wdt) ** 2))
        out = np.maximum(out, streak * np.exp(-d / (length * r.uniform(0.5, 1.2))) * (d > 0.6))
    return out


def hillshade(h, LAT, strength):
    hp = np.pad(h, ((1, 1), (0, 0)), mode='edge')
    dy = (hp[2:, :] - hp[:-2, :]) * 0.5
    dx = (np.roll(h, -1, axis=1) - np.roll(h, 1, axis=1)) * 0.5 / np.maximum(np.cos(LAT), 0.08)
    g = dx + dy
    s = np.percentile(np.abs(g), 95) + 1e-9
    return 1.0 + strength * np.clip(g / s, -1.5, 1.5)


def bands(LAT, P, noise, n_bands, turb, seed_shift=0, wobble=0.6):
    """Latitude band pattern with turbulent, sheared edges (gas giants)."""
    Q = warp(P, noise, turb, freq=2.2, octaves=5)
    lat_w = np.arcsin(np.clip(Q[2], -1, 1))
    s = np.sin(lat_w * n_bands + seed_shift) * 0.5 + 0.5
    s2 = np.sin(lat_w * n_bands * 2.7 + 1.3 + seed_shift) * 0.5 + 0.5
    streak = noise.fbm((P[0] * 0.3, P[1] * 0.3, P[2] * 6.0), 2.0, 5, start=20)
    return np.clip(s * 0.7 + s2 * 0.3 * wobble + streak * 0.35, 0, 1)


def storm(P, lat, lon, wlon, wlat, LAT, LON):
    dlon = np.angle(np.exp(1j * (LON - math.radians(lon))))
    dlat = LAT - math.radians(lat)
    d = np.sqrt((dlon / math.radians(wlon)) ** 2 + (dlat / math.radians(wlat)) ** 2)
    return np.exp(-d * d * 2.2), np.arctan2(dlat, dlon), d


def vortex(LAT, LON, lat0, lon0, wlon, wlat):
    """Elliptical local frame around (lat0, lon0): normalised distance d, angle, signed dlat in degrees."""
    dlon = np.degrees(np.angle(np.exp(1j * (LON - math.radians(lon0)))))
    dlat = np.degrees(LAT) - lat0
    u = dlon / wlon
    v = dlat / wlat
    return np.sqrt(u * u + v * v), np.arctan2(v, u), dlat


def giant(P, LAT, LON, seed, profile, turb=2.0, edge=5.0, streak=0.07, mottle=0.05, storms=(), stretch=3.5):
    """Gas giant from an explicit latitude profile [(lat_deg, rgb), ...] sampled at a turbulent latitude.

    Band edges (where the profile changes fastest) get the most turbulence, features are stretched along
    longitude, storms deflect the bands around them and carry their own spiral texture."""
    nz = Perlin(seed)
    latd = np.degrees(LAT)
    lats = np.array([p[0] for p in profile], np.float32)
    cols = np.array([p[1] for p in profile], np.float32)
    grid = np.linspace(-90, 90, 721).astype(np.float32)
    lum = np.interp(grid, lats, cols @ np.array([0.3, 0.59, 0.11], np.float32))
    dl = np.abs(np.gradient(lum, grid))
    k = np.exp(-np.linspace(-3, 3, 31) ** 2)
    dl = np.convolve(dl, k / k.sum(), mode='same')
    dl /= dl.max() + 1e-6
    edge_amt = np.interp(latd, grid, dl)
    Ps = (P[0], P[1], P[2] * stretch)
    Q = warp(Ps, nz, 0.22, 2.0, 4)
    n1 = nz.fbm(Q, 2.4, 6, 0.55)
    n2 = nz.fbm(Q, 7.0, 4, 0.5, start=7)
    lat_w = latd + n1 * (turb + edge * edge_amt) + n2 * (0.6 + 1.6 * edge_amt)
    storm_layers = []
    for s in storms:
        d, ang, dlat = vortex(LAT, LON, s['lat'], s['lon'], s['wlon'], s['wlat'])
        push = s.get('deflect', 0.0) * s['wlat'] * np.exp(-(d / 1.7) ** 2)
        lat_w = lat_w + np.sign(dlat) * push
        storm_layers.append((s, d, ang))
    c = np.stack([np.interp(lat_w, lats, cols[:, i]) for i in range(3)], -1).astype(np.float32)
    st = nz.fbm((P[0] * 0.5, P[1] * 0.5, P[2] * 14.0), 2.0, 5, start=20)
    c *= (1.0 + streak * st)[..., None]
    c *= (1.0 + mottle * nz.fbm(P, 14.0, 4, start=26))[..., None]
    for s, d, ang in storm_layers:
        sw = np.sin(ang * 2.0 - d * s.get('arms', 7.0) + n1 * 3.0) * 0.5 + 0.5
        inner = mix(s['core'], s['rim'], smoothstep(0.0, 1.0, d))
        inner = inner * (1.0 + (sw - 0.5) * s.get('spiral', 0.18))[..., None]
        a = 1.0 - smoothstep(0.82, 1.04, d + n2 * 0.08)
        c = mix(c, inner, a * s.get('alpha', 1.0))
        if 'collar' in s:
            ca = np.exp(-((d - 1.22) / 0.2) ** 2) * s.get('collar_amt', 0.6)
            c = mix(c, s['collar'], ca)
    return c, lat_w, nz


def random_profile(seed, n, dark, light, pole, jitter=0.25):
    r = np.random.default_rng(seed)
    edges = np.sort(r.uniform(-75, 75, n))
    prof = [(-90.0, pole), (-80.0, mix(pole, dark, 0.5))]
    for i, e in enumerate(edges):
        t = r.uniform(0, 1) if i % 2 else r.uniform(0.55, 1.0)
        cc = mix(dark, light, t) * (1.0 + r.uniform(-jitter, jitter) * 0.3)
        prof.append((float(e), np.clip(cc, 0, 1)))
    prof += [(80.0, mix(pole, dark, 0.5)), (90.0, pole)]
    prof.sort(key=lambda p: p[0])
    return prof


def downsample(a, f=2):
    h, w = a.shape[:2]
    return a.reshape(h // f, f, w // f, f, *a.shape[2:]).mean(axis=(1, 3))


# ------------------------------------------------------------------------------------------
def save(outdir, pid, albedo, height, clouds=None, emission=None):
    albedo = np.clip(albedo, 0, 1)
    if pid == 'earth':
        # The original procedural height field still drives the Earth wavetable.
        # Preserve the geographic surface from NASA's Blue Marble collection.
        import shutil
        src = os.path.join(os.path.dirname(__file__), '..', 'Resources', 'planets', 'earth_albedo.jpg')
        dst = os.path.join(outdir, 'earth_albedo.jpg')
        if os.path.realpath(src) != os.path.realpath(dst):
            shutil.copyfile(src, dst)
    else:
        Image.fromarray((albedo * 255 + 0.5).astype(np.uint8), 'RGB').save(
            os.path.join(outdir, pid + '_albedo.jpg'), quality=86, optimize=True, subsampling=0)
    hh = norm01(downsample(height), 0.5, 99.5)
    Image.fromarray((hh * 255 + 0.5).astype(np.uint8), 'L').save(os.path.join(outdir, pid + '_height.png'), optimize=True)
    if clouds is not None:
        Image.fromarray((np.clip(clouds, 0, 1) * 255 + 0.5).astype(np.uint8), 'L').save(
            os.path.join(outdir, pid + '_clouds.jpg'), quality=82, optimize=True)
    if emission is not None:
        e = downsample(np.clip(emission, 0, 1))
        Image.fromarray((e * 255 + 0.5).astype(np.uint8), 'L').save(
            os.path.join(outdir, pid + '_emission.jpg'), quality=85, optimize=True)


def earthlike(P, LAT, LON, seed, land_frac, palette, ice_lat=68.0, cloud_amt=0.55, cloud_seed=None):
    nz = Perlin(seed)
    Q = warp(P, nz, 0.35, 1.2, 4)
    cont = nz.fbm(Q, 1.4, 8, 0.52)
    detail = nz.fbm(P, 9.0, 5, 0.5, start=6)
    hgt = cont + detail * 0.08
    sea = np.percentile(hgt, (1 - land_frac) * 100)
    land = hgt > sea
    elev = np.clip((hgt - sea) / (hgt.max() - sea + 1e-6), 0, 1)
    depth = np.clip((sea - hgt) / (sea - hgt.min() + 1e-6), 0, 1)
    alat = np.degrees(np.abs(LAT))
    moist = nz.fbm(P, 2.5, 5, start=11) * 0.5 + 0.5
    # biomes by latitude + moisture
    desert_band = np.exp(-((alat - 24.0) / 11.0) ** 2)
    arid = np.clip(desert_band * 1.3 - moist * 0.9 + 0.2, 0, 1)
    green = mix(palette['tropic'], palette['temperate'], smoothstep(12, 45, alat))
    green = mix(green, palette['tundra'], smoothstep(50, 66, alat))
    landc = mix(green, palette['desert'], arid)
    landc = mix(landc, palette['mountain'], smoothstep(0.45, 0.85, elev))
    landc = mix(landc, palette['snow'], smoothstep(0.82, 0.95, elev))
    oc = mix(palette['shallow'], palette['deep'], smoothstep(0.0, 0.35, depth))
    alb = np.where(land[..., None], landc, oc)
    ice = smoothstep(ice_lat - 4, ice_lat + 4, alat + nz.fbm(P, 4.0, 4, start=17) * 9.0)
    alb = mix(alb, palette['ice'], ice)
    shade = hillshade(np.where(land, elev, 0.0), LAT, 0.22)
    alb = alb * shade[..., None]
    # clouds
    cn = Perlin(cloud_seed if cloud_seed is not None else seed + 100)
    C = warp(P, cn, 0.55, 2.0, 5)
    c = cn.fbm(C, 2.6, 7, 0.55)
    storm_belts = np.exp(-((alat - 55.0) / 12.0) ** 2) * 0.25 + np.exp(-(alat / 7.0) ** 2) * 0.2
    v = c + storm_belts
    thr = np.percentile(v, (1.0 - cloud_amt) * 100.0)
    wisp = cn.fbm(warp(P, cn, 0.3, 3.0, 3), 6.0, 5, 0.6, start=12)
    clouds = np.clip(smoothstep(thr - 0.06, thr + 0.14, v) + smoothstep(0.1, 0.5, wisp) * smoothstep(thr - 0.3, thr, v) * 0.35, 0, 1)
    height = np.where(land, hgt, sea - depth * 0.15)
    return alb, height, clouds


# ------------------------------------------------------------------------------------------
def make(pid, outdir):
    P, LAT, LON = sphere()
    alat = np.degrees(np.abs(LAT))
    clouds = None
    emission = None

    if pid == 'mercury':
        nz = Perlin(11)
        base = nz.fbm(P, 2.0, 7, 0.55)
        cr, fresh = craters(P, 520, 0.6, 14.0, 101, 1.0)
        plains = smoothstep(0.1, 0.35, nz.fbm(P, 1.2, 4, start=5))
        height = base * 0.25 + cr
        t = norm01(base * 0.4 + cr * 0.6)
        alb = ramp(t, [(0, col(.30, .28, .26)), (.5, col(.52, .49, .45)), (1, col(.70, .67, .62))])
        alb = mix(alb, alb * col(.82, .80, .78), plains)
        alb = mix(alb, col(.86, .84, .80), np.clip(fresh + rays(P, 4, 7, 30) * 0.5, 0, 1) * 0.6)
        alb *= hillshade(height, LAT, 0.35)[..., None]

    elif pid == 'venus':
        nz = Perlin(21)
        Q = warp(P, nz, 0.9, 1.6, 5)
        lat_w = np.arcsin(np.clip(Q[2], -1, 1))
        swirl = nz.fbm(Q, 2.2, 6, 0.55)
        chevron = np.sin(lat_w * 7.0 + np.abs(np.sin(LON * 0.5)) * 2.5 + swirl * 3.0) * 0.5 + 0.5
        t = np.clip(swirl * 0.45 + 0.5 + (chevron - 0.5) * 0.35, 0, 1)
        alb = ramp(t, [(0, col(.62, .45, .22)), (.45, col(.86, .72, .45)), (.75, col(.95, .86, .62)), (1, col(.99, .95, .82))])
        alb = mix(alb, col(.96, .93, .85), smoothstep(65, 85, alat) * 0.5)
        height = t

    elif pid == 'earth':
        pal = dict(tropic=col(.10, .26, .07), temperate=col(.20, .33, .12), tundra=col(.42, .40, .32),
                   desert=col(.78, .64, .42), mountain=col(.45, .38, .30), snow=col(.92, .93, .95),
                   shallow=col(.06, .30, .42), deep=col(.02, .07, .20), ice=col(.93, .95, .98))
        alb, height, clouds = earthlike(P, LAT, LON, 31, 0.30, pal, 71.0, 0.30)

    elif pid == 'luna':
        nz = Perlin(41)
        maria = smoothstep(0.08, 0.28, nz.fbm(P, 1.1, 5, 0.5) + 0.12 * (P[0] > 0))
        base = nz.fbm(P, 4.0, 6, 0.5, start=4)
        cr, fresh = craters(P, 600, 0.5, 16.0, 202, 1.0)
        height = cr - maria * 0.25 + base * 0.1
        t = norm01(base * 0.3 + cr * 0.7)
        high = ramp(t, [(0, col(.45, .44, .42)), (1, col(.80, .79, .76))])
        mare = ramp(t, [(0, col(.20, .20, .21)), (1, col(.38, .37, .37))])
        alb = mix(high, mare, maria * 0.9)
        alb = mix(alb, col(.92, .91, .88), np.clip(fresh * 0.8 + rays(P, 3, 13, 40) * 0.55, 0, 1) * 0.65)
        alb *= hillshade(height, LAT, 0.4)[..., None]

    elif pid == 'mars':
        nz = Perlin(51)
        latd, lond = np.degrees(LAT), np.degrees(LON)
        Q = warp(P, nz, 0.3, 1.2, 4)
        base = nz.fbm(P, 3.0, 7, 0.52, start=3)
        dark = smoothstep(0.12, 0.34, nz.fbm(Q, 1.8, 6, 0.55)) * 0.55
        # classical dark albedo regions (Syrtis Major, Acidalia, Meridiani, Erythraeum, Cimmerium, Sirenum, Tyrrhenum)
        for (la, lo, wl, wa, s) in [(9, 69, 13, 16, 1.0), (46, -30, 22, 9, 0.85), (-2, 2, 18, 5, 0.9), (-24, -40, 26, 9, 0.8),
                                    (-22, 145, 28, 8, 0.85), (-32, -150, 24, 8, 0.8), (-15, 100, 18, 10, 0.75), (-48, 20, 40, 7, 0.5)]:
            g, _, _ = storm(Q, la, lo, wl, wa, LAT + nz.fbm(P, 3.0, 4, start=21) * 0.09, LON + nz.fbm(P, 3.0, 4, start=23) * 0.12)
            dark = np.maximum(dark, smoothstep(0.15, 0.6, g) * s)
        cr, fresh = craters(P, 90, 0.5, 8.0, 303, 0.45)
        # Valles Marineris: a curved, tapered canyon system with Noctis Labyrinthus at its west end
        t = np.clip((lond + 108.0) / 66.0, 0.0, 1.0)
        path = -9.0 + 3.0 * np.sin(t * np.pi * 1.1) - 2.0 * t + nz.fbm(P, 6.0, 3, start=30) * 1.6
        wdt = (0.5 + 1.9 * np.clip(np.sin(t * np.pi), 0, 1) ** 0.7) * (0.75 + 0.5 * (nz.fbm(P, 9.0, 3, start=31) * 0.5 + 0.5))
        inrange = smoothstep(-112, -104, lond) * (1 - smoothstep(-44, -38, lond))
        vm = np.exp(-((latd - path) / wdt) ** 2) * inrange
        side = np.exp(-((latd - path - 3.2 * np.sin(t * 9.0)) / (wdt * 0.4)) ** 2) * inrange * smoothstep(0.25, 0.6, t) * 0.6
        nl = smoothstep(0.55, 0.8, nz.fbm(P, 22.0, 3, ridged=True, start=33)) * np.exp(-((latd + 7) / 5.0) ** 2) * \
            np.exp(-((lond + 103) / 7.0) ** 2)
        canyon = np.clip(vm + side + nl * 0.7, 0, 1)
        # Tharsis volcanoes and Olympus Mons, Hellas and Argyre basins
        vol = np.zeros_like(latd)
        for (la, lo, s) in [(18.4, -134, 9.0), (-0.8, -120.5, 4.5), (1.5, -112.5, 4.0), (12.0, -104.5, 4.0)]:
            d = np.degrees(angdist(P, unit(la, lo))) / s
            vol += np.exp(-d * d * 1.6) * (1.0 - 0.6 * np.exp(-(d / 0.16) ** 2)) + 0.3 * np.exp(-((d - 1.1) / 0.12) ** 2)
        thar, _, _ = storm(P, 0.0, -112.0, 30.0, 25.0, LAT, LON)
        hel, _, _ = storm(P, -42.0, 70.0, 20.0, 14.0, LAT, LON)
        arg, _, _ = storm(P, -49.0, -43.0, 12.0, 9.0, LAT, LON)
        height = base * 0.25 + cr - canyon * 0.9 + vol * 1.2 + thar * 0.5 - hel * 0.7 - arg * 0.4 + 0.25 * smoothstep(-10, 30, -latd)
        t2 = norm01(base)
        alb = ramp(t2, [(0, col(.60, .30, .15)), (.5, col(.76, .43, .23)), (1, col(.87, .58, .36))])
        alb = mix(alb, col(.30, .18, .12), np.clip(dark, 0, 1) * 0.9)
        alb = mix(alb, col(.84, .66, .48), hel * 0.55)
        alb = mix(alb, col(.42, .23, .14), canyon * 0.75)
        alb = mix(alb, col(.80, .52, .32), np.clip(vol, 0, 1) * 0.3)
        cap = smoothstep(77, 84, alat + nz.fbm(P, 5.0, 4, start=8) * 7.0 + 3.0 * (LAT > 0))
        alb = mix(alb, col(.96, .94, .91), cap)
        alb *= hillshade(height, LAT, 0.22)[..., None]

    elif pid == 'ceres':
        nz = Perlin(61)
        base = nz.fbm(P, 3.0, 6, 0.5)
        cr, fresh = craters(P, 380, 0.6, 12.0, 404, 1.0)
        height = base * 0.25 + cr
        t = norm01(base * 0.4 + cr * 0.6)
        alb = ramp(t, [(0, col(.20, .20, .20)), (1, col(.45, .44, .43))])
        spots = np.zeros_like(t)
        for (la, lo, s) in [(20, 120, 1.0), (22, 121.5, 0.6), (-30, -40, 0.5), (10, 40, 0.4)]:
            g, _, _ = storm(P, la, lo, 1.2 * s, 1.2 * s, LAT, LON)
            spots = np.maximum(spots, g)
        alb = mix(alb, col(.97, .97, .95), spots)
        alb *= hillshade(height, LAT, 0.4)[..., None]

    elif pid == 'jupiter':
        Z, Zw, EZ = col(.93, .89, .80), col(.97, .95, .89), col(.91, .84, .69)
        Bd, Pol = col(.54, .35, .24), col(.57, .54, .51)
        prof = [(-90, Pol * 0.85), (-62, Pol), (-53, col(.68, .62, .55)), (-47, col(.74, .65, .54)), (-43, col(.86, .82, .74)),
                (-37.5, Z), (-34, col(.70, .58, .46)), (-29.5, col(.68, .55, .43)), (-27, Zw), (-21, Zw), (-18.5, col(.76, .58, .42)),
                (-14, col(.62, .44, .31)), (-9.5, Bd), (-7, col(.80, .70, .58)), (-5, EZ), (0, col(.93, .87, .73)), (4.5, EZ),
                (6.5, col(.62, .50, .43)), (9, col(.50, .33, .23)), (15, col(.59, .41, .29)), (17.5, col(.79, .67, .53)), (19.5, Z),
                (23, Zw), (25.5, col(.71, .57, .43)), (30, col(.67, .55, .43)), (32.5, col(.88, .84, .76)), (38, Z),
                (41, col(.72, .62, .52)), (44, col(.75, .67, .57)), (47.5, col(.85, .81, .73)), (52, col(.66, .60, .54)),
                (60, Pol), (90, Pol * 0.85)]
        storms = [dict(lat=-22.5, lon=20.0, wlon=12.0, wlat=6.8, core=col(.66, .30, .20), rim=col(.84, .52, .36), arms=9.0,
                       spiral=0.22, deflect=0.55, collar=col(.97, .95, .90), collar_amt=0.55),
                  dict(lat=-33.0, lon=-60.0, wlon=4.2, wlat=2.6, core=col(.86, .62, .48), rim=col(.96, .94, .90), arms=6.0, deflect=0.3),
                  dict(lat=-39.5, lon=95.0, wlon=2.6, wlat=1.8, core=col(.97, .96, .93), rim=col(.94, .92, .88), deflect=0.2),
                  dict(lat=-39.5, lon=130.0, wlon=2.4, wlat=1.7, core=col(.97, .96, .93), rim=col(.94, .92, .88), deflect=0.2),
                  dict(lat=41.0, lon=-120.0, wlon=3.0, wlat=1.8, core=col(.60, .42, .30), rim=col(.70, .55, .42), deflect=0.2),
                  dict(lat=-47.0, lon=170.0, wlon=2.2, wlat=1.5, core=col(.96, .95, .92), rim=col(.92, .90, .86))]
        alb, height, nz = giant(P, LAT, LON, 71, prof, turb=1.6, edge=5.5, streak=0.08, mottle=0.05, storms=storms)
        latd = np.degrees(LAT)
        lond = np.degrees(LON)
        fest = np.zeros_like(latd)
        r = np.random.default_rng(717)
        for k in range(13):
            lon0 = -180 + k * 27.7 + r.uniform(-6, 6)
            t = np.clip((7.5 - latd) / 6.5, 0, 1)
            dl = np.degrees(np.angle(np.exp(1j * np.radians(lond - lon0 + 13.0 * t))))
            wdt = 1.2 + 2.2 * t
            m = np.exp(-(dl / wdt) ** 2) * (latd < 7.8) * (latd > 0.8) * (1.0 - 0.55 * t)
            fest = np.maximum(fest, m * r.uniform(0.5, 1.0))
        fest *= 0.75 + 0.25 * nz.fbm(P, 9.0, 3, start=11)
        alb = mix(alb, col(.40, .43, .48), np.clip(fest, 0, 1) * 0.75)
        for i in range(60):
            la = r.choice([-1, 1]) * r.uniform(52, 82)
            lo = r.uniform(-180, 180)
            sz = r.uniform(0.8, 2.4)
            g, _, _ = storm(P, la, lo, sz * 1.4, sz, LAT, LON)
            alb = mix(alb, col(.82, .80, .76) if r.random() < 0.5 else col(.42, .40, .40), g * 0.5)
        height = norm01(height)

    elif pid == 'io':
        nz = Perlin(81)
        base = nz.fbm(P, 2.5, 6, 0.55) * 0.5 + 0.5
        alb = ramp(base, [(0, col(.80, .62, .25)), (.4, col(.92, .84, .45)), (.7, col(.95, .92, .62)), (1, col(.98, .97, .85))])
        emission = np.zeros_like(base)
        r = np.random.default_rng(808)
        height = base * 0.4
        for i in range(70):
            la = math.degrees(math.asin(r.uniform(-0.95, 0.95)))
            lo = r.uniform(-180, 180)
            s = r.uniform(0.8, 3.5)
            g, _, d = storm(P, la, lo, s, s, LAT, LON)
            alb = mix(alb, col(.12, .08, .05), g * 0.9)
            halo = np.exp(-((d - 2.2) / 0.6) ** 2) * (r.random() < 0.35)
            alb = mix(alb, col(.75, .30, .12), halo * 0.6)
            alb = mix(alb, col(.85, .55, .25), np.exp(-d * d * 0.3) * 0.25)
            emission = np.maximum(emission, np.exp(-d * d * 6.0) * r.uniform(0.5, 1.0))
            height = height - g * 0.5
        pele, _, d = storm(P, -19, -105, 12, 12, LAT, LON)
        alb = mix(alb, col(.72, .28, .12), np.exp(-((d - 1.0) / 0.15) ** 2) * 0.7)
        alb = mix(alb, col(.90, .93, .92), smoothstep(70, 88, alat) * 0.35)

    elif pid == 'europa':
        nz = Perlin(91)
        base = nz.fbm(P, 2.0, 6, 0.5) * 0.5 + 0.5
        alb = ramp(base, [(0, col(.70, .62, .52)), (.5, col(.85, .80, .72)), (1, col(.95, .93, .88))])
        lines = np.zeros_like(base)
        for k in range(5):
            Pn = (P[0] * (1 + k * 0.3), P[1], P[2] * (1 + k * 0.2))
            rid = nz.fbm(Pn, 2.0 + k * 1.3, 4, 0.5, ridged=True, start=10 + 3 * k)
            lines = np.maximum(lines, smoothstep(0.8, 0.97, rid))
        chaos = smoothstep(0.25, 0.45, nz.fbm(P, 3.0, 5, start=29))
        alb = mix(alb, col(.55, .33, .20), lines * 0.75)
        alb = mix(alb, col(.62, .45, .32), chaos * 0.55)
        height = base * 0.3 + lines * 0.5 - chaos * 0.2

    elif pid == 'ganymede':
        nz = Perlin(101)
        dark = smoothstep(-0.05, 0.2, nz.fbm(P, 1.3, 5, 0.5))
        grooves = np.sin(nz.fbm(P, 1.0, 3, start=7) * 40.0) * 0.5 + 0.5
        cr, fresh = craters(P, 300, 0.6, 9.0, 505, 0.9)
        base = nz.fbm(P, 5.0, 5, start=12)
        t = norm01(base * 0.5 + grooves * (1 - dark) * 0.35)
        bright = ramp(t, [(0, col(.52, .50, .47)), (1, col(.78, .76, .72))])
        darkc = ramp(t, [(0, col(.25, .23, .21)), (1, col(.42, .40, .37))])
        alb = mix(bright, darkc, dark)
        alb = mix(alb, col(.92, .92, .90), np.clip(fresh + rays(P, 3, 21, 20) * 0.4, 0, 1) * 0.55)
        alb = mix(alb, col(.88, .89, .92), smoothstep(55, 75, alat) * 0.5)
        height = cr + grooves * (1 - dark) * 0.15 - dark * 0.1
        alb *= hillshade(height, LAT, 0.3)[..., None]

    elif pid == 'callisto':
        nz = Perlin(111)
        base = nz.fbm(P, 2.5, 6, 0.5)
        cr, fresh = craters(P, 900, 0.3, 7.0, 606, 0.9)
        val, _, d = storm(P, 15, -56, 18, 18, LAT, LON)
        rings_v = (np.sin(d * 30.0) * 0.5 + 0.5) * np.exp(-d * 0.8) * (d < 3.0)
        t = norm01(base * 0.5 + cr * 0.5)
        alb = ramp(t, [(0, col(.16, .14, .12)), (1, col(.36, .33, .29))])
        alb = mix(alb, col(.85, .84, .80), np.clip(fresh * 1.2, 0, 1) * 0.8)
        alb = mix(alb, col(.55, .52, .47), np.clip(val * 0.5 + rings_v * 0.35, 0, 1))
        height = cr + rings_v * 0.2 + base * 0.2
        alb *= hillshade(height, LAT, 0.35)[..., None]

    elif pid == 'saturn':
        prof = [(-90, col(.52, .46, .38)), (-76, col(.60, .53, .42)), (-62, col(.72, .64, .49)), (-52, col(.79, .71, .54)),
                (-44, col(.86, .78, .60)), (-37, col(.79, .70, .51)), (-29, col(.87, .79, .61)), (-21, col(.83, .74, .55)),
                (-13, col(.91, .84, .65)), (0, col(.95, .89, .70)), (11, col(.92, .85, .66)), (17, col(.81, .71, .51)),
                (23, col(.88, .80, .62)), (30, col(.79, .69, .50)), (38, col(.86, .78, .60)), (46, col(.75, .67, .51)),
                (54, col(.82, .76, .62)), (62, col(.70, .66, .58)), (70, col(.62, .63, .62)), (77, col(.52, .58, .63)),
                (90, col(.44, .51, .58))]
        alb, height, nz = giant(P, LAT, LON, 121, prof, turb=0.8, edge=2.2, streak=0.045, mottle=0.03,
                                storms=[dict(lat=41.0, lon=-30.0, wlon=3.0, wlat=1.6, core=col(.96, .93, .84), rim=col(.92, .88, .76))])
        latd = np.degrees(LAT)
        colat = 90.0 - latd
        phi = np.mod(np.degrees(LON) + 30.0, 60.0) - 30.0
        rr = 12.5 / np.cos(np.radians(phi))
        inside = smoothstep(0.6, -0.6, colat - rr)
        alb = mix(alb, alb * col(.80, .90, 1.02), inside * 0.6)
        alb = mix(alb, col(.40, .44, .48), np.exp(-((colat - rr) / 0.7) ** 2) * 0.5)
        alb = mix(alb, col(.30, .34, .40), smoothstep(3.0, 0.5, colat) * 0.7)
        height = norm01(height)

    elif pid == 'titan':
        nz = Perlin(131)
        haze = nz.fbm((P[0] * 0.5, P[1] * 0.5, P[2] * 3.0), 2.0, 5) * 0.5 + 0.5
        dunes = smoothstep(0.05, 0.3, nz.fbm(P, 1.5, 5, start=4)) * np.exp(-(np.degrees(LAT) / 25.0) ** 2)
        alb = ramp(haze, [(0, col(.62, .38, .14)), (.5, col(.78, .52, .22)), (1, col(.88, .66, .34))])
        alb = mix(alb, col(.50, .32, .14), dunes * 0.35)
        alb = mix(alb, col(.60, .55, .48), smoothstep(65, 85, np.degrees(LAT)) * 0.3)
        height = haze * 0.5 + dunes * 0.5
        cn = Perlin(132)
        c = cn.fbm((P[0] * 0.6, P[1] * 0.6, P[2] * 4.0), 3.0, 6)
        clouds = smoothstep(0.15, 0.55, c) * 0.55

    elif pid == 'enceladus':
        nz = Perlin(141)
        base = nz.fbm(P, 3.0, 6, 0.5)
        cr, fresh = craters(P, 220, 0.5, 6.0, 707, 0.8, lat_limit=90)
        cr *= smoothstep(-20, 20, np.degrees(LAT))
        t = norm01(base)
        alb = ramp(t, [(0, col(.80, .84, .86)), (1, col(.98, .99, 1.0))])
        stripes = np.zeros_like(t)
        for k in range(4):
            lat0 = -78 + k * 3.2
            wig = nz.fbm(P, 6.0, 3, start=20 + k) * 2.0
            stripes = np.maximum(stripes, np.exp(-((np.degrees(LAT) - lat0 - wig) / 0.7) ** 2) * (np.degrees(LAT) < -68))
        frac = smoothstep(0.86, 0.97, nz.fbm(P, 3.0, 4, ridged=True, start=8))
        alb = mix(alb, col(.45, .65, .80), np.clip(stripes + frac * 0.35, 0, 1))
        height = base * 0.3 + cr - stripes * 0.4
        alb *= hillshade(height, LAT, 0.25)[..., None]

    elif pid == 'uranus':
        prof = [(-90, col(.74, .92, .94)), (-55, col(.70, .90, .92)), (-40, col(.62, .85, .89)), (-20, col(.60, .84, .88)),
                (0, col(.58, .82, .87)), (20, col(.60, .84, .88)), (45, col(.63, .86, .90)), (60, col(.69, .89, .92)), (90, col(.75, .92, .94))]
        alb, height, nz = giant(P, LAT, LON, 151, prof, turb=0.6, edge=1.0, streak=0.025, mottle=0.015)
        height = norm01(height)

    elif pid == 'miranda':
        nz = Perlin(161)
        base = nz.fbm(P, 2.5, 6, 0.5)
        cr, fresh = craters(P, 200, 0.5, 6.0, 808, 0.8)
        cor = np.zeros_like(base)
        for (la, lo, s) in [(-30, 0, 30), (-20, 110, 26), (-35, -110, 24)]:
            g, ang, d = storm(P, la, lo, s, s * 0.8, LAT, LON)
            cor = np.maximum(cor, (np.sin(d * 18.0 + np.cos(ang * 2) * 2.0) * 0.5 + 0.5) * (d < 1.4))
        t = norm01(base * 0.5 + cr * 0.5)
        alb = ramp(t, [(0, col(.45, .45, .46)), (1, col(.75, .75, .76))])
        alb = mix(alb, col(.38, .38, .40), cor * 0.6)
        height = cr + base * 0.2 + cor * 0.35
        alb *= hillshade(height, LAT, 0.4)[..., None]

    elif pid == 'neptune':
        prof = [(-90, col(.20, .32, .74)), (-72, col(.18, .30, .72)), (-62, col(.10, .18, .52)), (-55, col(.22, .38, .82)),
                (-30, col(.25, .42, .87)), (-10, col(.21, .38, .83)), (0, col(.20, .37, .82)), (25, col(.25, .43, .88)),
                (50, col(.23, .40, .85)), (70, col(.20, .35, .80)), (90, col(.19, .33, .77))]
        storms = [dict(lat=-21.0, lon=30.0, wlon=13.0, wlat=6.5, core=col(.05, .09, .34), rim=col(.10, .18, .52), arms=5.0, deflect=0.3)]
        alb, height, nz = giant(P, LAT, LON, 171, prof, turb=1.6, edge=3.0, streak=0.07, mottle=0.04, storms=storms)
        cn = Perlin(172)
        c = cn.fbm(warp((P[0] * 0.5, P[1] * 0.5, P[2] * 6.0), cn, 0.2, 2.0, 3), 2.0, 6)
        belts = np.exp(-((np.degrees(LAT) + 42.0) / 5.0) ** 2) + np.exp(-((np.degrees(LAT) - 28.0) / 6.0) ** 2) * 0.7 + \
            np.exp(-((np.degrees(LAT) + 70.0) / 3.0) ** 2) * 0.6
        comp, _, _ = storm(P, -27.5, 46.0, 7.0, 1.8, LAT, LON)
        clouds = np.clip(smoothstep(0.2, 0.6, c) * belts * 0.9 + comp * 0.9, 0, 1)
        height = norm01(height)

    elif pid == 'triton':
        nz = Perlin(181)
        base = nz.fbm(P, 3.0, 6, 0.5)
        cells = np.abs(nz.fbm(P, 14.0, 2, start=6))
        cant = smoothstep(0.0, 0.25, cells) * smoothstep(-10, 10, np.degrees(LAT))
        t = norm01(base)
        alb = ramp(t, [(0, col(.62, .55, .52)), (1, col(.86, .78, .72))])
        alb = mix(alb, alb * col(.78, .72, .70), cant * 0.6)
        cap = smoothstep(-5, -25, np.degrees(LAT) + nz.fbm(P, 4.0, 3) * 8)
        alb = mix(alb, col(.92, .85, .83), cap * 0.85)
        streaks = smoothstep(0.55, 0.8, nz.fbm((P[0] * 3, P[1] * 3, P[2] * 0.5), 4.0, 3, start=9)) * cap
        alb = mix(alb, col(.35, .28, .27), streaks * 0.7)
        height = base * 0.4 + cant * 0.3

    elif pid == 'pluto':
        nz = Perlin(191)
        base = nz.fbm(P, 2.5, 6, 0.5)
        t = norm01(base)
        alb = ramp(t, [(0, col(.55, .42, .30)), (.5, col(.75, .60, .45)), (1, col(.85, .75, .62))])
        # Tombaugh Regio (heart)
        h1, _, _ = storm(P, 25, 160, 22, 18, LAT, LON)
        h2, _, _ = storm(P, 25, -165, 20, 18, LAT, LON)
        h3, _, _ = storm(P, 5, 178, 14, 14, LAT, LON)
        heart = np.clip(h1 + h2 + h3, 0, 1)
        alb = mix(alb, col(.96, .93, .86), smoothstep(0.2, 0.5, heart))
        # Cthulhu dark region along the equator
        cth = np.exp(-(np.degrees(LAT) / 14.0) ** 2) * smoothstep(-30, 10, np.degrees(LON)) * (1 - smoothstep(120, 150, np.degrees(LON)))
        alb = mix(alb, col(.25, .12, .08), cth * smoothstep(-0.2, 0.3, nz.fbm(P, 3.0, 4, start=3) + 0.3))
        cr, fresh = craters(P, 160, 0.5, 6.0, 909, 0.7)
        height = base * 0.4 + cr - heart * 0.3
        alb *= hillshade(height, LAT, 0.3)[..., None]

    elif pid == 'eris':
        nz = Perlin(201)
        base = nz.fbm(P, 3.0, 6, 0.5)
        cr, _ = craters(P, 120, 0.5, 5.0, 1001, 0.6)
        t = norm01(base)
        alb = ramp(t, [(0, col(.78, .77, .75)), (1, col(.96, .96, .94))])
        height = base * 0.5 + cr
        alb *= hillshade(height, LAT, 0.2)[..., None]

    elif pid == 'sedna':
        nz = Perlin(211)
        base = nz.fbm(P, 2.5, 7, 0.55)
        t = norm01(base)
        alb = ramp(t, [(0, col(.40, .14, .08)), (.5, col(.62, .26, .14)), (1, col(.76, .40, .24))])
        cr, _ = craters(P, 90, 0.5, 6.0, 1101, 0.6)
        height = base * 0.6 + cr
        alb *= hillshade(height, LAT, 0.25)[..., None]

    elif pid == 'kepler22b':
        pal = dict(tropic=col(.12, .30, .14), temperate=col(.18, .34, .16), tundra=col(.40, .42, .36),
                   desert=col(.66, .60, .44), mountain=col(.40, .38, .33), snow=col(.92, .93, .95),
                   shallow=col(.05, .35, .50), deep=col(.01, .08, .26), ice=col(.90, .94, .98))
        alb, height, clouds = earthlike(P, LAT, LON, 221, 0.06, pal, 76.0, 0.45)

    elif pid == 'kepler452b':
        pal = dict(tropic=col(.32, .30, .12), temperate=col(.36, .34, .16), tundra=col(.50, .44, .34),
                   desert=col(.80, .58, .34), mountain=col(.52, .40, .30), snow=col(.90, .90, .88),
                   shallow=col(.10, .32, .38), deep=col(.03, .10, .20), ice=col(.90, .92, .94))
        alb, height, clouds = earthlike(P, LAT, LON, 231, 0.46, pal, 78.0, 0.35)

    elif pid == 'proximab':
        nz = Perlin(241)
        sub = angdist(P, unit(0, 0))
        oc = np.degrees(sub) < 42 + nz.fbm(P, 3.0, 5) * 10
        cracks = smoothstep(0.85, 0.97, nz.fbm(P, 3.0, 5, ridged=True, start=5))
        ice = ramp(norm01(nz.fbm(P, 4.0, 5, start=8)), [(0, col(.70, .78, .86)), (1, col(.93, .96, 1.0))])
        ice = mix(ice, col(.45, .55, .70), cracks * 0.6)
        water = ramp(np.clip(np.degrees(sub) / 42.0, 0, 1), [(0, col(.02, .08, .25)), (.8, col(.04, .18, .38)), (1, col(.25, .45, .55))])
        alb = np.where(oc[..., None], water, ice)
        land = smoothstep(0.92, 1.0, np.degrees(sub) / 42.0) * (1 - smoothstep(1.0, 1.15, np.degrees(sub) / 42.0))
        alb = mix(alb, col(.35, .28, .22), land * 0.6)
        height = np.where(oc, -0.3, 0.2 + cracks * 0.2) + nz.fbm(P, 6.0, 4, start=2) * 0.1

    elif pid == 'trappist1e':
        pal = dict(tropic=col(.30, .10, .20), temperate=col(.34, .14, .22), tundra=col(.40, .30, .30),
                   desert=col(.66, .42, .36), mountain=col(.40, .30, .28), snow=col(.95, .90, .90),
                   shallow=col(.10, .25, .38), deep=col(.03, .07, .18), ice=col(.94, .92, .94))
        alb, height, clouds = earthlike(P, LAT, LON, 251, 0.38, pal, 64.0, 0.32)

    elif pid == 'kepler16b':
        prof = random_profile(261, 14, col(.46, .44, .40), col(.84, .80, .72), col(.50, .50, .50))
        alb, height, nz = giant(P, LAT, LON, 261, prof, turb=1.2, edge=3.5, streak=0.06, mottle=0.04,
                                storms=[dict(lat=28.0, lon=60.0, wlon=6.0, wlat=3.5, core=col(.55, .50, .44), rim=col(.75, .70, .62), deflect=0.4)])
        height = norm01(height)

    elif pid == 'cancri55e':
        nz = Perlin(271)
        rid = nz.fbm(warp(P, nz, 0.2, 2.0, 3), 3.0, 6, 0.55, ridged=True)
        lava = smoothstep(0.72, 0.92, rid)
        seas = smoothstep(0.25, 0.4, nz.fbm(P, 1.4, 5, start=13))
        hot = np.clip(lava + seas, 0, 1)
        crust = ramp(norm01(nz.fbm(P, 6.0, 5, start=4)), [(0, col(.04, .03, .03)), (1, col(.16, .12, .10))])
        alb = mix(crust, ramp(hot, [(0, col(.30, .08, .02)), (.6, col(.85, .30, .05)), (1, col(1.0, .75, .30))]), hot)
        emission = hot
        height = -hot * 0.5 + nz.fbm(P, 5.0, 5) * 0.3

    elif pid == 'hd189733b':
        prof = random_profile(281, 10, col(.05, .14, .52), col(.30, .52, .95), col(.08, .18, .58))
        alb, height, nz = giant(P, LAT, LON, 281, prof, turb=2.5, edge=5.0, streak=0.14, mottle=0.06,
                                storms=[dict(lat=12.0, lon=-40.0, wlon=10.0, wlat=5.0, core=col(.55, .75, 1.0), rim=col(.20, .40, .85), arms=8.0, spiral=0.3, deflect=0.4)])
        height = norm01(height)

    elif pid == 'wasp12b':
        prof = random_profile(291, 9, col(.06, .03, .03), col(.62, .22, .07), col(.10, .05, .04))
        alb, height, nz = giant(P, LAT, LON, 291, prof, turb=3.0, edge=6.0, streak=0.2, mottle=0.1)
        height = norm01(height)
        emission = np.clip(smoothstep(0.35, 0.95, height) * (0.6 + 0.4 * nz.fbm(P, 6.0, 4, start=9)), 0, 1)

    elif pid == 'tres2b':
        prof = random_profile(301, 9, col(.015, .012, .012), col(.12, .05, .04), col(.03, .02, .02))
        alb, height, nz = giant(P, LAT, LON, 301, prof, turb=2.0, edge=5.0, streak=0.25, mottle=0.12)
        height = norm01(height)
        emission = np.clip(smoothstep(0.45, 1.0, height) * 0.75, 0, 1)

    elif pid == 'j1407b':
        prof = random_profile(311, 13, col(.38, .26, .18), col(.86, .70, .52), col(.42, .34, .28))
        alb, height, nz = giant(P, LAT, LON, 311, prof, turb=1.4, edge=4.0, streak=0.08, mottle=0.05,
                                storms=[dict(lat=-18.0, lon=100.0, wlon=9.0, wlat=5.0, core=col(.92, .84, .70), rim=col(.70, .52, .38), arms=7.0, deflect=0.5)])
        height = norm01(height)

    elif pid == 'gj1214b':
        nz = Perlin(321)
        b = bands(LAT, P, nz, 6.0, 0.15)
        alb = ramp(b, [(0, col(.40, .52, .60)), (.5, col(.58, .68, .74)), (1, col(.78, .84, .88))])
        height = b
        cn = Perlin(322)
        clouds = smoothstep(0.1, 0.6, cn.fbm(warp(P, cn, 0.4, 2, 4), 2.5, 6)) * 0.75

    elif pid == 'poltergeist':
        nz = Perlin(331)
        base = nz.fbm(P, 2.5, 7, 0.55)
        cr, _ = craters(P, 240, 0.5, 8.0, 1301, 0.9)
        t = norm01(base * 0.5 + cr * 0.5)
        alb = ramp(t, [(0, col(.10, .08, .14)), (.5, col(.22, .18, .28)), (1, col(.36, .32, .44))])
        aur = np.exp(-((alat - 68.0) / 5.0) ** 2) * (nz.fbm((P[0] * 2, P[1] * 2, P[2] * 0.3), 3.0, 4, start=7) * 0.5 + 0.5)
        emission = np.clip(aur * 1.6, 0, 1)
        height = base * 0.4 + cr
        alb *= hillshade(height, LAT, 0.35)[..., None]
        alb = mix(alb, col(.30, .85, .65), emission * 0.5)

    else:
        raise SystemExit('unknown planet ' + pid)

    save(outdir, pid, alb, height, clouds, emission)


ORDER = ['mercury', 'venus', 'earth', 'luna', 'mars', 'ceres', 'jupiter', 'io', 'europa', 'ganymede', 'callisto',
         'saturn', 'titan', 'enceladus', 'uranus', 'miranda', 'neptune', 'triton', 'pluto', 'eris', 'sedna',
         'kepler22b', 'kepler452b', 'proximab', 'trappist1e', 'kepler16b', 'cancri55e', 'hd189733b', 'wasp12b',
         'tres2b', 'j1407b', 'gj1214b', 'poltergeist']

if __name__ == '__main__':
    out = sys.argv[1] if len(sys.argv) > 1 else 'Resources/planets'
    os.makedirs(out, exist_ok=True)
    only = sys.argv[2:]
    for pid in ORDER:
        if only and pid not in only:
            continue
        make(pid, out)
        print('made', pid, flush=True)
