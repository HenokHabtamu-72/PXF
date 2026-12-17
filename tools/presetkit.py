"""Preset design kit for the Planets factory library.

Every value and every modulation route is validated against the parameter registry
(dumped by `planets_render params`). Presets are written as data tables by gen_presets.py.
"""
import os
import re
import subprocess
import sys

ROOT = os.path.dirname (os.path.dirname (os.path.abspath (__file__)))
TOOL = os.path.join (ROOT, "build", "planets_render_artefacts", "Release", "planets_render")

CATEGORIES = ["Arps", "Basses", "Synths", "Keys", "Plucks", "Leads", "FX", "Textures"]

# --------------------------------------------------------------------------------------------
# registry
# --------------------------------------------------------------------------------------------
LINE = re.compile (r"^(\S+)\s+(float|choice|bool|int)\s+(\S+)\s+(\S+)\s+def\s+(\S+)\s+skew\s+(\S+)\s+([M-])\s?(.*)$")


def load_registry():
    path = os.environ.get ("PLANETS_PARAMS")
    text = open (path).read() if path else subprocess.check_output ([TOOL, "params"]).decode()
    reg = {}
    for line in text.splitlines():
        m = LINE.match (line.rstrip())
        if not m:
            continue
        pid, kind, mn, mx, df, skew, mod, ch = m.groups()
        reg[pid] = dict (kind=kind, min=float (mn), max=float (mx), defv=float (df), skew=float (skew),
                         mod=(mod == "M"), choices=ch.split ("|") if kind == "choice" else [])
    if len (reg) < 500:
        sys.exit ("registry looks wrong (%d params)" % len (reg))
    return reg


REG = load_registry()
ORDER = {k: i for i, k in enumerate (REG.keys())}

SRC = {"none": "msNone", "one": "msConst", "vel": "msVelocity", "note": "msNote", "mw": "msModWheel",
       "pb": "msPitchBend", "at": "msAftertouch", "rnd": "msRandom", "gate": "msGate"}
for _i in range (1, 5):
    SRC["env%d" % _i] = "msEnv%d" % _i
    SRC["orb%d" % _i] = "msOrb%d" % _i
for _i in range (1, 9):
    SRC["lfo%d" % _i] = "msLfo%d" % _i
    SRC["m%d" % _i] = "msMacro%d" % _i
# generators: recorded motion, the gravity pair, envelope follower, note interval, playing energy
SRC.update ({"mot1": "msMotion1", "mot2": "msMotion2", "chx": "msChaosX", "chy": "msChaosY", "fol": "msFollow",
             "int": "msInterval", "nrg": "msEnergy"})

SHAPES = ["Sine", "Triangle", "Saw Down", "Saw Up", "Square", "Pulse 25", "Pump", "Exp Decay", "Exp Rise", "Stairs 4",
          "Stairs 8", "Bounce", "Hump", "Gate 1/16", "Trance", "Wobble", "S-Curve", "Twin Peaks", "Spike", "Orbit"]

PLANETS = ["Mercury", "Venus", "Earth", "Luna", "Mars", "Ceres", "Jupiter", "Io", "Europa", "Ganymede", "Callisto",
           "Saturn", "Titan", "Enceladus", "Uranus", "Miranda", "Neptune", "Triton", "Pluto", "Eris", "Sedna",
           "Kepler-22b", "Kepler-452b", "Proxima b", "TRAPPIST-1e", "Kepler-16b", "55 Cancri e", "HD 189733 b",
           "WASP-12b", "TrES-2b", "J1407b", "GJ 1214 b", "Poltergeist"]
WORLD = {n: i for i, n in enumerate (PLANETS)}

MAX_SLOTS = 32


def norm (pid, value):
    """Plain -> normalised value, as the engine sees it."""
    d = REG[pid]
    if d["max"] == d["min"]:
        return 0.0
    x = (value - d["min"]) / (d["max"] - d["min"])
    x = min (1.0, max (0.0, x))
    return x ** d["skew"] if d["skew"] != 1.0 else x


def denorm (pid, x):
    d = REG[pid]
    x = min (1.0, max (0.0, x))
    if d["skew"] != 1.0:
        x = x ** (1.0 / d["skew"])
    return d["min"] + x * (d["max"] - d["min"])


# --------------------------------------------------------------------------------------------
class Preset:
    def __init__ (self, name, cat, world, desc=""):
        assert cat in CATEGORIES, cat
        assert '"' not in name and '"' not in desc and "\\" not in desc, name
        self.name, self.cat, self.desc = name, cat, desc
        self.world = WORLD[world] if isinstance (world, str) else world
        assert 0 <= self.world < len (PLANETS), name
        self.vals = {}
        self.mods = []
        self.lfos = {}
        self.macros = {}
        self.fxorder = None
        self.static_ok = False      # Init only: allowed to be static

    # ---- values ----------------------------------------------------------------------------
    def v (self, pid, val):
        d = REG.get (pid)
        if d is None:
            raise KeyError ("%s: unknown parameter %s" % (self.name, pid))
        k = d["kind"]
        if k == "choice":
            if isinstance (val, str):
                if val not in d["choices"]:
                    raise ValueError ("%s: %s has no choice '%s'" % (self.name, pid, val))
                val = d["choices"].index (val)
            if not (isinstance (val, int) and 0 <= val < len (d["choices"])):
                raise ValueError ("%s: %s choice %r out of range" % (self.name, pid, val))
        elif k == "bool":
            val = 1 if val else 0
        elif k == "int":
            if int (val) != val or not d["min"] <= val <= d["max"]:
                raise ValueError ("%s: %s int %r out of range" % (self.name, pid, val))
            val = int (val)
        else:
            val = float (val)
            lo, hi = d["min"], d["max"]
            if not (lo - 1e-6 <= val <= hi + 1e-6):
                raise ValueError ("%s: %s = %r outside [%g, %g]" % (self.name, pid, val, lo, hi))
            val = min (hi, max (lo, val))
        self.vals[pid] = val
        return self

    def get (self, pid):
        return self.vals.get (pid, REG[pid]["defv"])

    def set (self, **kw):
        for k, val in kw.items():
            self.v (k, val)
        return self

    # ---- modulation ------------------------------------------------------------------------
    def m (self, src, dest, amt, bi=False, via="none", curve=0.0):
        if src not in SRC or via not in SRC:
            raise KeyError ("%s: bad source %s/%s" % (self.name, src, via))
        d = REG.get (dest)
        if d is None or not d["mod"]:
            raise KeyError ("%s: %s is not a modulation destination" % (self.name, dest))
        amt = round (float (amt), 4)
        if not -1.0 <= amt <= 1.0 or not -1.0 <= curve <= 1.0:
            raise ValueError ("%s: amount/curve out of range for %s (%r)" % (self.name, dest, amt))
        for i, x in enumerate (self.mods):
            if x[0] == src and x[1] == dest:
                self.mods[i] = (src, dest, amt, bi, via, curve)
                return self
        self.mods.append ((src, dest, amt, bi, via, curve))
        return self

    def octs (self, dest, octaves):
        """Mod amount that moves a frequency parameter by 'octaves' from its value in this preset."""
        base = self.get (dest)
        d = REG[dest]
        target = min (d["max"], max (d["min"], base * (2.0 ** octaves)))
        return round (norm (dest, target) - norm (dest, base), 4)

    def to (self, dest, target):
        """Mod amount that moves 'dest' from its value in this preset to 'target' (plain units)."""
        return round (norm (dest, target) - norm (dest, self.get (dest)), 4)

    def lfo_shape (self, i, shape):
        """i = 1..8; shape = library name/index or a list of (x, y, curve) points."""
        if isinstance (shape, str):
            shape = SHAPES.index (shape)
        if isinstance (shape, int):
            assert 0 <= shape < len (SHAPES)
        else:
            pts = [tuple (float (c) for c in q) for q in shape]
            assert len (pts) >= 2 and pts[0][0] == 0 and pts[-1][0] == 1, self.name
            for x, y, c in pts:
                assert 0 <= x <= 1 and 0 <= y <= 1 and -1 <= c <= 1, self.name
            shape = pts
        self.lfos[i] = shape
        return self

    def macro (self, i, name, routes=(), value=None):
        """i = 1..8. routes: (dest, amount) or (dest, amount, bipolar)."""
        assert 1 <= i <= 8 and len (name) <= 12, (self.name, name)
        self.macros[i] = name
        for r in routes:
            self.m ("m%d" % i, r[0], r[1], r[2] if len (r) > 2 else False)
        if value is not None:
            self.v ("macro%d" % i, value)
        return self

    def order (self, *ids):
        self.fxorder = ",".join (ids)
        return self

    # ---- checks ----------------------------------------------------------------------------
    def check (self):
        if len (self.mods) > MAX_SLOTS:
            raise ValueError ("%s: %d modulation routes (max %d)" % (self.name, len (self.mods), MAX_SLOTS))
        if self.name != "Init":
            if not 4 <= len (self.macros) <= 8:
                raise ValueError ("%s: needs 4-8 named macros (has %d)" % (self.name, len (self.macros)))
            used = set()
            for s, d, a, bi, via, c in self.mods:
                for x in (s, via):
                    if x.startswith ("m") and x[1:].isdigit():
                        used.add (int (x[1:]))
            for i in self.macros:
                if i not in used:
                    raise ValueError ("%s: macro %d (%s) has no routes" % (self.name, i, self.macros[i]))
            for i in range (1, 5):
                if i not in self.macros:
                    raise ValueError ("%s: macros 1-4 must all be named" % self.name)
            if not any (s == "mw" or via == "mw" for s, d, a, bi, via, c in self.mods):
                raise ValueError ("%s: nothing on the mod wheel" % self.name)
        # every LFO/orbit/env used as a source must be configured sensibly: just make sure the
        # sources exist; envelopes 2-4 default to a usable ADSR.
        for s, d, a, bi, via, c in self.mods:
            if abs (a) < 1e-4:
                raise ValueError ("%s: zero-amount route %s -> %s" % (self.name, s, d))


LIB = []


def new (name, cat, world, desc=""):
    for p in LIB:
        if p.name == name:
            raise ValueError ("duplicate preset name " + name)
    p = Preset (name, cat, world, desc)
    LIB.append (p)
    return p


# --------------------------------------------------------------------------------------------
# building blocks
# --------------------------------------------------------------------------------------------
ENG = {"wt": "Wavetable", "analog": "Analog", "fm": "FM", "add": "Additive", "gr": "Granular", "modal": "Modal",
       "chaos": "Chaos", "spec": "Spectral"}

# analog shape positions
SINE, TRI, SAW, PULSE = 0.0, 0.3333, 0.6667, 1.0


def tbl (t):
    """Wavetable by name, '@World' for a planet terrain table."""
    return "Planet: " + t[1:] if isinstance (t, str) and t.startswith ("@") else t


def grain (s):
    """Grain source by name, '@World' for a planet surface."""
    return "Surface: " + s[1:] if isinstance (s, str) and s.startswith ("@") else s


def osc (p, L, engine="wt", **kw):
    pre = "osc%s_" % L
    p.v (pre + "on", 1).v (pre + "engine", ENG[engine])
    for k, val in kw.items():
        if k == "table":
            val = tbl (val)
        elif k == "src":
            k, val = "gr_src", grain (val)
        if k in ("warp1", "warp2") and isinstance (val, tuple):
            p.v (pre + k, val[0]).v (pre + k + "_amt", val[1])
            continue
        p.v (pre + k, val)
    return p


def off (p, L):
    return p.v ("osc%s_on" % L, 0)


def sub (p, shape="Sine", oct="-1", level=0.6, route="Direct", pan=None):
    p.v ("sub_on", 1).v ("sub_shape", shape).v ("sub_oct", oct).v ("sub_level", level).v ("sub_route", route)
    if pan is not None:
        p.v ("sub_pan", pan)
    return p


def noise (p, type="White", level=0.2, color=None, track=None, route="Filter 1", pan=None):
    p.v ("noise_on", 1).v ("noise_type", type).v ("noise_level", level).v ("noise_route", route)
    for k, val in (("color", color), ("track", track), ("pan", pan)):
        if val is not None:
            p.v ("noise_" + k, val)
    return p


def filt (p, n, ftype, cutoff, res=None, drive=None, key=None, aux=None, mix=None, stereo=None, gain=None):
    pre = "filt%d_" % n
    p.v (pre + "on", 1).v (pre + "type", ftype).v (pre + "cutoff", cutoff)
    for k, val in (("res", res), ("drive", drive), ("key", key), ("aux", aux), ("mix", mix), ("stereo", stereo), ("gain", gain)):
        if val is not None:
            p.v (pre + k, val)
    return p


def serial (p):
    return p.v ("filter_mode", "Serial")


def env (p, n, a, d, s, r, hold=None, delay=None, ac=None, dc=None, rc=None):
    pre = "env%d_" % n
    p.v (pre + "attack", a).v (pre + "decay", d).v (pre + "sustain", s).v (pre + "release", r)
    for k, val in (("hold", hold), ("delay", delay), ("acurve", ac), ("dcurve", dc), ("rcurve", rc)):
        if val is not None:
            p.v (pre + k, val)
    return p


def amp (p, a, d, s, r, **kw):
    return env (p, 1, a, d, s, r, **kw)


def lfo (p, n, shape=None, type=None, div=None, rate=None, mode=None, phase=None, delay=None, rise=None, smooth=None):
    pre = "lfo%d_" % n
    if type is not None:
        p.v (pre + "type", type)
    if rate is not None:
        p.v (pre + "sync", 0).v (pre + "rate", rate)
    if div is not None:
        p.v (pre + "sync", 1).v (pre + "div", div)
    for k, val in (("mode", mode), ("phase", phase), ("delay", delay), ("rise", rise), ("smooth", smooth)):
        if val is not None:
            p.v (pre + k, val)
    if shape is not None:
        p.lfo_shape (n, shape)
    return p


def orbit (p, n, div=None, rate=None, ecc=None, tilt=None, phase=None, out=None, size=None):
    pre = "orb%d_" % n
    if rate is not None:
        p.v (pre + "sync", 0).v (pre + "rate", rate)
    if div is not None:
        p.v (pre + "sync", 1).v (pre + "div", div)
    for k, val in (("ecc", ecc), ("tilt", tilt), ("phase", phase), ("out", out), ("size", size)):
        if val is not None:
            p.v (pre + k, val)
    return p


def body (p, type="Strings", feed=0.4, decay=5.0, bright=0.5, bloom=0.3, width=0.7, mix=0.35, tune=None, root=None, scale=None):
    """The shared resonant body after the voices: it rings on and remembers what was played."""
    p.v ("body_on", 1).v ("body_type", type).v ("body_feed", feed).v ("body_decay", decay).v ("body_bright", bright)
    p.v ("body_bloom", bloom).v ("body_width", width).v ("body_mix", mix)
    for k, val in (("tune", tune), ("root", root), ("scale", scale)):
        if val is not None:
            p.v ("body_" + k, val)
    return p


def gravity (p, rate=0.3, amount=0.4, smooth=0.2, div=None):
    """The gravity pair (a strange attractor): sources chx / chy."""
    p.v ("chaos_amount", amount).v ("chaos_smooth", smooth)
    if div is not None:
        p.v ("chaos_sync", 1).v ("chaos_div", div)
    else:
        p.v ("chaos_sync", 0).v ("chaos_rate", rate)
    return p


def follower (p, mode="Voice", attack=0.01, release=0.25, gain=6.0):
    return p.v ("follow_mode", mode).v ("follow_attack", attack).v ("follow_release", release).v ("follow_gain", gain)


def energy (p, rise=0.2, decay=3.0):
    return p.v ("energy_rise", rise).v ("energy_decay", decay)


def fx (p, name, **kw):
    p.v ("fx_%s_on" % name, 1)
    for k, val in kw.items():
        p.v ("fx_%s_%s" % (name, k), val)
    return p


def mono (p, glide=0.0, legato=True, mode="Legato"):
    p.v ("mono", 1).v ("legato", 1 if legato else 0)
    if glide > 0:
        p.v ("glide", glide).v ("glide_mode", mode)
    return p


def poly (p, n):
    return p.v ("poly", n)


def arp (p, mode="Up", rate="1/16", oct=1, gate=0.6, swing=None, hold=None, vel=None):
    p.v ("arp_on", 1).v ("arp_mode", mode).v ("arp_rate", rate).v ("arp_oct", oct).v ("arp_gate", gate)
    if swing is not None:
        p.v ("arp_swing", swing)
    if hold is not None:
        p.v ("arp_hold", hold)
    if vel is not None:
        p.v ("arp_vel", vel)
    return p


def vibrato (p, oscs="A", cents=10.0, rate=5.4, n=8, via="mw", delay=0.25, rise=0.5):
    """Pitch vibrato on the given oscillators, scaled by 'via' (mod wheel by default)."""
    lfo (p, n, shape="Sine", rate=rate, mode="Retrig", delay=delay, rise=rise)
    for L in oscs:
        p.m ("lfo%d" % n, "osc%s_fine" % L, cents / 200.0, True, via)
    return p


# ---- FX ------------------------------------------------------------------------------------
def space (p, mode="Hall", mix=0.25, decay=3.0, size=0.6, predelay=15.0, damp=8000.0, lowcut=150.0, mod=0.35, width=1.0):
    return fx (p, "atmos", mode=mode, mix=mix, decay=decay, size=size, predelay=predelay, damp=damp, lowcut=lowcut,
               mod=mod, width=width)


def echo (p, div="1/8D", fb=0.35, mix=0.18, mode="Ping-Pong", lp=6500.0, hp=180.0, wow=0.0):
    return fx (p, "delay", sync=1, div=div, feedback=fb, mix=mix, mode=mode, lp=lp, hp=hp, wow=wow)


def chorus (p, mix=0.35, rate=0.6, depth=0.45, delay=12.0, fb=0.12, width=1.0):
    return fx (p, "chorus", mix=mix, rate=rate, depth=depth, delay=delay, feedback=fb, width=width)


def drive (p, type="Tube", amount=0.35, tone=0.0, mix=1.0, out=0.0, bias=None):
    fx (p, "drive", type=type, amount=amount, tone=tone, mix=mix, out=out)
    if bias is not None:
        p.v ("fx_drive_bias", bias)
    return p


def ott (p, mix=0.35, up=0.55, down=0.8, time=0.3, out=0.0):
    return fx (p, "ott", mix=mix, up=up, down=down, time=time, out=out)


def comp (p, threshold=-18.0, ratio=4.0, attack=5.0, release=120.0, makeup=3.0, mix=1.0):
    return fx (p, "comp", threshold=threshold, ratio=ratio, attack=attack, release=release, makeup=makeup, mix=mix)


def bassmono (p, hz=140.0, width=1.0):
    return fx (p, "utility", bass_mono=hz, width=width)


def width (p, w=1.3):
    return fx (p, "utility", width=w)


def eq (p, low=None, mid=None, high=None):
    fx (p, "eq")
    if low:
        p.v ("fx_eq_low_freq", low[0]).v ("fx_eq_low_gain", low[1])
    if mid:
        p.v ("fx_eq_mid_freq", mid[0]).v ("fx_eq_mid_gain", mid[1])
        if len (mid) > 2:
            p.v ("fx_eq_mid_q", mid[2])
    if high:
        p.v ("fx_eq_high_freq", high[0]).v ("fx_eq_high_gain", high[1])
    return p


def phaser (p, rate=0.3, depth=0.7, fb=0.5, stages=6, center=800.0, mix=0.5):
    return fx (p, "phaser", rate=rate, depth=depth, feedback=fb, stages=stages, center=center, mix=mix)


def flanger (p, rate=0.2, depth=0.6, fb=0.5, delay=2.0, mix=0.5):
    return fx (p, "flanger", rate=rate, depth=depth, feedback=fb, delay=delay, mix=mix)


def dimension (p, size=0.5, rate=0.5, detune=0.3, width=1.0, mix=0.5):
    return fx (p, "dimension", size=size, rate=rate, detune=detune, width=width, mix=mix)


def redshift (p, div="1/4", shift=12.0, fb=0.5, diffuse=0.5, tone=6000.0, mix=0.25):
    return fx (p, "redshift", sync=1, div=div, shift=shift, feedback=fb, diffuse=diffuse, tone=tone, mix=mix)


def nebula (p, size=0.12, density=20.0, spray=0.5, pitch=0.0, pitch_rand=0.0, fb=0.2, reverse=0.2, width=0.8, mix=0.35, freeze=False):
    fx (p, "nebula", size=size, density=density, spray=spray, pitch=pitch, pitch_rand=pitch_rand, feedback=fb,
        reverse=reverse, width=width, mix=mix)
    if freeze:
        p.v ("fx_nebula_freeze", 1)
    return p


def rings (p, tune=0.0, decay=0.6, bright=0.6, struct=0.3, track="Notes", mix=0.4):
    return fx (p, "rings", tune=tune, decay=decay, bright=bright, struct=struct, track=track, mix=mix)


def lofi (p, bits=10.0, rate=16000.0, wow=0.2, flutter=0.2, noise=0.1, crackle=0.1, tone=9000.0, mix=1.0):
    return fx (p, "lofi", bits=bits, rate=rate, wow=wow, flutter=flutter, noise=noise, crackle=crackle, tone=tone, mix=mix)


def shift (p, mode="Shift Up", freq=20.0, stereo=0.0, fb=0.0, mix=0.5):
    return fx (p, "shift", mode=mode, freq=freq, stereo=stereo, feedback=fb, mix=mix)


def gate (p, pattern="Trance 1", div="1/16", depth=1.0, smooth=0.2, swing=0.0, mix=1.0):
    return fx (p, "gate", pattern=pattern, div=div, depth=depth, smooth=smooth, swing=swing, mix=mix)


def fxfilter (p, type="LP 24", cutoff=2000.0, res=0.2, drive=0.0, aux=0.5, mix=1.0):
    return fx (p, "filter", type=type, cutoff=cutoff, res=res, drive=drive, aux=aux, mix=mix)


# ---- common performance routings -----------------------------------------------------------
def expr (p, cut="filt1_cutoff", vel=0.8, at=0.6, wheel=None):
    """Velocity and aftertouch open a filter (in octaves); optional mod wheel octaves."""
    if vel:
        p.m ("vel", cut, p.octs (cut, vel))
    if at:
        p.m ("at", cut, p.octs (cut, at))
    if wheel:
        p.m ("mw", cut, p.octs (cut, wheel))
    return p


def wheel (p, dest, amt, bi=False):
    """Mod wheel route; amt in normalised units (see p.octs / p.to for frequency targets)."""
    return p.m ("mw", dest, amt, bi)


def cents (c):
    """Mod amount on an osc 'fine' parameter (-100..100 cents)."""
    return round (c / 200.0, 4)


def semis (s):
    """Mod amount on an osc 'coarse' parameter (-48..48 semitones)."""
    return round (s / 96.0, 4)
