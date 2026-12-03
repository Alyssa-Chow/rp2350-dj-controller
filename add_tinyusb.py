# add_tinyusb.py — compile the TinyUSB device stack into this project.
#
# Why this exists: the picosdk framework only builds TinyUSB when it is doing
# USB-serial (set by PIO_NO_STDIO_UART), which also pulls in pico_stdio_usb's
# CDC descriptors — and those clash with our USB-MIDI descriptors
# (usb_descriptors.c). So we replicate the framework's own build_tinyusb()
# here to compile just the TinyUSB stack, WITHOUT pico_stdio_usb. Debug stdio
# stays on UART (read it over picoprobe).
#
# This mirrors builder/frameworks/picosdk.py:build_tinyusb() in the platform.

Import("env")
from os.path import join

FRAMEWORK_DIR = env.PioPlatform().get_package_dir("framework-picosdk")

env.Append(
    CPPPATH=[
        join(FRAMEWORK_DIR, "lib", "tinyusb", "src"),
        join(FRAMEWORK_DIR, "src", "rp2_common", "pico_fix",
             "rp2040_usb_device_enumeration", "include"),
    ],
    CPPDEFINES=[
        ("CFG_TUSB_DEBUG", 0),
        ("CFG_TUSB_MCU", "OPT_MCU_RP2040"),   # RP2350 shares the rp2040 TinyUSB port
        ("CFG_TUSB_OS", "OPT_OS_PICO"),
        ("PICO_RP2040_USB_DEVICE_UFRAME_FIX", 1),
        ("PICO_RP2040_USB_DEVICE_ENUMERATION_FIX", 1),
    ],
)

# Compile the TinyUSB stack (device side, rp2040/rp2350 port).
env.BuildSources(
    join("$BUILD_DIR", "ProjTinyUSB"),
    join(FRAMEWORK_DIR, "lib", "tinyusb", "src"),
    "+<*> -<portable> +<portable/raspberrypi>",
)

# Compile the pico_fix USB enumeration fix referenced by the two defines above.
env.BuildSources(
    join("$BUILD_DIR", "ProjPicoUsbFix"),
    join(FRAMEWORK_DIR, "src", "rp2_common", "pico_fix"),
)
