import sys
import time

import serial
import serial.tools.list_ports

VID = 0x1209
PID = 0xC0CA

# (status label, shell colour argument)
# Accepts 0xRRGGBB or 8-bit RGB332 binary (RRRGGGBB).
STATUS_COLOURS = [
    ("IDLE",        "0x00FF00"),  # green
    ("ACTIVITY",    "0x0000FF"),  # blue
    ("BUSY",        "0xFF8000"),  # amber
    ("ERROR",       "0xFF0000"),  # red
    ("COMPLETE",    "0x00FFFF"),  # cyan
]


def find_port():
    for port in serial.tools.list_ports.comports():
        if port.vid == VID and port.pid == PID:
            return port.device
    raise RuntimeError("pico-dirtyJTAG CDC device not found (1209:C0CA)")


def send_command(ser, command, timeout=1.0):
    ser.reset_input_buffer()
    ser.write((command + "\r\n").encode("ascii"))
    ser.flush()

    deadline = time.monotonic() + timeout
    while time.monotonic() < deadline:
        line = ser.readline()
        if not line:
            continue
        reply = line.decode("ascii", errors="replace").strip()
        if reply in ("OK", "ERROR"):
            return reply
    return None


def main():
    port = sys.argv[1] if len(sys.argv) > 1 else find_port()

    with serial.Serial(port, 115200, timeout=0.2) as ser:
        # Give the CDC interface a moment after opening.
        time.sleep(0.2)

        for label, colour in STATUS_COLOURS:
            reply = send_command(ser, f"set_neopix {colour}")
            print(f"{label:10s} set_neopix {colour:10s} -> {reply}")
            if reply != "OK":
                raise RuntimeError(f"command failed for {label}")
            time.sleep(1.0)

        reply = send_command(ser, "reset_neopix")
        print(f"{'LED OFF':10s} reset_neopix       -> {reply}")
        if reply != "OK":
            raise RuntimeError("reset_neopix failed")


if __name__ == "__main__":
    main()
