# hosttest

Runs the firmware's own code on a PC: pyxel-core (platform_esp) + pyxel_port.c +
main.c, with host_board.c standing in for the Tab5 hardware (RAM framebuffer,
scripted touch at panel (500,900)). Writes the 720x1280 panel framebuffer after
90 frames to a PPM.

    cd ../rust && CARGO_TARGET_DIR=../hosttest/target cargo build --release --target x86_64-unknown-linux-gnu
    cd ../hosttest
    gcc -O2 -DCONFIG_PYXEL_TAB5_LANDSCAPE=1 -Ishim -I../firmware/components/tab5_pyxel_port/include \
      host_main.c host_board.c ../firmware/components/tab5_pyxel_port/pyxel_port.c ../firmware/main/main.c \
      target/x86_64-unknown-linux-gnu/release/libpyxel_tab5.a -lm -lpthread -ldl -o run && OUT=out.ppm ./run

CUBE DASH (scripted taps, screenshots):

    gcc ... -DCONFIG_PYXEL_TAB5_ROTATE_180=1 -DCONFIG_PYXEL_TAB5_APP_CUBE_DASH=1 -I../firmware/main \
      host_main.c host_board.c ../firmware/components/tab5_pyxel_port/pyxel_port.c \
      ../firmware/main/main.c ../firmware/main/demo.c ../firmware/main/cube_dash.c ... -o cd
    SHOTS=30,100,175 TAPS=40:128:100,120:40:80 OUT=shot ./cd   # writes shot_30.ppm ...

TAPS are frame:x:y in game-screen pixels; SCALE (default 5) is the screen scale.

## MicroPython + ランチャー（hosttest/mp）

    # 1) PC 用の Rust コア
    cd ../rust && CARGO_TARGET_DIR=$S/htarget cargo build --release --target x86_64-unknown-linux-gnu
    # 2) MicroPython unix 版に _pyxel を組み込む
    cd ../../micropython/ports/unix && make MICROPY_PY_SSL=0 MICROPY_SSL_MBEDTLS=0 MICROPY_PY_BTREE=0 \
      CWARN="-Wall -Wno-unused-parameter -Wno-unused-function" \
      USER_C_MODULES=<pyxel-tab5>/hosttest/mp PYXEL_HOST_LIB=$S/htarget/x86_64-unknown-linux-gnu/release/libpyxel_tab5.a \
      BUILD=$S/mpunix PROG=micropython
    # 3) <root> を Tab5 のファイルシステムに見立てて起動
    cd <pyxel-tab5>/hosttest/mp
    SHOTS=33 TAPS=30:60:20 OUT=$S/a ./run_host.sh $S/mpunix/micropython $S/root   # 一覧で star_catcher をタップ
    SHOTS=33,120,240 TAPS=30:60:20 PAD=150-200:1200:44 OUT=$S/c ./run_host.sh $S/mpunix/micropython $S/root  # 起動→HOME→戻る

ランチャー→ゲーム→HOME→ランチャーを 1 回の起動の中で続けて試せます（TAPS と PAD を並べる）。
`PAD=50-120:1200:44` で HOME を長押しした扱いになります。

ゲームを 1 本だけ直接動かす（ランチャーなし）: `GAME=/sd/cube_dodge/main.py TAPS=99999:0:0 SHOTS=60 OUT=$S/x ./run_host.sh ...`
