# Built-in demo (frozen), listed by the launcher as "(built-in) Bounce demo".
import pyxel


class App:
    def __init__(self):
        pyxel.init(160, 120, title="Bounce", fps=30)
        pyxel.sounds[0].set("c3e3g3c4", "p", "6", "f", 7)
        self.balls = [[40 + i * 20, 30 + i * 7, 1.5 + i * 0.3, 1.1 + i * 0.2, 8 + i] for i in range(6)]
        self.score = 0
        pyxel.run(self.update, self.draw)

    def update(self):
        for b in self.balls:
            b[0] += b[2]
            b[1] += b[3]
            if b[0] < 4 or b[0] > 155:
                b[2] = -b[2]
            if b[1] < 12 or b[1] > 115:
                b[3] = -b[3]
        if pyxel.btnp(pyxel.MOUSE_BUTTON_LEFT) or pyxel.btnp(pyxel.KEY_Z):
            mx, my = pyxel.mouse_x, pyxel.mouse_y
            for b in self.balls:
                if (b[0] - mx) ** 2 + (b[1] - my) ** 2 < 100:
                    b[2], b[3] = -b[2] * 1.1, -b[3] * 1.1
                    self.score += 1
                    pyxel.play(0, 0)
        if pyxel.btn(pyxel.KEY_LEFT):
            for b in self.balls:
                b[2] -= 0.1

    def draw(self):
        pyxel.cls(1)
        pyxel.rect(0, 0, 160, 9, 5)
        pyxel.text(3, 2, "BOUNCE  tap a ball  SCORE %d" % self.score, 7)
        for b in self.balls:
            pyxel.circ(b[0], b[1], 4, b[4])
            pyxel.circb(b[0], b[1], 4, 7)
        pyxel.text(3, 112, "hold HOME to exit  F%d" % pyxel.frame_count, 13)


def main():
    App()
