# Host test of the Tab5 launcher in the MicroPython unix port.
#   PYXEL_FAKEROOT=<root> SHOTS=... TAPS=... micropython host_run.py <root>
#   GAME=/sd/x/main.py runs that game file directly (no launcher).
# <root> stands for the Tab5's filesystem: <root>/lib = the frozen modules,
# <root>/sd = the microSD card. machine.reset() ends the process ("one boot").
import sys
import vfs

root = sys.argv[1]


class machine:
    def reset():
        print("HOST: machine.reset()")
        raise SystemExit

    class SDCard:
        def __init__(self, *a, **k):
            raise OSError(19)


sys.modules["machine"] = machine
vfs.umount("/")
vfs.mount(vfs.VfsPosix(root), "/")
sys.path[:] = ["/lib", ""]
import os

game = os.getenv("GAME")  # run one game file directly (path in <root>)
if game:
    d = game.rsplit("/", 1)[0] or "/"
    os.chdir(d)
    sys.path.insert(0, d)
    exec(open(game).read(), {"__name__": "__main__"})
else:
    import launcher

    launcher.boot()
