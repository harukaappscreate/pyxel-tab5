#define MICROPY_HW_BOARD_NAME               "M5Stack Tab5 (Pyxel)"
#define MICROPY_HW_MCU_NAME                 "ESP32-P4"

#define MICROPY_HW_ENABLE_USBDEV            (0)
#define MICROPY_HW_USB_CDC                  (0)
#define MICROPY_HW_ESP_USB_SERIAL_JTAG      (1)
#define MICROPY_HW_ENABLE_UART_REPL         (1)

// Pyxel's Rust core runs inside the MicroPython task (pyxel.run).
#define MICROPY_TASK_STACK_SIZE             (64 * 1024)

#define MICROPY_PY_ESPNOW                   (0)
#define MICROPY_PY_NETWORK_WLAN             (0)
#define MICROPY_PY_BLUETOOTH                (0)
#define MICROPY_PY_MACHINE_I2S              (0)

// microSD: SDMMC slot 0, 4-bit, IO powered by on-chip LDO channel 4.
#define MICROPY_PY_MACHINE_SDCARD           (1)
#define MICROPY_HW_SDMMC_LDO_CHAN_ID        (4)
#define MICROPY_HW_SDMMC_DEFAULT_SLOT       (0)
#define MICROPY_HW_SDMMC_DEFAULT_WIDTH      (4)

#ifndef USB_SERIAL_JTAG_PACKET_SZ_BYTES
#define USB_SERIAL_JTAG_PACKET_SZ_BYTES     (64)
#endif
