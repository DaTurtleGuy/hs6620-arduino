#!/usr/bin/env python3
"""
Inspect and verify an HS6620C binary for sf_boot SPI Flash compatibility.
Checks vec[13] == 0x66200400 and computes the exact CRC-16/XMODEM (poly 0x1021, init 0x0000)
and 16-byte MBR entry (at flash 0x001180) without touching any hardware.
"""
import struct
import sys


def crc16_xmodem(data: bytes) -> int:
    crc = 0x0000
    for b in data:
        crc ^= (b << 8)
        for _ in range(8):
            if crc & 0x8000:
                crc = ((crc << 1) ^ 0x1021) & 0xFFFF
            else:
                crc = (crc << 1) & 0xFFFF
    return crc


def main():
    if len(sys.argv) < 2:
        print("Usage: pack_sf_boot.py <firmware.bin> [start_sector_hex=0x03]")
        sys.exit(1)

    path = sys.argv[1]
    start_sector = int(sys.argv[2], 0) if len(sys.argv) >= 3 else 0x03
    data = open(path, "rb").read()

    if len(data) < 0x38:
        print("ERROR: Binary too small.")
        sys.exit(1)

    sp, pc = struct.unpack_from("<2I", data, 0)
    magic = struct.unpack_from("<I", data, 0x34)[0]
    crc = crc16_xmodem(data)

    print(f"File:         {path}")
    print(f"Size:         {len(data)} bytes (0x{len(data):06X})")
    print(f"Initial SP:   0x{sp:08X}")
    print(f"Reset PC:     0x{pc:08X}")
    print(f"vec[13] (+34):0x{magic:08X}  ({'OK: HS6620 A4' if magic == 0x66200400 else 'INVALID! Must be 0x66200400'})")
    print(f"CRC16-XMODEM: 0x{crc:04X}")

    mbr_entry = struct.pack("<HB B H I I H", 0xFFFF, 0x60, 0xFF, crc, start_sector, len(data), 0xFFFF)
    print(f"MBR 0x001180: {mbr_entry.hex(' ').upper()}  (flash addr 0x{start_sector * 0x1000:06X})")


if __name__ == "__main__":
    main()
