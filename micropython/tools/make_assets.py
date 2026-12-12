"""Make sd_games/star_catcher/assets.pyxres with desktop Pyxel (pip install pyxel).

    SDL_VIDEODRIVER=dummy SDL_AUDIODRIVER=dummy python tools/make_assets.py
"""
import os
import pyxel

OUT = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "sd_games", "star_catcher", "assets.pyxres")

pyxel.init(160, 120, headless=True)
img = pyxel.images[0]
# (0,0) basket 16x8, (16,0) star 8x8, (24,0) rock 8x8, (32,0) heart 8x8
img.set(0, 0, [
    "0000000000000000",
    "9900000000000099",
    "9a9999999999a9a9",
    "09a9a9a9a9a9a990",
    "099a9a9a9a9a9a90",
    "0099999999999900",
    "0004444444444000",
    "0000000000000000",
])
img.set(16, 0, ["000a0000", "000a0000", "00aaa000", "aaa7aaa0", "0aaaaa00", "00a0a000", "0a000a00", "00000000"])
img.set(24, 0, ["00000000", "00dd5000", "0d6dd550", "0dd5d550", "05dd5d50", "005d5500", "00055000", "00000000"])
img.set(32, 0, ["00000000", "08800880", "88e88888", "88888888", "08888880", "00888800", "00088000", "00000000"])
# tiles at (0,16): 8x8 each: sky, star-dot sky, cloud L, cloud R, grass, dirt
img.set(0, 16, ["11111111"] * 8)
img.set(8, 16, ["11111111", "11111111", "11161111", "11111111", "11111111", "11111111", "11111111", "11111111"])
img.set(16, 16, ["11111111", "11111111", "11177777", "11777777", "17777777", "77777777", "11111111", "11111111"])
img.set(24, 16, ["11111111", "11111111", "77771111", "77777111", "77777711", "77777771", "11111111", "11111111"])
img.set(32, 16, ["33333333", "3b333b33", "33333333", "34334333", "44444444", "44444444", "44444444", "44444444"])
img.set(40, 16, ["44444444", "44454444", "44444444", "44444444", "44444544", "44444444", "45444444", "44444444"])

tm = pyxel.tilemaps[0]
tm.imgsrc = 0
for ty in range(15):
    for tx in range(20):
        tile = (0, 2)
        if (tx * 7 + ty * 13) % 11 == 0:
            tile = (1, 2)
        if ty >= 14:
            tile = (5, 2)
        elif ty == 13:
            tile = (4, 2)
        tm.pset(tx, ty, tile)
for cx, cy in ((2, 2), (9, 4), (15, 1), (12, 7)):
    tm.pset(cx, cy, (2, 2))
    tm.pset(cx + 1, cy, (3, 2))

pyxel.sounds[0].set("c3g3c4", "p", "7", "n", 5)          # catch
pyxel.sounds[1].set("f2c2", "n", "76", "f", 10)           # hit
pyxel.sounds[2].set("e2e2g2a2 g2e2d2c2 e2e2g2a2 b2a2g2r", "t", "5", "n", 20)   # melody
pyxel.sounds[3].set("c1rg0r c1rg0r a0re0r g0rd1r", "s", "3", "n", 20)          # bass
pyxel.musics[0].set([2], [3])
pyxel.save(OUT)
print("wrote", os.path.abspath(OUT))
