#!/usr/bin/env python3
"""Cycle the JTAG mux through channels 0-3, holding each for 1 second."""

import sys
import time
import serial
from serial.tools import list_ports

VID = 0x1209
PID = 0xC0CA


def find_port():
    for p in list_ports.comports():
        if p.vid == VID and p.pid == PID:
            return p.device
    ports = list(list_ports.comports())
    if len(ports) == 1:
        return ports[0].device
    raise SystemExit("Could not find DirtyJTAG CDC port; pass it explicitly, e.g. /dev/ttyACM0")


def send_command(ser, cmd):
    ser.write((cmd + "\r\n").encode())
    ser.flush()
    while True:
        line = ser.readline().decode(errors="replace").strip()
        if line:
            break
    print(f"{cmd!r} -> {line}")
    if line != "OK":
        raise SystemExit(f"Device returned error for {cmd!r}: {line}")


def main():
    port = sys.argv[1] if len(sys.argv) > 1 else find_port()
    with serial.Serial(port, 115200, timeout=2) as ser:
        time.sleep(0.2)  # allow CDC interface to settle
        for ch in range(4):
            send_command(ser, f"set_mux {ch}")
            time.sleep(1)
            send_command(ser, "reset_mux")
            time.sleep(1)


if __name__ == "__main__":
    main()
