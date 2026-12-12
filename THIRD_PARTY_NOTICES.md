# Third-party notices / サードパーティのライセンス表示

このプロジェクトのファームウェアとソースに含まれる、他者の著作物の一覧です。
載せたのは「実際に使っているもの」だけです。対象は次のとおりです。

- ファームウェア（`dist/*.bin`）にリンクされているもの: ビルドのリンクマップと `cargo tree` で確認しました。
- ソースとしてこのリポジトリに入っているもの。

ライセンス文の全文は `licenses/` にあります（コンポーネントのフォルダに同梱のものはそのフォルダ）。

This file lists third-party software that is linked into the firmware images in
`dist/` (checked against the linker map files and `cargo tree`) or included as
source in this repository. Full license texts are in `licenses/` or next to the
component sources.

Two firmware images are built:

- **Standalone** (`dist/pyxel_tab5_full.bin`): ESP-IDF + Pyxel (Rust) + Tab5 port.
- **MicroPython** (`dist/pyxel_tab5_micropython_full.bin`): the above plus MicroPython.

---

## 1. Pyxel

- Project: https://github.com/kitao/pyxel (Rust crates at upstream commit 66c3a9f, pyxel-core 3.0.6)
- Copyright (c) 2018-2026 Takashi Kitao
- License: MIT — `engine/LICENSE-pyxel`, `licenses/pyxel/LICENSE`
- Used in: both images. `engine/pyxel-core` is modified for the ESP32-P4
  (see `pyxel-core-tab5.patch`); the Pyxel logo image embedded by pyxel-core
  (`src/assets/pyxel_logo_152x64.png`) is part of Pyxel.

## 2. MicroPython

- Project: https://github.com/micropython/micropython (v1.30.0-preview, commit 68993f3), source unmodified
  (the build only rewrites `ports/esp32/lockfiles/dependencies.lock.esp32p4`)
- Copyright (c) 2013-2026 Damien P. George and contributors
- License: MIT — `licenses/micropython/LICENSE`
- Used in: MicroPython image only.

Third-party parts of the MicroPython tree that are linked into the image
(verified in the link map):

| Part | Copyright | License | Notice |
|---|---|---|---|
| lib/littlefs | 2022 The littlefs authors; 2017 Arm Limited | BSD-3-Clause | `licenses/micropython/littlefs-NOTICE.txt` |
| lib/oofatfs (FatFs R0.13c) | 2018 ChaN | BSD-1-Clause style (FatFs license) | `licenses/micropython/oofatfs-NOTICE.txt` |
| lib/berkeley-db-1.xx | 1990, 1993, 1994 The Regents of the University of California | BSD (see notice; advertising clause removed per README.Impt.License.Change) | `licenses/micropython/berkeley-db-NOTICE.txt`, `berkeley-db-README.Impt.License.Change` |
| lib/re1.5 | 2007-2009 Russ Cox; 2014 Paul Sokolovsky | BSD-3-Clause | `licenses/micropython/re1.5-NOTICE.txt` |
| lib/uzlib | 2003 Joergen Ibsen; 2014-2018 Paul Sokolovsky; 2023 Jim Mussared | Zlib | `licenses/micropython/uzlib-NOTICE.txt` |
| lib/mbedtls_errors | 2006-2015 ARM Limited | Apache-2.0 | `licenses/micropython/mbedtls_errors-NOTICE.txt` |
| ports/esp32/ppp_set_auth.c | 2019-2022 Espressif Systems (Shanghai) CO LTD | Apache-2.0 | `licenses/micropython/esp32-ppp_set_auth-NOTICE.txt` |

The MicroPython license file summarises all third-party code in its tree;
only the parts above are in this firmware.

## 3. ESP-IDF (Espressif IoT Development Framework)

- Project: https://github.com/espressif/esp-idf (v5.5.2), unmodified
- Copyright (c) 2015-2025 Espressif Systems (Shanghai) CO LTD
- License: Apache-2.0 — `licenses/esp-idf/LICENSE`; ESP-IDF's own third-party list: `licenses/esp-idf/COPYRIGHT.rst`
- Used in: both images (and the second-stage bootloader).

Third-party parts of ESP-IDF linked into the images (verified in the link maps):

| Part | Copyright | License | In | Notice |
|---|---|---|---|---|
| FreeRTOS kernel | 2017 Amazon.com, Inc. or its affiliates (per ESP-IDF COPYRIGHT.rst) | MIT | both | `licenses/esp-idf/FreeRTOS-Kernel-LICENSE.md` |
| Mbed TLS (crypto) | 2006-2018 ARM Limited (per ESP-IDF COPYRIGHT.rst) | Apache-2.0 | both | `licenses/esp-idf/mbedtls-LICENSE` |
| lwIP | 2001, 2002 Swedish Institute of Computer Science | BSD-3-Clause | MicroPython | `licenses/esp-idf/lwip-COPYING` |
| TLSF allocator | 2006-2016 Matthew Conte | BSD-3-Clause | both | `licenses/esp-idf/tlsf-NOTICE.txt` |
| SD/MMC driver (derived from OpenBSD) | 2006 Uwe Stuehler; Espressif | ISC-style | MicroPython | `licenses/esp-idf/sdmmc-NOTICE.txt` |
| Newlib C library (toolchain) | various | BSD-style | both | `licenses/esp-idf/newlib-COPYING.NEWLIB` |

The images also link the GCC runtime (libgcc, libstdc++) of the ESP-IDF
toolchain, under GPL-3.0 with the GCC Runtime Library Exception 3.1
(`licenses/rust-std/licenses/GCC-exception-3.1.txt`).

## 4. ESP-IDF components included in this repository (`firmware/components/`)

All are Apache-2.0 and used in both images; their license files are kept in
their folders.

| Component | Origin | Copyright | License file |
|---|---|---|---|
| esp_codec_dev | Espressif esp-adf | Espressif Systems | `firmware/components/esp_codec_dev/LICENSE` |
| esp_lcd_ili9881c | Espressif esp-bsp | Espressif Systems | `firmware/components/esp_lcd_ili9881c/license.txt` |
| esp_lcd_touch | Espressif esp-bsp | Espressif Systems | `firmware/components/esp_lcd_touch/license.txt` |
| esp_lcd_touch_gt911 | Espressif esp-bsp | Espressif Systems | `firmware/components/esp_lcd_touch_gt911/license.txt` |
| esp_lcd_touch_st7123 | Espressif esp-iot-solution | Espressif Systems | `firmware/components/esp_lcd_touch_st7123/license.txt` |
| esp_lcd_st7123 | via M5Stack M5Tab5-UserDemo | Espressif Systems | `firmware/components/esp_lcd_st7123/LICENSE` |
| esp_lcd_st7121 | via M5Stack M5Tab5-UserDemo | Espressif Systems | SPDX headers (Apache-2.0) in its sources |

Note: `esp_codec_dev/device/zl38063/` contains Microsemi code under its own
license (`device/zl38063/LICENSE.txt`). It is **not** built into either image
(`CONFIG_CODEC_ZL38063_SUPPORT` is off); it is only present as source.

## 5. M5Stack Tab5 board support

- `firmware/components/tab5_pyxel_port/tab5_board.c` follows the bring-up
  sequences and panel timings of M5Stack's BSP
  (https://github.com/m5stack/M5Tab5-UserDemo, `components/m5stack_tab5`).
- License: Apache-2.0 — `firmware/components/tab5_pyxel_port/LICENSE-m5stack-bsp-apache2`
- Used in: both images.

## 6. espressif/mdns (esp-protocols)

- Version 1.3.2, unmodified; Copyright 2015-2024 Espressif Systems (Shanghai) CO LTD
- License: Apache-2.0 — `licenses/espressif__mdns/LICENSE`
- Used in: MicroPython image only (a dependency of MicroPython's esp32 port).

## 7. Rust standard library

- The Rust standard library (std, core, alloc, panic_abort and their
  dependencies) is compiled into both images (`-Z build-std`, toolchain
  `esp-nightly`, rustc 1.102.0-nightly).
- License: MIT OR Apache-2.0 (with the notices listed in
  `licenses/rust-std/COPYRIGHT-library.html`; texts in `licenses/rust-std/licenses/`).
- `rust-std-espidf-stat.patch` in this repository is a small fix to that std
  source, under the same license.

## 8. Rust crates linked into the firmware

These are the crates in the firmware build of `rust/` (Pyxel core and its
dependencies), as listed by `cargo tree --target riscv32imafc-esp-espidf
-e normal,no-proc-macro`. Versions are from `rust/Cargo.lock`. All are
unmodified (except pyxel-core). The license column is the license each crate
declares; the license files shipped with each crate are copied to
`licenses/rust-crates/<name>-<version>/`.

Crates under MPL-2.0 (symphonia-*, option-ext) are used unmodified; their
source code is available from crates.io and the repositories below.

Build-time only (procedural macros, not in the firmware, not listed):
gltf-derive, inflections, paste, proc-macro2, quote, serde_derive, syn,
thiserror-impl, unicode-ident.

| Crate | Version | License | Repository | License files |
|---|---|---|---|---|
| adler2 | 2.0.1 | 0BSD OR MIT OR Apache-2.0 | https://github.com/oyvindln/adler2 | `licenses/rust-crates/adler2-2.0.1/` |
| allocator-api2 | 0.2.21 | MIT OR Apache-2.0 | https://github.com/zakarumych/allocator-api2 | `licenses/rust-crates/allocator-api2-0.2.21/` |
| base64 | 0.13.1 | MIT/Apache-2.0 | https://github.com/marshallpierce/rust-base64 | `licenses/rust-crates/base64-0.13.1/` |
| bitflags | 2.13.2 | MIT OR Apache-2.0 | https://github.com/bitflags/bitflags | `licenses/rust-crates/bitflags-2.13.2/` |
| blip_buf | 0.2.1 | MIT | https://github.com/mvdnes/blip_buf-rs | `licenses/rust-crates/blip_buf-0.2.1/` |
| bumpalo | 3.20.4 | MIT OR Apache-2.0 | https://github.com/fitzgen/bumpalo | `licenses/rust-crates/bumpalo-3.20.4/` |
| bytemuck | 1.25.2 | Zlib OR Apache-2.0 OR MIT | https://github.com/Lokathor/bytemuck | `licenses/rust-crates/bytemuck-1.25.2/` |
| byteorder | 1.5.0 | Unlicense OR MIT | https://github.com/BurntSushi/byteorder | `licenses/rust-crates/byteorder-1.5.0/` |
| byteorder-lite | 0.1.0 | Unlicense OR MIT | https://github.com/image-rs/byteorder-lite | `licenses/rust-crates/byteorder-lite-0.1.0/` |
| cfg-if | 1.0.5 | MIT OR Apache-2.0 | https://github.com/rust-lang/cfg-if | `licenses/rust-crates/cfg-if-1.0.5/` |
| chacha20 | 0.10.2 | MIT OR Apache-2.0 | https://github.com/RustCrypto/stream-ciphers | `licenses/rust-crates/chacha20-0.10.2/` |
| chrono | 0.4.45 | MIT OR Apache-2.0 | https://github.com/chronotope/chrono | `licenses/rust-crates/chrono-0.4.45/` |
| color_quant | 1.1.0 | MIT | https://github.com/image-rs/color_quant.git | `licenses/rust-crates/color_quant-1.1.0/` |
| core_maths | 0.1.1 | MIT | https://github.com/robertbastian/core_maths | `licenses/rust-crates/core_maths-0.1.1/` |
| crc32fast | 1.5.5 | MIT OR Apache-2.0 | https://github.com/srijs/rust-crc32fast | `licenses/rust-crates/crc32fast-1.5.5/` |
| directories | 6.0.0 | MIT OR Apache-2.0 | https://github.com/soc/directories-rs | `licenses/rust-crates/directories-6.0.0/` |
| dirs-sys | 0.5.0 | MIT OR Apache-2.0 | https://github.com/dirs-dev/dirs-sys-rs | `licenses/rust-crates/dirs-sys-0.5.0/` |
| equivalent | 1.0.3 | Apache-2.0 OR MIT | https://github.com/indexmap-rs/equivalent | `licenses/rust-crates/equivalent-1.0.3/` |
| extended | 0.1.0 | MIT | https://github.com/depp/extended-rs | `licenses/rust-crates/extended-0.1.0/` |
| fdeflate | 0.3.7 | MIT OR Apache-2.0 | https://github.com/image-rs/fdeflate | `licenses/rust-crates/fdeflate-0.3.7/` |
| flate2 | 1.1.11 | MIT OR Apache-2.0 | https://github.com/rust-lang/flate2-rs | `licenses/rust-crates/flate2-1.1.11/` |
| foldhash | 0.1.5 | Zlib | https://github.com/orlp/foldhash | `licenses/rust-crates/foldhash-0.1.5/` |
| fontdue | 0.9.5 | MIT OR Apache-2.0 OR Zlib | https://github.com/mooman219/fontdue | `licenses/rust-crates/fontdue-0.9.5/` |
| getrandom | 0.4.3 | MIT OR Apache-2.0 | https://github.com/rust-random/getrandom | `licenses/rust-crates/getrandom-0.4.3/` |
| gif | 0.14.2 | MIT OR Apache-2.0 | https://github.com/image-rs/image-gif | `licenses/rust-crates/gif-0.14.2/` |
| glow | 0.18.0 | MIT OR Apache-2.0 OR Zlib | https://github.com/grovesNL/glow | `licenses/rust-crates/glow-0.18.0/` |
| gltf | 1.4.1 | MIT OR Apache-2.0 | https://github.com/gltf-rs/gltf | `licenses/rust-crates/gltf-1.4.1/` |
| gltf-json | 1.4.1 | MIT OR Apache-2.0 | https://github.com/gltf-rs/gltf | `licenses/rust-crates/gltf-json-1.4.1/` |
| hashbrown | 0.15.5 | MIT OR Apache-2.0 | https://github.com/rust-lang/hashbrown | `licenses/rust-crates/hashbrown-0.15.5/` |
| hashbrown | 0.17.1 | MIT OR Apache-2.0 | https://github.com/rust-lang/hashbrown | `licenses/rust-crates/hashbrown-0.17.1/` |
| hound | 3.5.1 | Apache-2.0 | https://github.com/ruuda/hound | `licenses/rust-crates/hound-3.5.1/` |
| iana-time-zone | 0.1.65 | MIT OR Apache-2.0 | https://github.com/strawlab/iana-time-zone | `licenses/rust-crates/iana-time-zone-0.1.65/` |
| image | 0.25.10 | MIT OR Apache-2.0 | https://github.com/image-rs/image | `licenses/rust-crates/image-0.25.10/` |
| indexmap | 2.14.2 | Apache-2.0 OR MIT | https://github.com/indexmap-rs/indexmap | `licenses/rust-crates/indexmap-2.14.2/` |
| itoa | 1.0.19 | MIT OR Apache-2.0 | https://github.com/dtolnay/itoa | `licenses/rust-crates/itoa-1.0.19/` |
| lazy_static | 1.5.1 | MIT OR Apache-2.0 | https://github.com/rust-lang-nursery/lazy-static.rs | `licenses/rust-crates/lazy_static-1.5.1/` |
| libc | 0.2.191 | MIT OR Apache-2.0 | https://github.com/rust-lang/libc | `licenses/rust-crates/libc-0.2.191/` |
| libm | 0.2.16 | MIT | https://github.com/rust-lang/compiler-builtins | `licenses/rust-crates/libm-0.2.16/` |
| log | 0.4.35 | MIT OR Apache-2.0 | https://github.com/rust-lang/log | `licenses/rust-crates/log-0.4.35/` |
| memchr | 2.8.3 | Unlicense OR MIT | https://github.com/BurntSushi/memchr | `licenses/rust-crates/memchr-2.8.3/` |
| miniz_oxide | 0.8.9 | MIT OR Zlib OR Apache-2.0 | https://github.com/Frommi/miniz_oxide/tree/master/miniz_oxide | `licenses/rust-crates/miniz_oxide-0.8.9/` |
| miniz_oxide | 0.9.1 | MIT OR Zlib OR Apache-2.0 | https://github.com/Frommi/miniz_oxide/tree/master/miniz_oxide | `licenses/rust-crates/miniz_oxide-0.9.1/` |
| moxcms | 0.8.1 | BSD-3-Clause OR Apache-2.0 | https://github.com/awxkee/moxcms.git | `licenses/rust-crates/moxcms-0.8.1/` |
| noise | 0.9.0 | Apache-2.0/MIT | https://github.com/razaekel/noise-rs | `licenses/rust-crates/noise-0.9.0/` |
| num-complex | 0.4.6 | MIT OR Apache-2.0 | https://github.com/rust-num/num-complex | `licenses/rust-crates/num-complex-0.4.6/` |
| num-integer | 0.1.47 | MIT OR Apache-2.0 | https://github.com/rust-num/num-integer | `licenses/rust-crates/num-integer-0.1.47/` |
| num-traits | 0.2.19 | MIT OR Apache-2.0 | https://github.com/rust-num/num-traits | `licenses/rust-crates/num-traits-0.2.19/` |
| option-ext | 0.2.0 | MPL-2.0 | https://github.com/soc/option-ext.git | `licenses/rust-crates/option-ext-0.2.0/` |
| png | 0.18.1 | MIT OR Apache-2.0 | https://github.com/image-rs/image-png | `licenses/rust-crates/png-0.18.1/` |
| primal-check | 0.3.4 | MIT OR Apache-2.0 | https://github.com/huonw/primal | `licenses/rust-crates/primal-check-0.3.4/` |
| pxfm | 0.1.30 | BSD-3-Clause OR Apache-2.0 | https://github.com/awxkee/pxfm | `licenses/rust-crates/pxfm-0.1.30/` |
| rand | 0.10.4 | MIT OR Apache-2.0 | https://github.com/rust-random/rand | `licenses/rust-crates/rand-0.10.4/` |
| rand | 0.8.8 | MIT OR Apache-2.0 | https://github.com/rust-random/rand | `licenses/rust-crates/rand-0.8.8/` |
| rand_core | 0.10.1 | MIT OR Apache-2.0 | https://github.com/rust-random/rand_core | `licenses/rust-crates/rand_core-0.10.1/` |
| rand_core | 0.6.4 | MIT OR Apache-2.0 | https://github.com/rust-random/rand | `licenses/rust-crates/rand_core-0.6.4/` |
| rand_xorshift | 0.3.0 | MIT OR Apache-2.0 | https://github.com/rust-random/rngs | `licenses/rust-crates/rand_xorshift-0.3.0/` |
| rand_xoshiro | 0.8.2 | MIT OR Apache-2.0 | https://github.com/rust-random/rngs | `licenses/rust-crates/rand_xoshiro-0.8.2/` |
| regex-lite | 0.1.9 | MIT OR Apache-2.0 | https://github.com/rust-lang/regex | `licenses/rust-crates/regex-lite-0.1.9/` |
| rustfft | 6.4.1 | MIT OR Apache-2.0 | https://github.com/ejmahler/RustFFT | `licenses/rust-crates/rustfft-6.4.1/` |
| serde | 1.0.229 | MIT OR Apache-2.0 | https://github.com/serde-rs/serde | `licenses/rust-crates/serde-1.0.229/` |
| serde-xml-rs | 0.8.2 | MIT | https://github.com/RReverser/serde-xml-rs | `licenses/rust-crates/serde-xml-rs-0.8.2/` |
| serde_core | 1.0.229 | MIT OR Apache-2.0 | https://github.com/serde-rs/serde | `licenses/rust-crates/serde_core-1.0.229/` |
| serde_json | 1.0.154 | MIT OR Apache-2.0 | https://github.com/serde-rs/json | `licenses/rust-crates/serde_json-1.0.154/` |
| serde_spanned | 1.1.3 | MIT OR Apache-2.0 | https://github.com/toml-rs/toml | `licenses/rust-crates/serde_spanned-1.1.3/` |
| simd-adler32 | 0.3.10 | MIT | https://github.com/mcountryman/simd-adler32 | `licenses/rust-crates/simd-adler32-0.3.10/` |
| smallvec | 1.16.6 | MIT OR Apache-2.0 | https://github.com/smallvec/smallvec | `licenses/rust-crates/smallvec-1.16.6/` |
| strength_reduce | 0.2.4 | MIT OR Apache-2.0 | http://github.com/ejmahler/strength_reduce | `licenses/rust-crates/strength_reduce-0.2.4/` |
| symphonia | 0.6.1 | MPL-2.0 | https://github.com/pdeljanov/Symphonia | `licenses/rust-crates/symphonia-0.6.1/` |
| symphonia-bundle-flac | 0.6.1 | MPL-2.0 | https://github.com/pdeljanov/Symphonia | `licenses/rust-crates/symphonia-bundle-flac-0.6.1/` |
| symphonia-bundle-mp3 | 0.6.1 | MPL-2.0 | https://github.com/pdeljanov/Symphonia | `licenses/rust-crates/symphonia-bundle-mp3-0.6.1/` |
| symphonia-codec-aac | 0.6.1 | MPL-2.0 | https://github.com/pdeljanov/Symphonia | `licenses/rust-crates/symphonia-codec-aac-0.6.1/` |
| symphonia-codec-adpcm | 0.6.1 | MPL-2.0 | https://github.com/pdeljanov/Symphonia | `licenses/rust-crates/symphonia-codec-adpcm-0.6.1/` |
| symphonia-codec-alac | 0.6.1 | MPL-2.0 | https://github.com/pdeljanov/Symphonia | `licenses/rust-crates/symphonia-codec-alac-0.6.1/` |
| symphonia-codec-pcm | 0.6.1 | MPL-2.0 | https://github.com/pdeljanov/Symphonia | `licenses/rust-crates/symphonia-codec-pcm-0.6.1/` |
| symphonia-codec-vorbis | 0.6.1 | MPL-2.0 | https://github.com/pdeljanov/Symphonia | `licenses/rust-crates/symphonia-codec-vorbis-0.6.1/` |
| symphonia-common | 0.6.1 | MPL-2.0 | https://github.com/pdeljanov/Symphonia | `licenses/rust-crates/symphonia-common-0.6.1/` |
| symphonia-core | 0.6.1 | MPL-2.0 | https://github.com/pdeljanov/Symphonia | `licenses/rust-crates/symphonia-core-0.6.1/` |
| symphonia-format-mkv | 0.6.1 | MPL-2.0 | https://github.com/pdeljanov/Symphonia | `licenses/rust-crates/symphonia-format-mkv-0.6.1/` |
| symphonia-format-ogg | 0.6.1 | MPL-2.0 | https://github.com/pdeljanov/Symphonia | `licenses/rust-crates/symphonia-format-ogg-0.6.1/` |
| symphonia-format-riff | 0.6.1 | MPL-2.0 | https://github.com/pdeljanov/Symphonia | `licenses/rust-crates/symphonia-format-riff-0.6.1/` |
| symphonia-metadata | 0.6.1 | MPL-2.0 | https://github.com/pdeljanov/Symphonia | `licenses/rust-crates/symphonia-metadata-0.6.1/` |
| thiserror | 2.0.21 | MIT OR Apache-2.0 | https://github.com/dtolnay/thiserror | `licenses/rust-crates/thiserror-2.0.21/` |
| toml | 1.2.1+spec-1.1.0 | MIT OR Apache-2.0 | https://github.com/toml-rs/toml | `licenses/rust-crates/toml-1.2.1+spec-1.1.0/` |
| toml_datetime | 1.1.3+spec-1.1.0 | MIT OR Apache-2.0 | https://github.com/toml-rs/toml | `licenses/rust-crates/toml_datetime-1.1.3+spec-1.1.0/` |
| toml_parser | 1.1.5+spec-1.1.0 | MIT OR Apache-2.0 | https://github.com/toml-rs/toml | `licenses/rust-crates/toml_parser-1.1.5+spec-1.1.0/` |
| toml_writer | 1.2.0+spec-1.1.0 | MIT OR Apache-2.0 | https://github.com/toml-rs/toml | `licenses/rust-crates/toml_writer-1.2.0+spec-1.1.0/` |
| transpose | 0.2.3 | MIT OR Apache-2.0 | https://github.com/ejmahler/transpose | `licenses/rust-crates/transpose-0.2.3/` |
| ttf-parser | 0.25.1 | MIT OR Apache-2.0 | https://github.com/harfbuzz/ttf-parser | `licenses/rust-crates/ttf-parser-0.25.1/` |
| typed-path | 0.13.0 | MIT OR Apache-2.0 | https://github.com/chipsenkbeil/typed-path | `licenses/rust-crates/typed-path-0.13.0/` |
| urlencoding | 2.1.3 | MIT | https://github.com/kornelski/rust_urlencoding | `licenses/rust-crates/urlencoding-2.1.3/` |
| weezl | 0.1.12 | MIT OR Apache-2.0 | https://github.com/image-rs/weezl | `licenses/rust-crates/weezl-0.1.12/` |
| winnow | 1.0.5 | MIT | https://github.com/winnow-rs/winnow | `licenses/rust-crates/winnow-1.0.5/` |
| xml | 1.4.0 | MIT | https://github.com/kornelski/xml-rs | `licenses/rust-crates/xml-1.4.0/` |
| zip | 9.1.0 | MIT | https://github.com/zip-rs/zip2 | `licenses/rust-crates/zip-9.1.0/` |
| zlib-rs | 0.6.8 | Zlib | https://github.com/trifectatechfoundation/zlib-rs | `licenses/rust-crates/zlib-rs-0.6.8/` |
| zmij | 1.0.23 | MIT | https://github.com/dtolnay/zmij | `licenses/rust-crates/zmij-1.0.23/` |
| zopfli | 0.8.4 | Apache-2.0 | https://github.com/zopfli-rs/zopfli | `licenses/rust-crates/zopfli-0.8.4/` |
| zune-core | 0.5.3 | MIT OR Apache-2.0 OR Zlib | https://github.com/etemesi254/zune-image | `licenses/rust-crates/zune-core-0.5.3/` |
| zune-jpeg | 0.5.15 | MIT OR Apache-2.0 OR Zlib | https://github.com/etemesi254/zune-image/tree/dev/crates/zune-jpeg | `licenses/rust-crates/zune-jpeg-0.5.15/` |

## 9. Not included

- ulab (numpy for MicroPython) is not used.
- TinyUSB is not built (the REPL uses the chip's USB-Serial/JTAG).
