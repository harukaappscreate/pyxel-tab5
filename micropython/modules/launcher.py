# microSD game launcher for Pyxel on M5Stack Tab5.
#
# Boot (frozen main.py -> launcher.boot()):
#   1. Mount the microSD card at /sd (FAT32 formatted on a PC).
#   2. Show the game list. Tapping a game ends the launcher's pyxel.run() and
#      runs the game in the same boot (its pyxel.init() starts Pyxel again;
#      the display, touch and speaker stay initialized).
#   3. When the game ends (pyxel.quit, HOME held, or an error) the launcher
#      comes back, with the error shown if there was one.
#   /running.txt is written while a game runs: if it is still there at the
#   next boot, the board restarted during the game and the launcher says so.
#
# Games on the card:
#   /sd/<name>/main.py         (folder with its .pyxres etc.; cwd = the folder)
#   /sd/games/<name>/main.py
#   /sd/<name>.py              (a single-file game)
import gc
import os
import sys

import machine

import _pyxel

LAUNCH_FILE = "/launch.txt"  # used by the first version; removed at boot
RUNNING_FILE = "/running.txt"
ERROR_FILE = "/lasterr.txt"
BUILTIN = "builtin:"


def _exists(path):
    try:
        os.stat(path)
        return True
    except OSError:
        return False


def _isdir(path):
    try:
        return os.stat(path)[0] & 0x4000 != 0
    except OSError:
        return False


def _remove(path):
    try:
        os.remove(path)
    except OSError:
        pass


def mount_sd():
    if _isdir("/sd") and _sd_mounted():
        return True
    try:
        import vfs

        sd = machine.SDCard(slot=0, width=4)
        vfs.mount(sd, "/sd")
        return True
    except Exception as e:
        print("microSD:", e)
        return False


def _sd_mounted():
    try:
        os.listdir("/sd")
        return True
    except OSError:
        return False


def find_games():
    games = []
    if _sd_mounted():
        for base in ("/sd", "/sd/games"):
            try:
                names = sorted(os.listdir(base))
            except OSError:
                continue
            for n in names:
                if n.startswith(".") or n == "System Volume Information":
                    continue
                p = base + "/" + n
                if _isdir(p):
                    if _exists(p + "/main.py"):
                        games.append((n, p + "/main.py"))
                elif n.endswith(".py") and base == "/sd" and n not in ("boot.py", "main.py"):
                    games.append((n[:-3], p))
    games.append(("(built-in) Bounce demo", BUILTIN + "demo_bounce"))
    return games


# ---- running a game -------------------------------------------------------------

def _save_error(path, exc):
    try:
        with open(ERROR_FILE, "w") as f:
            f.write(path + "\n")
            sys.print_exception(exc, f)
    except OSError:
        pass


def _write(path, text):
    try:
        with open(path, "w") as f:
            f.write(text)
    except OSError:
        pass


def run_game(path):
    """Run a game in this boot; returns when it ends (error saved to ERROR_FILE)."""
    print("launcher: running", path)
    _write(RUNNING_FILE, path)
    mods = set(sys.modules)
    old_path = list(sys.path)
    try:
        if path.startswith(BUILTIN):
            mod = __import__(path[len(BUILTIN):])
            mod.main()
        else:
            d = path.rsplit("/", 1)[0] or "/"
            os.chdir(d)
            sys.path.insert(0, d)
            with open(path) as f:
                src = f.read()
            code = compile(src, path, "exec")
            del src
            gc.collect()
            exec(code, {"__name__": "__main__", "__file__": path})
    except SystemExit:
        pass
    except KeyboardInterrupt:
        # Ctrl-C from the USB REPL: stop here and stay in the REPL.
        _remove(RUNNING_FILE)
        print("launcher: interrupted")
        raise
    except BaseException as e:
        sys.print_exception(e)
        _save_error(path, e)
    _remove(RUNNING_FILE)
    # Forget the game's modules (and pyxel's per-game objects) and memory.
    for name in list(sys.modules):
        if name not in mods or name == "pyxel" or name.startswith("pyxel."):
            del sys.modules[name]
    sys.path[:] = old_path
    try:
        os.chdir("/")
    except OSError:
        pass
    gc.collect()
    print("launcher: game ended, back to the launcher")


# ---- UI ---------------------------------------------------------------------------

W, H = 256, 144
ROW_H = 13
LIST_Y = 16
ROWS = 8


def _read_error():
    try:
        with open(ERROR_FILE) as f:
            lines = f.read().split("\n")
    except OSError:
        return None
    _remove(ERROR_FILE)
    lines = [l.strip() for l in lines if l.strip()]
    if not lines:
        return None
    # keep the game path and the last two lines (location + message)
    return [lines[0]] + lines[-2:]


def _clip(s, n):
    return s if len(s) <= n else s[: n - 1] + "~"


class Launcher:
    def __init__(self, crashed=None):
        import pyxel

        self.px = pyxel
        pyxel.init(W, H, title="Tab5 Launcher", fps=30)
        self.sd_ok = mount_sd()
        self.games = find_games()
        self.sel = 0
        self.top = 0
        self.error = _read_error()
        if crashed:
            prev = _pyxel.prev_boot()
            self.error = [crashed, "Tab5 restarted while this game ran", prev[0] + " " + prev[1]]
            print("launcher: previous boot:", prev)
        self.flash = 0
        self.launch = None
        self.msg = ""

    def reload(self):
        self.sd_ok = mount_sd()
        self.games = find_games()
        self.sel = min(self.sel, len(self.games) - 1)
        self.top = 0
        self.msg = "reloaded"

    def start(self, i):
        self.sel = i
        self.launch = self.games[i][1]
        self.flash = 6

    def update(self):
        px = self.px
        if self.launch:
            self.flash -= 1
            if self.flash <= 0:
                _pyxel.quit()  # ends pyxel.run(); boot() then runs the game
            return
        n = len(self.games)
        if px.btnp(px.KEY_DOWN, 10, 3):
            self.sel = (self.sel + 1) % n
        if px.btnp(px.KEY_UP, 10, 3):
            self.sel = (self.sel - 1) % n
        if px.btnp(px.KEY_RIGHT):
            self.sel = min(n - 1, self.sel + ROWS)
        if px.btnp(px.KEY_LEFT):
            self.sel = max(0, self.sel - ROWS)
        if px.btnp(px.KEY_RETURN) or px.btnp(px.KEY_Z):
            self.start(self.sel)
        if px.btnp(px.MOUSE_BUTTON_LEFT):
            self.tap(px.mouse_x, px.mouse_y)
        if self.sel < self.top:
            self.top = self.sel
        if self.sel >= self.top + ROWS:
            self.top = self.sel - ROWS + 1

    def tap(self, x, y):
        n = len(self.games)
        if y >= H - 14:
            if x < 40:
                self.top = max(0, self.top - ROWS)
                self.sel = self.top
            elif x < 80:
                if self.top + ROWS < n:
                    self.top += ROWS
                    self.sel = self.top
            elif x >= W - 52:
                self.reload()
            return
        if self.error and y >= LIST_Y and y < LIST_Y + 22 and x >= W - 20:
            self.error = None
            return
        y0 = LIST_Y + (24 if self.error else 0)
        if y >= y0:
            i = self.top + (y - y0) // ROW_H
            if self.top <= i < min(n, self.top + self._rows()):
                self.start(i)

    def _rows(self):
        return ROWS - (2 if self.error else 0)

    def draw(self):
        px = self.px
        px.cls(1)
        px.rect(0, 0, W, 12, 5)
        px.text(4, 3, "PYXEL TAB5 LAUNCHER", 7)
        sd = "SD: %d game(s)" % (len(self.games) - 1) if self.sd_ok else "SD: not found"
        px.text(W - 4 - len(sd) * 4, 3, sd, 10 if self.sd_ok else 8)
        y0 = LIST_Y
        if self.error:
            px.rect(2, y0, W - 4, 22, 2)
            px.rectb(2, y0, W - 4, 22, 8)
            for k, line in enumerate(self.error[:3]):
                px.text(5, y0 + 2 + k * 7, _clip(line, 58), 7 if k == 2 else 15)
            px.text(W - 12, y0 + 2, "X", 8)
            y0 += 24
        rows = self._rows()
        if self.sel >= self.top + rows:
            self.top = self.sel - rows + 1
        for k in range(rows):
            i = self.top + k
            if i >= len(self.games):
                break
            name, path = self.games[i]
            y = y0 + k * ROW_H
            hi = i == self.sel
            if hi:
                col = 10 if (self.launch and self.flash % 2) else 12
                px.rect(2, y, W - 4, ROW_H - 1, col)
            px.text(8, y + 3, _clip(name, 30), 0 if hi else 7)
            p = path[len(BUILTIN):] if path.startswith(BUILTIN) else path
            px.text(W - 6 - min(len(p), 24) * 4, y + 3, _clip(p, 24), 1 if hi else 13)
        if not self.sd_ok:
            px.text(8, y0 + ROW_H * 2 + 4, "Insert a microSD card and tap RELOAD.", 15)
            px.text(8, y0 + ROW_H * 2 + 12, "Put games in /<name>/main.py", 13)
        # bottom bar
        by = H - 13
        px.rect(0, by, W, 13, 5)
        px.rectb(2, by + 2, 34, 9, 6)
        px.text(10, by + 4, "PREV", 7)
        px.rectb(42, by + 2, 34, 9, 6)
        px.text(50, by + 4, "NEXT", 7)
        page = "%d/%d" % (self.top // ROWS + 1, (len(self.games) - 1) // ROWS + 1)
        px.text(84, by + 4, page, 13)
        px.text(110, by + 4, "tap a game to start", 13)
        px.rectb(W - 50, by + 2, 48, 9, 10)
        px.text(W - 42, by + 4, "RELOAD", 10)
        if self.launch:
            px.rect(60, 60, 136, 20, 0)
            px.rectb(60, 60, 136, 20, 7)
            px.text(100, 68, "LOADING...", 7)


def launcher_main(crashed=None):
    """Show the list; returns the chosen game's path (None if left with HOME)."""
    app = Launcher(crashed)
    _pyxel.run(app.update, app.draw)
    return app.launch


def boot():
    mount_sd()
    _remove(LAUNCH_FILE)
    crashed = None
    try:
        with open(RUNNING_FILE) as f:
            crashed = f.read().strip() or "?"
    except OSError:
        pass
    _remove(RUNNING_FILE)
    while True:
        path = launcher_main(crashed)
        crashed = None
        if path:
            run_game(path)
