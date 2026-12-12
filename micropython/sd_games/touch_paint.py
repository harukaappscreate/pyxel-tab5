# TOUCH PAINT - draw with your finger (single-file Pyxel program).
import pyxel


class Paint:
    def __init__(self):
        pyxel.init(192, 108, title="Touch Paint")
        self.col = 8
        self.last = None
        pyxel.cls(7)
        self.palette()
        pyxel.run(self.update, self.draw)

    def palette(self):
        for c in range(16):
            pyxel.rect(c * 12, 98, 12, 10, c)
        pyxel.rectb(self.col * 12, 98, 12, 10, 0 if self.col != 0 else 7)
        pyxel.rect(0, 0, 192, 7, 5)
        pyxel.text(2, 1, "TOUCH PAINT  tap a color / CLR", 7)
        pyxel.rect(170, 0, 22, 7, 8)
        pyxel.text(174, 1, "CLR", 7)

    def update(self):
        x, y = pyxel.mouse_x, pyxel.mouse_y
        if pyxel.btn(pyxel.MOUSE_BUTTON_LEFT):
            if y >= 98:
                self.col = min(15, x // 12)
                self.last = None
            elif y < 7 and x >= 170:
                pyxel.rect(0, 7, 192, 91, 7)
                self.last = None
            elif y >= 8:
                if self.last:
                    pyxel.line(self.last[0], self.last[1], x, y, self.col)
                pyxel.circ(x, min(y, 96), 1, self.col)
                self.last = (x, min(y, 96))
        else:
            self.last = None

    def draw(self):
        # The canvas is the screen itself: no cls(), only the UI is redrawn.
        self.palette()


Paint()
