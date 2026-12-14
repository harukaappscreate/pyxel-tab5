# Pyxel on M5Stack Tab5（ESP32-P4）試作

> **注記（日本語）**: これは非公式の改造版 Pyxel です。本家の Pyxel とは別物で、
> Pyxel の作者・プロジェクト、M5Stack とは関係がなく、公式に認められたものでもありません。
> 本家の Pyxel は https://github.com/kitao/pyxel （Takashi Kitao 氏、MIT ライセンス）です。
> 本家への問い合わせ・不具合報告に、この改造版のことを持ち込まないでください。
>
> **Note (English)**: This is an unofficial, modified version of Pyxel. It is a separate
> project from the official Pyxel and is not affiliated with or endorsed by the Pyxel
> project, its author, or M5Stack. The official Pyxel is https://github.com/kitao/pyxel
> (by Takashi Kitao, MIT License). Please do not report issues with this modified
> version to the official Pyxel project.

Pyxel の本物の Rust コア（`kitao/pyxel` の `crates/pyxel-core`, 3.0.6 / `66c3a9f`）を
ESP32-P4 向けにビルドし、画面・タッチ・音の部分だけを Tab5 用に差し替えたファームです。

![PC上での動作確認（横向き）](docs/hosttest_landscape.png)

## できていること / まだのこと

| 項目 | 状態 |
|---|---|
| Pyxel コア全体（描画・フォント・音の合成・MML・3D 等）を `riscv32imafc-esp-espidf` でビルド | ✅ |
| ESP-IDF アプリとしてリンク、1ファイルの書き込みイメージ | ✅ `dist/pyxel_tab5_full.bin` |
| 画面（720x1280 MIPI-DSI、3種類のパネルを自動判別） | ✅ 実装（**実機で確認済み**） |
| タッチ → Pyxel のマウス（左ボタン＋座標） | ✅ 実装（**実機で確認済み**） |
| 同じコードを PC 上で動かして描画・座標変換を確認 | ✅ `hosttest/` |
| 音（Pyxel の音 → ES8388 → スピーカー、22050 Hz） | ✅ 実装（**実機で確認済み**。PC で波形と音程を確認） |
| MicroPython から `import pyxel` | ✅ `micropython/`（PC 上の MicroPython で確認、**実機で確認済み**） |
| microSD のゲームを一覧から選んで起動するランチャー | ✅ `dist/pyxel_tab5_micropython_full.bin`（実機で確認済み） |
| MicroPython のゲームから 3D（`pyxel.cube`） | ✅ 同上（PC 上でデスクトップ版と画素一致を確認、**実機で確認済み**） |
| GLB の模型と部品アニメ（`Mesh.from_glb` / `Node.from_mesh` / `play_motion`） | ✅ 同上（PC 上でデスクトップ版と画素一致を確認、**実機で確認済み**） |

## 構成

```
engine/            pyxel-core の写し（git で本家との差分を管理）
  pyxel-core/src/platform/esp.rs   ← 追加した Tab5 用プラットフォーム
rust/              C から呼ぶ窓口（staticlib: libpyxel_tab5.a）
firmware/          ESP-IDF プロジェクト
  components/tab5_pyxel_port/      Tab5 の初期化と pyxel_port_* の実装（C）
  components/pyxel_rs/             cargo build して静的リンク
  components/esp_lcd_*             パネル・タッチのドライバ（Espressif / M5Stack 公式、Apache-2.0）
  components/esp_codec_dev/        ES8388 のドライバ（Espressif esp-adf、Apache-2.0）
  main/main.c                      デモ（pyxel_c_run で update/draw、MML の曲とタップ音）
hosttest/          PC で同じコードを動かす確認用
dist/              書き込み用 .bin
micropython/       MicroPython + Pyxel + microSD ランチャー（ESP-IDF の外部プロジェクト）
tools/mac/         Mac でのビルドと書き込み（setup / build / flash）
pyxel-core-tab5.patch        本家 pyxel-core への差分（382 行追加・7 行変更）
rust-std-espidf-stat.patch   Rust nightly の std を直した 5 か所
```

### 層の分け方

```
 MicroPython / C のゲーム
        │ pyxel_c_init, pyxel_c_cls, pyxel_c_run ...      (rust/src/lib.rs)
        ▼
 pyxel-core（本物の Rust コア、ほぼ無改造）
        │ platform::facade  ── SDL2 の代わりに platform/esp.rs
        ▼
 pyxel_port_present / read_touch / ticks / audio_*       (C: pyxel_port.c)
        ▼
 Tab5: MIPI-DSI パネル（RGB565 フレームバッファ）、GT911 / ST7123 タッチ
```

本家コアへの変更は、`platform_esp` という Cargo feature で囲った最小限だけです。

- `platform/facade.rs`: `Platform` を `PlatformEsp` に差し替え（SIGINT は ESP-IDF に無いので外す）
- `pyxel.rs`: OpenGL の `Graphics` を作らない
- `graphics.rs`: `render_screen()` で OpenGL の代わりに、インデックス画面＋パレットを C に渡す

## ビルド（この環境で確認した手順）

- ESP-IDF **v5.5.2**（`./install.sh esp32p4`。`dl.espressif.com` に届かない環境では
  `python tools/idf_tools.py install-python-env --no-constraints` で代用）
- Rust nightly-2026-11-19 ＋ `rust-src`、ターゲット `riscv32imafc-esp-espidf`、`-Zbuild-std`、
  `--cfg espidf_time64`
- この nightly の std は ESP-IDF 向けに 5 か所コンパイルが通らない（libc 0.2.191 の `stat` 定義と食い違い）ため、
  ツールチェーンを複製して `rust-std-espidf-stat.patch` を当て、`esp-nightly` として登録して使用
- `zip` クレートは 9.1.0 に固定（9.5 以降の展開コードが ESP-IDF の libc に無い定数を使う）

```sh
./build.sh      # idf.py build → dist/pyxel_tab5_full.bin
```

## 書き込み（Mac）

> **注意（無保証・自己責任）**：書き込むと、Tab5 のフラッシュの中身（工場出荷のデモなど）は先頭から書き換わり、元のファームは消えます。途中で USB が抜けるなどして失敗すると、起動しなくなることがあります。そのときはダウンロードモードにして書き込み直すか、M5Burner などで M5Stack の公式ファームを書き戻してください。非公式のファームで、M5Stack や Pyxel の公式のものではありません。

```sh
pip3 install esptool              # または brew install esptool（v5 系）
ls /dev/cu.usbmodem*              # Tab5 を USB-C でつないだポートを確認
esptool --chip esp32p4 --port /dev/cu.usbmodemXXXX --baud 460800 \
  write-flash 0x0 pyxel_tab5_full.bin
```

- esptool v4 系なら `esptool.py ... write_flash 0x0 pyxel_tab5_full.bin`
- つながらないときは Tab5 をダウンロードモードにしてから再実行（M5Stack の手順）
- ログを見る: `python3 -m serial.tools.miniterm /dev/cu.usbmodemXXXX 115200`
  （起動時に `panel: ILI9881C+GT911` / `ST7123` / `ST7121` のどれかが出ます）
- 工場出荷のデモに戻すときは M5Burner などで公式ファームを書き戻してください

## microSD ランチャー（MicroPython 版ファーム）

`dist/pyxel_tab5_micropython_full.bin` は MicroPython（v1.30.0 プレビュー版）に Pyxel を組み込んだファームです。
起動するとランチャーが出て、microSD の Python ゲームを一覧から選んで起動できます。

![ランチャー（PC 上の確認）](docs/launcher_hosttest.png)

### microSD の置き方（FAT32 でフォーマット）

```
/star_catcher/main.py        フォルダ + main.py（.pyxres などは同じフォルダに）
/star_catcher/assets.pyxres
/games/<名前>/main.py        games フォルダの下も探します
/touch_paint.py              1 ファイルのゲームは直下に .py で置いてもよい
/cube_dodge/main.py          pyxel.cube を使った 3D のサンプル
/glb_gallery/main.py         GLB の模型と部品アニメのサンプル（models/ に .glb が 4 つ。
                             hakobench の例から作った模型、MIT）
```

サンプル: `micropython/sd_games/` の中身をそのまま microSD の直下へコピー
（`dist/tab5_sd_games.zip` も同じもの）。

### 使い方

- ゲーム名をタップすると起動します（上下キー＋A でも可）。PREV / NEXT でページ送り、RELOAD で再読み込み。
- ゲーム中に戻る: 画面の左右に余白があるときは右上の HOME を 1 秒長押し、
  余白がないときは画面の左上の角を 2 秒長押し。
- ゲームがエラーで止まると自動でランチャーに戻り、上に赤い枠でエラーの場所と内容を表示します
  （右上の X で閉じる）。全文は USB のシリアル（REPL）にも出ます。
- 余白があるときは左右に仮想パッドが出ます。十字 = 矢印キー＋GAMEPAD1 の十字、
  黄 = Z / SPACE / RETURN / GAMEPAD1_BUTTON_A、赤 = X / GAMEPAD1_BUTTON_B。タッチはマウス左ボタン。
- USB の REPL（115200）で Ctrl-C を押すとランチャーを止めて MicroPython のプロンプトに入れます。

### しくみ

- ゲームは再起動せずに同じ起動の中で動かします。ランチャーの `pyxel.run()` を終えてゲームを実行し、
  ゲームの `pyxel.init()` で Pyxel の中身（画面・画像・音など）を作り直します。画面・タッチ・スピーカーの
  初期化は電源を入れたときの 1 回だけです。
  （最初の版は「選んだゲームを記録して `machine.reset()`」でしたが、これはソフトウェアリセットなので、
  ゲーム側の `pyxel.init()` でボード初期化が「パネルが黒いままになる起動」と判断し、RTC ウォッチドッグで
  チップ全体をリセットし直していました（下の「画面の見方」参照）。その時点で記録は消えていたため、
  ゲームが始まらずにランチャーへ戻っていました）
- ゲームの実行中は `/running.txt` を置いておき、ゲーム中に Tab5 が再起動した場合は次のランチャーで
  「Tab5 restarted while this game ran」と前回の起動の情報（リセットの原因 RST:… と段階 STG:…）を表示します。
- ゲームは `__name__ == "__main__"`、カレントディレクトリ = ゲームのフォルダで実行するので、
  `pyxel.load("assets.pyxres")` のような相対パスがそのまま使えます。
- `.pyxres` / 画像の読み込み: microSD は MicroPython のファイルシステムで開くので、Rust 側の
  `std::fs` からは ESP-IDF の VFS「/mp」を通して MicroPython のファイルを読みます
  （`usermod/pyxel/vfs_bridge.c`）。
- 描画・入力の関数（`cls`, `blt`, `btn` など）は C の `_pyxel` を直接呼び、キーワード引数や
  `images` / `sounds` / `colors` などは凍結した `modules/pyxel/__init__.py` が受け持ちます。

### 使える API / 使えない API

| | |
|---|---|
| 使える | pyxel.cube（下の「3D」参照）, Image(w, h), Image.from_image, init, run, flip, show, quit, cls, pset, pget, line, rect, rectb, circ, circb, elli, ellib, tri, trib, fill, text, blt, bltm, camera, clip, pal, dither, btn, btnp(hold, repeat), btnr, btnv, mouse_x/y, frame_count, width/height, load（.pyxres）, images[i].set/pset/pget/load（png/gif/jpeg/bmp）, tilemaps[i].pset/pget/set, sounds[i].set/set_notes…/mml, musics[i].set, play（番号・リスト・MML 文字列）, playm, stop, play_pos, colors, rndi, rndf, rseed, noise, nseed, sin, cos, atan2, sqrt, ceil, floor, sgn, clamp, 定数（KEY_*, GAMEPAD*, MOUSE_*, COLOR_* など） |
| 何もしない | title, icon, fullscreen, mouse, screenshot, screencast, perf_monitor など |
| 使えない | 新しい Tilemap() / Sound() の作成, Tilemap.load（tmx）, Image.blt などの Image への描画, save, フォント |
| Tab5 だけ | `import tab5`: `tab5.vpad(False)`（仮想パッドを消す）, `tab5.volume(60)`, `tab5.info()` |

Python で書いたゲームの処理は PC より遅くなります（描画は C/Rust なので速い）。
1 フレームの Python 処理が多いゲームは 30fps を下回ることがあります。

### 3D（pyxel.cube）

デスクトップ版 Pyxel 3.0.6 の `pyxel.cube` と同じ書き方で使えます
（`from pyxel.cube import Camera, Mat4, Mesh, Motion, Node, Primitive, Quat, Shading, Vec3`）。

- 使える: Vec3 / Quat / Mat4（全メソッド）, Camera（fov, near, far, ortho_size, clear_color）,
  Shading（direction, [col, level], build）, Primitive（コンストラクタ, plane/box/sphere/capsule,
  positions などの書き換え, compute_normals）, Node（親子・name・tags・active・visible・opacity・
  camera/shading の継承, find_by_name/tags, destroy と on_destroy, update, draw(x, y, w, h, target)）,
  描画（pset, line, tri, trib, rect, rectb, circ, circb, elli, ellib, box, boxb, sphere, sphereb,
  plane, sprite, prim, text）と状態（dither, depth_test, depth_write, depth_offset, decal, shaded）。
- GLB: Mesh.from_glb（colkey, fps）, Mesh（primitives, transforms, parents, names, col_img, colkey,
  motions, descendants。手で Mesh(...) を作ることもできます）, Node.from_mesh, Motion（name, length）,
  Node.apply_motion / play_motion（loop, speed, start_frame）/ stop_motion。
- 使えない（NotImplementedError）: Collider（物理）と on_collide, raycast / overlap_*, text の font。
  `outline` は受け付けますが描きません。
- しくみ: Node の木・カメラは Python（`modules/pyxel/cube.py`）、描画と行列などの計算は Pyxel の
  Rust コア（`rust/src/cube.rs`）をそのまま使います（C 側は `usermod/pyxel/modcube.c` の `_pyxelcube`）。
  そのため絵はデスクトップ版と同じになります。PC 上の MicroPython でデスクトップ版の例
  c01_hello_cube / c02_basic_shapes / c03_custom_shapes と、機能をひと通り使うテストを動かし、
  画面の全画素と計算結果がデスクトップ版と一致することを確認しました。GLB も、hakobench の模型
  4 つとデスクトップ版の例の gazelle.glb で、部品アニメ（ループ・逆再生・1 回だけ）とテクスチャを含む
  画面の全画素と、部品の名前・親・モーションの長さ・姿勢がデスクトップ版と一致することを確認しました。
  実機でも glb_gallery の表示と、模型・モーション・陰影の切り替えを確認しました。
- GLB の注意: 読めるのは .glb だけです（外部の .bin を使う .gltf は不可）。ファイルが無いときは
  デスクトップ版の ValueError ではなく OSError になります（ほかの読み込みと同じ）。読み込みは
  ゲームの最初に 1 回だけにしてください（MicroPython では読み込んだ模型が解放されないため）。
  テクスチャは 256×256 以下、三角形は数千までを目安にしてください。
- 注意: MicroPython の `math` には `hypot` などがありません（c03 は `math.hypot` だけ書き換えが必要）。
  Python の処理が多いと遅くなるので、ノードの数は数十個までを目安にしてください。

### ビルド

```sh
cd micropython && ./build.sh     # → dist/pyxel_tab5_micropython_full.bin
```

- `../../micropython`（MicroPython の checkout）と `../../mp_components/espressif__mdns`
  （esp-protocols の mdns-v1.3.2）を使います。部品のレジストリに出られない環境のため。
- TinyUSB は使わず、REPL は Tab5 の USB-C（チップ内蔵の USB-Serial/JTAG）に出します。
  このため esptool での書き込みも今まで通りできます。
- 内蔵フラッシュ: アプリ 7 MB（0x10000〜）、残り 9 MB（0x700000〜）が MicroPython のファイルシステム。

### Mac でのビルドと書き込み（Apple Silicon）

```sh
bash tools/mac/setup_mac_build.sh   # 1 回だけ。ESP-IDF v5.5.2・Rust（esp-nightly）・MicroPython・mdns（約 3 GB）
bash tools/mac/build_mac.sh         # MicroPython 版をビルド（full で単体版、both で両方）
bash tools/mac/flash_mac.sh         # Tab5 を USB-C でつないで書き込み（before で前のファームに戻す）
```

- ESP-IDF は `~/esp/esp-idf`（道具は `~/.espressif`）、パッチを当てた Rust は `~/esp/rust-esp-nightly`
  （`esp-nightly` として登録）に入ります。
- MicroPython と mdns は、このリポジトリと同じ階層（`../micropython`、`../mp_components/espressif__mdns`）に置きます。
- 最初のビルドの前に、今の `dist/` を `../tab5_dist_before/` に写します。
- MicroPython 版のビルドと書き込みを Mac で確認しました。単体版（full）は Mac ではまだ試していません。

### PC での確認（hosttest/mp）

MicroPython の unix 版に `_pyxel` と PC 用の Tab5 代役（`hosttest/host_board.c`）を組み込み、
ランチャーとゲームを動かして画面を PPM に保存します。手順は `hosttest/README.md`。

## CUBE DASH（3D ゲーム、既定のアプリ）

Pyxel Cube（pyxel.cube の 3D 描画）を使った、タッチで遊ぶ 3 レーンのランナー。

- 画面の左 1/3 をタップ: 左へ、右 1/3: 右へ、まん中: ジャンプ
- 赤いブロックは飛び越すか避ける、オレンジの壁は避ける、黄色いコインを集める
- スコア = 走った距離 / 10 + コイン × 10。ベストスコアは NVS に保存
- 右上の - / + で音量、右下に実測 FPS と拡大の方式（H = PPA ハードウェア、C = CPU）
- 解像度 256x144（5 倍で 1280x720 にぴったり）、30fps 目標

pyxel.cube の Python API はノードの木（Node の on_draw などを Python で書く）だが、
描画本体（ラスタライザ、Z バッファ、陰影）はすべて Rust コアにある。
`rust/src/cube.rs` が Node.draw() と同じ準備（カメラ、Z バッファ、DrawContext）をして、
C から `pyxel_c_cube_box()` などを直接呼べるようにしている（即時モード）。

速さのための工夫（最初の版は実機 10fps）:
- 画面の拡大・回転（256x144 → 720x1280）は ESP32-P4 の PPA（画像処理ハードウェア）が DMA で行い、
  次のフレームの描画と並行に進む。回転の向きは起動時に 8x8 の試し絵で確かめて決める。使えなければ CPU で拡大
- 地面と道路・車線は 2D の三角形で描く（Pyxel Cube と同じ透視投影を C で計算）。Pyxel Cube の
  ラスタライザは三角形の外接矩形の全画素を調べるので、細長く大きい面が重い
- Rust は速度優先の最適化（opt-level 3）

アプリの切り替え: `idf.py menuconfig` → Pyxel Tab5 app（CUBE DASH / 最初の 2D デモ）

## 画面の見方（デモ）

- 右下の `-` / `+` で音量を 10 ずつ変えます（0〜100、次の起動でも残ります）
- 下の 2 行は起動の記録です（USB のログはリセットで切れるので、画面に出します）
  - `NOW パネル/判別のしかた RST:今回の起動理由`
  - `PREV パネル RST:前回の起動理由 STG:前回どこまで進んだか`
  - その下の行（PREV / NOW それぞれ）: INA226 (0x41) で測ったバッテリー側の電圧。`BAT 7.62V MIN 7.41V@3` = 直近の電圧、起動中の最低値@その時の STG。バッテリーなし（USB 給電のみ）では `BAT none (1.01V)`（この線は USB 5V を測っていない）
  - STG: 1 起動 → 2 パネル判別 → 3 画面の初期化 → 4 ボード初期化完了 → 5 最初のフレーム表示 → 6 300 フレーム表示
- チップ全体を戻すのは、電源投入・リセット端子・RTC ウォッチドッグによるリセットだけです。それ以外
  （書き込み後に esptool が USB 経由で行うリセット、ブラウンアウト後の再起動、`esp_restart` など）では
  MIPI-DSI 側が元に戻らず、フレームは描かれているのにパネルが黒いままになることがありました。
  このファームはそうした起動を見つけると、画面に触る前に RTC ウォッチドッグでチップ全体を一度だけ
  リセットし直します（そのため次の起動理由は `WDT`。連続しないよう NVS に印を残します）

## 設定

`idf.py menuconfig` → *Pyxel on Tab5*

- `PYXEL_TAB5_LANDSCAPE`（既定 ON）: 1280x720 の横向きとして扱い、ソフトで 90° 回転して描く。
  160x120 なら 6 倍・960x720 で中央に出ます。OFF なら縦 720x1280（160x120 は 4.5 倍）
- `PYXEL_TAB5_ROTATE_180`: 上下が逆に見えたら ON

## ライセンス / License

- このリポジトリ: MIT（`LICENSE`）。元の Pyxel の著作権表示（Copyright (c) 2018-2026 Takashi Kitao）と、
  Tab5 移植・改造部分の著作権表示（Copyright (c) 2026 haruka_apps）を併記しています。
  This repository: MIT (`LICENSE`), with both the original Pyxel copyright
  (Takashi Kitao) and the copyright of the Tab5 port and modifications (haruka_apps).
- 元の Pyxel のライセンス全文: `engine/LICENSE-pyxel`
- 使っている他者のソフトウェア（MicroPython、ESP-IDF、Rust のクレートなど）の著作権・ライセンス:
  `THIRD_PARTY_NOTICES.md`（全文は `licenses/`）。
  Third-party notices: `THIRD_PARTY_NOTICES.md` (full texts in `licenses/`).
