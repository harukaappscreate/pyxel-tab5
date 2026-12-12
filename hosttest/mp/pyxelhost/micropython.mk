# Host test: the `_pyxel` module in the MicroPython unix port, with
# host_board.c standing in for the Tab5 and the host build of the Rust core.
PH_DIR := $(USERMOD_DIR)
PH_ROOT := $(PH_DIR)/../../..
SRC_USERMOD_C += $(PH_ROOT)/micropython/usermod/pyxel/modpyxel.c $(PH_ROOT)/micropython/usermod/pyxel/modcube.c
SRC_USERMOD_LIB_C += $(PH_DIR)/host_glue.c $(PH_ROOT)/hosttest/host_board.c \
    $(PH_ROOT)/firmware/components/tab5_pyxel_port/pyxel_port.c
CFLAGS_USERMOD += -I$(PH_ROOT)/micropython/usermod/pyxel -I$(PH_ROOT)/hosttest/shim \
    -I$(PH_ROOT)/firmware/components/tab5_pyxel_port/include \
    -DCONFIG_PYXEL_TAB5_LANDSCAPE=1 -DCONFIG_PYXEL_TAB5_ROTATE_180=1 -Wno-unused-function
LDFLAGS_USERMOD += $(PYXEL_HOST_LIB) -lpthread -ldl -lm
