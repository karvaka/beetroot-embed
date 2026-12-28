"""Upload a Black Pill F411 binary using the factory WeAct HID bootloader.

Protocol reference: https://github.com/WeActStudio/WeAct_HID_Bootloader_F4x1/tree/master/Cli
"""

import struct
import sys
import time
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / ".pio" / "weact-tools"))
try:
    import hid
except ImportError:
    sys.exit(f"Install HID support: {sys.executable} -m pip install --target .pio/weact-tools hidapi")

APP_START = 0x08004000
FLASH_END = 0x08080000
PAGE = 1024
REPORT = 64
PREFIX = b"WeAct:"


def send(device, payload):
    # HIDAPI expects a leading report ID even for unnumbered reports.
    packet = b"\0" + payload.ljust(REPORT, b"\0")
    if device.write(packet) != len(packet):
        raise IOError("Incomplete HID write")


def upload(image):
    if not 8 <= len(image) <= FLASH_END - APP_START:
        sys.exit("Invalid image size for the WeAct F411 application area")
    stack, reset = struct.unpack_from("<II", image)
    if not (0x20000000 < stack <= 0x20020000 and stack % 8 == 0):
        sys.exit("Invalid initial stack pointer")
    if not (reset & 1 and APP_START <= reset < APP_START + len(image)):
        sys.exit("Expected a Thumb reset vector in the application at 0x08004000")

    devices = hid.enumerate(0x0483, 0x572A)
    if len(devices) != 1 or "WeAct" not in (devices[0]["product_string"] or ""):
        sys.exit("Connect one WeAct HID bootloader. Hold KEY while pressing RESET.")
    device = hid.device()
    device.open_path(devices[0]["path"])
    try:
        send(device, PREFIX + b"\x02")
        info = bytes(device.read(REPORT, 2500)).rstrip(b"\0")
        if not info.startswith(PREFIX) or b"0x431" not in info or b"512KB" not in info:
            sys.exit(f"Expected a 512 KB STM32F411, got {info!r}")
        print(info.decode("ascii"))

        send(device, PREFIX + b"\x00")  # Reset the application page cursor.
        for offset in range(0, len(image), PAGE):
            page = image[offset:offset + PAGE].ljust(PAGE, b"\xff")
            for pos in range(0, PAGE, REPORT):
                send(device, page[pos:pos + REPORT])
                time.sleep(0.001)
            ack = bytes(device.read(REPORT, 5000))
            if not ack.startswith(PREFIX + b"\x03"):
                sys.exit(f"Missing ACK for page {offset // PAGE}: {ack!r}")
        print(f"All {(len(image) + PAGE - 1) // PAGE} pages acknowledged. Rebooting.")
        send(device, PREFIX + b"\x01")
    finally:
        device.close()


if __name__ == "__main__":
    upload(Path(sys.argv[1]).read_bytes())
