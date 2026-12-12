# Tab5-only extras for Pyxel games (not part of desktop Pyxel).
#   import tab5; tab5.vpad(False); tab5.volume(60)
import _pyxel


def vpad(on=True):
    """On-screen gamepad in the side borders (on by default when there is room)."""
    _pyxel.vpad(1 if on else 0)


def volume(percent=None):
    """Speaker volume 0-100 (saved). Returns the current value."""
    return _pyxel.volume() if percent is None else _pyxel.volume(int(percent))


def info():
    """(boot info, power info, present mode 'H' PPA / 'C' CPU)"""
    return _pyxel.board_info()
