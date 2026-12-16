"""Exercise the real Linux SDK with two simulated read-only Revo2 devices."""

import fcntl
import os
import pty
import select
import struct
import subprocess
import sys
import time


def crc(data):
    value = 0xffff
    for byte in data:
        value ^= byte
        for _ in range(8):
            value = (value >> 1) ^ (0xa001 if value & 1 else 0)
    return value.to_bytes(2, "little")


# The SDK uses BOTHER, so Python's tcgetattr does not report the numeric speed.
# Linux TCGETS2 on x86_64 and aarch64 returns a 44-byte termios2 ending in c_ospeed.
def speed(fd):
    return struct.unpack_from("=I", fcntl.ioctl(fd, 0x802c542a, bytes(44)), 40)[0]


def respond(master, slave, address, baud, sku, frame):
    if crc(frame[:6]) != frame[6:] or frame[1] not in (3, 4):
        raise ValueError(f"Unexpected Modbus request {frame.hex()}")
    if frame[0] != address or speed(slave) != baud:
        return
    reg, count = struct.unpack(">HH", frame[2:6])
    content = {901: bytes([0, sku]), 3010: b"EXAMPLE-SN", 3000: b"1.2.3"}[reg]
    response = frame[:2] + bytes([2 * count]) + content.ljust(2 * count, b"\0")
    os.write(master, response + crc(response))


# Left deliberately uses the usual right-hand address. Right needs the full scan.
devices = {}
for address, baud, sku in [(9, 460800, 1), (127, 1000000, 2)]:
    master, slave = pty.openpty()
    devices[master] = (slave, address, baud, sku)
buffers = {fd: b"" for fd in devices}
ports = [os.ttyname(device[0]) for device in devices.values()]
with subprocess.Popen([sys.argv[1], *ports]) as child:
    try:
        deadline = time.monotonic() + 12
        while child.poll() is None:
            if time.monotonic() > deadline:
                raise TimeoutError("Revo2 discovery timed out")
            for fd in select.select(list(devices), [], [], 0.05)[0]:
                buffers[fd] += os.read(fd, 256)
                while len(buffers[fd]) >= 8:
                    respond(fd, *devices[fd], buffers[fd][:8])
                    buffers[fd] = buffers[fd][8:]
    finally:
        if child.poll() is None:
            child.kill()
    sys.exit(child.returncode)
