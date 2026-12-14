#!/usr/bin/env python3
"""
Safe SRAM-only SWD uploader for HS6620C via ST-Link V2 + OpenOCD.
ZERO SPI flash writes — performs a clean PMU reset into Boot ROM ISP/SWD mode,
loads the compiled .bin in 4 KB chunks into SRAM (0x20000000), sets SP/PC, and resumes.

Requires BOOT (GPIO4) held LOW across initial power-on so Boot ROM keeps SWD unlocked.
"""
import os
import shutil
import struct
import subprocess
import sys
import tempfile

SRAM_BASE  = 0x20000000
MAX_SIZE   = 120 * 1024  # Top 8 KB (0x2001E000..0x2001FFFF) reserved for Boot ROM
CHUNK_SIZE = 4096


def find_openocd():
    candidates = [
        os.path.expanduser("~/tools/oss-cad-suite/bin/openocd"),
        shutil.which("openocd"),
    ]
    for c in candidates:
        if c and os.path.isfile(c):
            return c
    return None


def main():
    if len(sys.argv) < 2:
        print("Usage: upload_sram.py <firmware.bin>", file=sys.stderr)
        sys.exit(1)

    bin_path = os.path.abspath(sys.argv[1])
    if not os.path.isfile(bin_path):
        print(f"ERROR: Binary not found: {bin_path}", file=sys.stderr)
        sys.exit(1)

    data = open(bin_path, "rb").read()
    if len(data) < 64:
        print("ERROR: Binary too small to contain Cortex-M3 vector table.", file=sys.stderr)
        sys.exit(1)
    if len(data) > MAX_SIZE:
        print(f"ERROR: Binary ({len(data)} B) exceeds 120 KB SRAM budget ({MAX_SIZE} B).", file=sys.stderr)
        sys.exit(1)

    sp, reset_pc = struct.unpack_from("<2I", data, 0)
    magic = struct.unpack_from("<I", data, 0x34)[0]

    if not (SRAM_BASE <= reset_pc < SRAM_BASE + MAX_SIZE):
        print(
            f"ERROR: Reset_Handler (0x{reset_pc:08X}) is not in SRAM (0x20000000..0x2001E000).\n"
            f"       Did you compile with Boot Target = 'Flash (0x00000000)' instead of 'SRAM (0x20000000)'?",
            file=sys.stderr,
        )
        sys.exit(1)

    openocd = find_openocd()
    if not openocd:
        print("ERROR: openocd not found in ~/tools/oss-cad-suite/bin/openocd or PATH.", file=sys.stderr)
        sys.exit(1)

    print(f"[HS6620 SRAM Upload] File:  {bin_path} ({len(data)} bytes)")
    print(f"[HS6620 SRAM Upload] SP=0x{sp:08X}  PC=0x{reset_pc:08X}  vec[13]=0x{magic:08X}")
    print("[HS6620 SRAM Upload] Loading to SRAM 0x20000000 via ST-Link SWD (zero flash writes)...")

    with tempfile.TemporaryDirectory() as tmpdir:
        chunk_cmds = []
        for off in range(0, len(data), CHUNK_SIZE):
            cpath = os.path.join(tmpdir, f"chunk_{off:05x}.bin")
            with open(cpath, "wb") as cf:
                cf.write(data[off:off + CHUNK_SIZE])
            addr = SRAM_BASE + off
            tcl = (
                f"for {{set i 0}} {{$i < 3}} {{incr i}} {{"
                f" if {{![catch {{load_image {{{cpath}}} 0x{addr:08X} bin}}]}} {{break}};"
                f" if {{$i == 2}} {{error \"load_image failed at 0x{addr:08X}\"}};"
                f" sleep 20 }}"
            )
            chunk_cmds.extend(["-c", tcl])

        cmd = [
            openocd,
            "-f", "interface/stlink-dap.cfg",
            "-c", "transport select dapdirect_swd",
            "-c", "adapter speed 480",
            "-c", "swd newdap hs6620 cpu -expected-id 0x2ba01477",
            "-c", "dap create hs6620.dap -chain-position hs6620.cpu",
            "-c", "target create hs6620.cpu cortex_m -dap hs6620.dap",
            "-c", "init",
            "-c", "halt",
            "-c", "reg sp 0x2001dff0",
            "-c", "reg pc 0x08010aa6",
            "-c", "reg xpsr 0x01000000",
            "-c", "catch { resume }",
            "-c", "sleep 200",
            "-c", "halt",
            "-c", "write_memory 0xE000E180 32 {0xFFFFFFFF}",
            "-c", "write_memory 0xE000E280 32 {0xFFFFFFFF}",
            "-c", "write_memory 0xE000ED0C 32 {0x05FA0002}",
            *chunk_cmds,
            "-c", f"reg sp 0x{sp:08X}",
            "-c", f"reg pc 0x{reset_pc & ~1:08X}",
            "-c", "reg xpsr 0x01000000",
            "-c", "resume",
            "-c", "shutdown",
        ]

        res = subprocess.run(cmd)
        if res.returncode != 0:
            print("ERROR: OpenOCD upload failed. Is BOOT (GPIO4) held LOW and ST-Link connected?", file=sys.stderr)
            sys.exit(res.returncode)

    print("[HS6620 SRAM Upload] Done! Firmware is running from SRAM.")


if __name__ == "__main__":
    main()
