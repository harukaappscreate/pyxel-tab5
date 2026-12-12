# Pyxel API for MicroPython on M5Stack Tab5.
#
# Drawing and input go straight to the C module `_pyxel` (Pyxel's Rust core);
# this file adds keyword arguments, the images/tilemaps/sounds/musics/colors
# objects and the math helpers, so desktop Pyxel games run with few changes.
#
# Differences from desktop Pyxel:
# - pyxel.init() again in the same boot starts Pyxel afresh (the launcher and
#   each game call it in turn); all images/sounds/colors are reset.
# - pyxel.run() / pyxel.quit() end the game by raising SystemExit (the
#   launcher catches it). Holding HOME (on-screen pad) also ends the game.
# - No keyboard: the on-screen pad sends arrow keys, Z/X/SPACE/RETURN and
#   GAMEPAD1 buttons; touch is the mouse (MOUSE_BUTTON_LEFT).
# - Not available: Tilemap.load (tmx), screenshots/capture,
#   user-created Image()/Tilemap()/Sound() objects, fonts, Pyxel Cube.
import _pyxel
import math as _math
import os as _os

from pyxel_consts import *
from _pyxel import (
    cls, pset, pget, line, rect, rectb, circ, circb, elli, ellib, tri, trib,
    fill, text, camera, clip, pal, dither, blt, bltm, btn, btnp, btnr,
)

try:
    import random as _random
except ImportError:
    _random = None


# ---- system ---------------------------------------------------------------

def init(width, height, title=None, fps=None, quit_key=None, display_scale=None,
         capture_scale=None, capture_sec=None, headless=None):
    _pyxel.init(int(width), int(height), title, fps)


def run(update, draw):
    _pyxel.run(update, draw)
    raise SystemExit


def show():
    while True:
        flip()


def flip():
    if _pyxel.flip():
        raise SystemExit


def quit():
    _pyxel.quit()
    raise SystemExit


def reset():
    raise SystemExit


def title(s):
    pass


def icon(data, scale, colkey=None):
    pass


def fullscreen(full):
    pass


def screen_mode(scr):
    pass


def perf_monitor(enabled):
    pass


def integer_scale(enabled):
    pass


def mouse(visible):
    pass


def warp_mouse(x, y):
    pass


def screenshot(scale=None):
    pass


def screencast(scale=None):
    pass


def reset_screencast():
    pass


def btnv(key):
    return 1 if btn(key) else 0


_DYN = {
    "width": _pyxel.width,
    "height": _pyxel.height,
    "frame_count": _pyxel.frame_count,
    "mouse_x": _pyxel.mouse_x,
    "mouse_y": _pyxel.mouse_y,
}


def __getattr__(name):
    if name == "cube":
        import pyxel.cube
        return pyxel.cube
    f = _DYN.get(name)
    if f is not None:
        return f()
    if name in ("mouse_wheel", "input_keys"):
        return 0 if name == "mouse_wheel" else ""
    if name == "input_text":
        return ""
    if name == "dropped_files":
        return []
    raise AttributeError(name)


# ---- paths ----------------------------------------------------------------

def _abspath(path):
    if not path.startswith("/"):
        cwd = _os.getcwd()
        path = (cwd.rstrip("/") + "/" + path) if cwd else "/" + path
    out = []
    for part in path.split("/"):
        if part in ("", "."):
            continue
        if part == "..":
            if out:
                out.pop()
        else:
            out.append(part)
    return "/" + "/".join(out)


def _checked(filename):
    p = _abspath(filename)
    try:
        _os.stat(p)
    except OSError:
        raise OSError("file not found: " + p)
    return p


def load(filename, excl_images=False, excl_tilemaps=False, excl_sounds=False,
         excl_musics=False, exclude_images=None, exclude_tilemaps=None,
         exclude_sounds=None, exclude_musics=None):
    if exclude_images is not None:
        excl_images = exclude_images
    if exclude_tilemaps is not None:
        excl_tilemaps = exclude_tilemaps
    if exclude_sounds is not None:
        excl_sounds = exclude_sounds
    if exclude_musics is not None:
        excl_musics = exclude_musics
    _pyxel.load("/mp" + _checked(filename), excl_images, excl_tilemaps, excl_sounds, excl_musics)


def save(filename, **kw):
    raise NotImplementedError("pyxel.save is not available on Tab5")


# ---- images / tilemaps ------------------------------------------------------

class Image:
    """pyxel.images[i] (banks) or a standalone image: Image(w, h) / Image.from_image()."""

    def __init__(self, width, height=None, _idx=None):
        if _idx is None:
            import _pyxelcube
            if height is None:
                height = width
            _idx = _pyxelcube.image_new(int(width), int(height))
            self.width, self.height = _pyxelcube.image_size(_idx)
        else:
            self.width = IMAGE_SIZE
            self.height = IMAGE_SIZE
        self._idx = _idx

    def set(self, x, y, data):
        _pyxel.image_set(self._idx, int(x), int(y), list(data))

    def pset(self, x, y, col):
        _pyxel.image_pset(self._idx, x, y, col)

    def pget(self, x, y):
        return _pyxel.image_pget(self._idx, x, y)

    def cls(self, col):
        row = ["%x" % col * self.width]
        for y in range(self.height):
            self.set(0, y, row)

    def load(self, x, y, filename, incl_colors=False, include_colors=None):
        if include_colors is not None:
            incl_colors = include_colors
        _pyxel.image_load(self._idx, int(x), int(y), "/mp" + _checked(filename), incl_colors)

    @staticmethod
    def from_image(filename, incl_colors=None, include_colors=None):
        import _pyxelcube
        if include_colors is not None:
            incl_colors = include_colors
        idx = _pyxelcube.image_from_file("/mp" + _checked(filename), bool(incl_colors))
        img = Image(0, _idx=idx)
        img.width, img.height = _pyxelcube.image_size(idx)
        return img


class Tilemap:
    def __init__(self, width, height=None, img=None, _idx=None):
        if _idx is None:
            raise NotImplementedError("new Tilemap objects are not available on Tab5; use pyxel.tilemaps[i]")
        self._idx = _idx
        self.width = TILEMAP_SIZE
        self.height = TILEMAP_SIZE

    def pset(self, x, y, tile):
        _pyxel.tilemap_pset(self._idx, x, y, int(tile[0]), int(tile[1]))

    def pget(self, x, y):
        return _pyxel.tilemap_pget(self._idx, x, y)

    def set(self, x, y, data):
        for j, row in enumerate(data):
            row = row.replace(" ", "")
            for i in range(len(row) // 4):
                v = int(row[i * 4:i * 4 + 4], 16)
                self.pset(x + i, y + j, (v >> 8, v & 0xFF))


images = [Image(0, _idx=i) for i in range(NUM_IMAGES)]
tilemaps = [Tilemap(0, _idx=i) for i in range(NUM_TILEMAPS)]


def image(img):
    return images[img]


def tilemap(tm):
    return tilemaps[tm]


# ---- colors ---------------------------------------------------------------

class _Colors:
    def __len__(self):
        return _pyxel.num_colors()

    def __getitem__(self, i):
        n = _pyxel.num_colors()
        if i < 0:
            i += n
        if not 0 <= i < n:
            raise IndexError("color index out of range")
        return _pyxel.get_color(i)

    def __setitem__(self, i, rgb):
        n = _pyxel.num_colors()
        if i < 0:
            i += n
        if not 0 <= i < n:
            raise IndexError("color index out of range")
        _pyxel.set_color(i, rgb)

    def __iter__(self):
        return iter(self.to_list())

    def to_list(self):
        return [_pyxel.get_color(i) for i in range(_pyxel.num_colors())]

    def from_list(self, lst):
        for i, c in enumerate(lst[: _pyxel.num_colors()]):
            _pyxel.set_color(i, c)


colors = _Colors()


# ---- sound ----------------------------------------------------------------

class Sound:
    def __init__(self, _idx=None):
        if _idx is None:
            raise NotImplementedError("new Sound objects are not available on Tab5; use pyxel.sounds[i]")
        self._idx = _idx
        self._notes = ""
        self._tones = ""
        self._volumes = ""
        self._effects = ""
        self._speed = 30

    def set(self, notes, tones, volumes, effects, speed):
        self._notes, self._tones, self._volumes, self._effects, self._speed = notes, tones, volumes, effects, speed
        _pyxel.sound_set(self._idx, notes, tones, volumes, effects, int(speed))

    def set_notes(self, notes):
        self.set(notes, self._tones, self._volumes, self._effects, self._speed)

    def set_tones(self, tones):
        self.set(self._notes, tones, self._volumes, self._effects, self._speed)

    def set_volumes(self, volumes):
        self.set(self._notes, self._tones, volumes, self._effects, self._speed)

    def set_effects(self, effects):
        self.set(self._notes, self._tones, self._volumes, effects, self._speed)

    def mml(self, code=None):
        if code:
            _pyxel.sound_mml(self._idx, code)

    @property
    def speed(self):
        return self._speed

    @speed.setter
    def speed(self, v):
        self.set(self._notes, self._tones, self._volumes, self._effects, v)


class Music:
    def __init__(self, _idx=None):
        if _idx is None:
            raise NotImplementedError("new Music objects are not available on Tab5; use pyxel.musics[i]")
        self._idx = _idx

    def set(self, *seqs):
        _pyxel.music_set(self._idx, [[_snd_index(s) for s in seq] for seq in seqs])


sounds = [Sound(i) for i in range(NUM_SOUNDS)]
musics = [Music(i) for i in range(NUM_MUSICS)]


def sound(snd):
    return sounds[snd]


def music(msc):
    return musics[msc]


def _snd_index(s):
    return s if isinstance(s, int) else s._idx


def play(ch, snd, sec=None, loop=False, resume=False, tick=None):
    if isinstance(snd, str):
        _pyxel.play_mml(ch, snd, loop)
        return
    if isinstance(snd, (list, tuple)):
        seq = [_snd_index(s) for s in snd]
    else:
        seq = [_snd_index(snd)]
    _pyxel.play(ch, seq, loop, resume)


def playm(msc, sec=None, loop=False, tick=None):
    _pyxel.playm(msc, loop)


def stop(ch=None):
    _pyxel.stop(ch)


def play_pos(ch):
    return _pyxel.play_pos(ch)


# ---- math -----------------------------------------------------------------

def ceil(x):
    return _math.ceil(x)


def floor(x):
    return _math.floor(x)


def clamp(x, lower, upper):
    if lower > upper:
        lower, upper = upper, lower
    return lower if x < lower else upper if x > upper else x


def sgn(x):
    return 1 if x > 0 else -1 if x < 0 else 0


def sqrt(x):
    return _math.sqrt(x)


def sin(deg):
    return _math.sin(deg * 0.017453292519943295)


def cos(deg):
    return _math.cos(deg * 0.017453292519943295)


def atan2(y, x):
    return _math.atan2(y, x) * 57.29577951308232


def rseed(seed):
    if _random:
        _random.seed(seed)


def rndi(a, b):
    a, b = int(a), int(b)
    if a > b:
        a, b = b, a
    return _random.randint(a, b)


def rndf(a, b):
    if a > b:
        a, b = b, a
    return a + (b - a) * _random.random()


_perm = None


def nseed(seed):
    global _perm
    r = seed & 0xFFFFFFFF
    p = list(range(256))
    for i in range(255, 0, -1):
        r = (r * 1103515245 + 12345) & 0x7FFFFFFF
        j = r % (i + 1)
        p[i], p[j] = p[j], p[i]
    _perm = p + p


def _fade(t):
    return t * t * t * (t * (t * 6 - 15) + 10)


def _grad(h, x, y, z):
    h &= 15
    u = x if h < 8 else y
    v = y if h < 4 else (x if h in (12, 14) else z)
    return (u if h & 1 == 0 else -u) + (v if h & 2 == 0 else -v)


def noise(x, y=0.0, z=0.0):
    if _perm is None:
        nseed(0)
    p = _perm
    xi, yi, zi = int(_math.floor(x)) & 255, int(_math.floor(y)) & 255, int(_math.floor(z)) & 255
    x -= _math.floor(x)
    y -= _math.floor(y)
    z -= _math.floor(z)
    u, v, w = _fade(x), _fade(y), _fade(z)
    a = p[xi] + yi
    aa, ab = p[a] + zi, p[a + 1] + zi
    b = p[xi + 1] + yi
    ba, bb = p[b] + zi, p[b + 1] + zi

    def lerp(t, a, b):
        return a + t * (b - a)

    return lerp(w,
                lerp(v, lerp(u, _grad(p[aa], x, y, z), _grad(p[ba], x - 1, y, z)),
                     lerp(u, _grad(p[ab], x, y - 1, z), _grad(p[bb], x - 1, y - 1, z))),
                lerp(v, lerp(u, _grad(p[aa + 1], x, y, z - 1), _grad(p[ba + 1], x - 1, y, z - 1)),
                     lerp(u, _grad(p[ab + 1], x, y - 1, z - 1), _grad(p[bb + 1], x - 1, y - 1, z - 1))))
