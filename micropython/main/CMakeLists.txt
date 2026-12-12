# MicroPython's main component plus the Pyxel/Tab5 components.
set(MICROPY_DIR ${CMAKE_CURRENT_LIST_DIR}/../../../micropython)
get_filename_component(MICROPY_DIR ${MICROPY_DIR} ABSOLUTE)
set(MICROPY_PORT_DIR ${MICROPY_DIR}/ports/esp32)
set(IDF_COMPONENTS tab5_pyxel_port pyxel_rs)
include(${MICROPY_PORT_DIR}/esp32_common.cmake)
