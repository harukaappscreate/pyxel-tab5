set(IDF_TARGET esp32p4)

set(SDKCONFIG_DEFAULTS
    ${MICROPY_PORT_DIR}/boards/sdkconfig.base
    ${MICROPY_PORT_DIR}/boards/sdkconfig.p4
    ${MICROPY_PORT_DIR}/boards/sdkconfig.p4_pre_rev3
    ${MICROPY_BOARD_DIR}/sdkconfig.board
)

# REPL on the USB-Serial/JTAG of the Tab5's USB-C port (keeps esptool working).
set(MICROPY_PY_TINYUSB OFF)

set(MICROPY_FROZEN_MANIFEST ${MICROPY_BOARD_DIR}/manifest.py)
