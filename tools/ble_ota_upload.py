#!/usr/bin/env python3
"""
BlueZ D-Bus BLE OTA uploader for FitPro LH716 (HS6620C).

Streams a flash-linked .bin (vec[13] == 0x66200400) over Nordic UART Service
(NUS) to an A/B flash slot and triggers CRC-16/XMODEM verification + reboot.

Firmware name is customizable (Tools -> OTA Name menu, or
  arduino-cli compile --build-property build.otaname=FitPro-OTA-A).
Default is "FitPro-OTA".

Target selection (second arg / --target / OTA_NAME env / --port):
  ble_ota_upload.py <firmware.bin> [TARGET] [--target NAME_OR_MAC] [--list]
  - TARGET can be a MAC (01:BF:66:24:5B:05), an exact BLE name
    (FitPro-OTA-A), or a substring (OTA-A, OTA-B).
  - Serial-looking values (/dev/tty*, COM*) from Arduino's Port field are
    ignored -> auto-discovery is used.
  - No TARGET: auto-picks the single FitPro-OTA* in range; if several are
    found it lists them and asks which one (or errors when non-interactive).
  - --list: scan only, print Name / MAC / RSSI table, no upload.
"""
import argparse
import os
import re
import struct
import sys
import time
import dbus
import dbus.mainloop.glib
from gi.repository import GLib

NUS_RX_UUID = "6e400002-b5a3-f393-e0a9-e50e24dcca9e"
NUS_TX_UUID = "6e400003-b5a3-f393-e0a9-e50e24dcca9e"
DEFAULT_PREFIX = "FitPro-OTA"

MAC_RE = re.compile(r"^([0-9A-Fa-f]{2}:){5}[0-9A-Fa-f]{2}$")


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


def is_serial_path(s: str) -> bool:
    if not s:
        return True
    s = s.strip()
    if not s:
        return True
    if s.startswith("/dev/") or "/" in s or "\\" in s:
        return True
    if s.upper().startswith("COM"):
        return True
    if s.lower().startswith(("tty", "usb", "serial", "bluetooth")):
        return True
    return False


def is_mac(s: str) -> bool:
    return bool(MAC_RE.match(s.strip()))


def decode_battery_mfr(mfr):
    """Decode company 0xFFFF telemetry:
    v1: [raw u16][mv u16][pct][lv]  v2: +[chg]  v3: +[uptime u16][rst].
    Returns dict or None. Accepts BlueZ ManufacturerData dict or raw bytes."""
    try:
        data = None
        if isinstance(mfr, dict):
            for k, v in mfr.items():
                try:
                    if int(k) == 0xFFFF:
                        data = bytes(v)
                        break
                except Exception:
                    continue
        elif mfr is not None:
            data = bytes(mfr)
        if not data or len(data) < 6:
            return None
        raw = data[0] | (data[1] << 8)
        mv = data[2] | (data[3] << 8)
        pct = data[4] if data[4] != 0xFF else -1
        lv = data[5] if data[5] != 0xFF else -1
        chg = None
        up = None
        rst = None
        if len(data) >= 7:
            chg = data[6] if data[6] in (0, 1, 2) else -1
        if len(data) >= 10:
            up = data[7] | (data[8] << 8)
            rst = data[9]
        return {"raw": raw, "mv": mv, "pct": pct, "lv": lv, "chg": chg,
                "up": up, "rst": rst}
    except Exception:
        return None


def chg_str(chg):
    return {0: "UNPLUG", 1: "CHG", 2: "FULL"}.get(chg, "--")


def scan_devices(bus, om, timeout=10.0):
    """Scan LE and return {addr: {name, rssi, path, batt}}."""
    try:
        adapter = dbus.Interface(
            bus.get_object("org.bluez", "/org/bluez/hci0"), "org.bluez.Adapter1"
        )
    except Exception as e:
        print(f"ERROR: No BLE adapter at /org/bluez/hci0: {e}", file=sys.stderr)
        sys.exit(1)
    try:
        adapter.SetDiscoveryFilter({"Transport": "le"})
    except Exception:
        pass
    try:
        adapter.StartDiscovery()
    except Exception:
        pass
    found = {}
    deadline = time.time() + timeout
    while time.time() < deadline:
        for path, ifaces in om.GetManagedObjects().items():
            dev = ifaces.get("org.bluez.Device1")
            if not dev:
                continue
            addr = str(dev.get("Address", "")).upper()
            if not addr:
                continue
            name = str(dev.get("Name", "") or dev.get("Alias", "") or "")
            try:
                rssi = int(dev.get("RSSI", 0))
            except Exception:
                rssi = 0
            try:
                batt = decode_battery_mfr(dev.get("ManufacturerData"))
            except Exception:
                batt = None
            if addr not in found:
                found[addr] = {"name": name, "rssi": rssi, "path": str(path), "batt": batt}
            else:
                if name:
                    found[addr]["name"] = name
                if rssi:
                    found[addr]["rssi"] = rssi
                if batt:
                    found[addr]["batt"] = batt
        time.sleep(0.5)
    try:
        adapter.StopDiscovery()
    except Exception:
        pass
    return found


def pick_device(found, wanted):
    """Return (addr, info) given scan results and optional wanted filter."""
    if wanted and is_serial_path(wanted):
        wanted = None
    if wanted:
        wanted = wanted.strip()
    if wanted and is_mac(wanted):
        want = wanted.upper()
        for addr, info in found.items():
            if addr.upper() == want:
                return addr, info
        return None, None
    if wanted:
        # Exact name match first (case-sensitive), then substring.
        for addr, info in found.items():
            if info["name"] == wanted:
                return addr, info
        subs = [(a, i) for a, i in found.items() if wanted in (i["name"] or "")]
        if len(subs) == 1:
            return subs[0]
        if len(subs) > 1:
            return ("MULTI", subs)
        # Case-insensitive fallback for convenience.
        subs = [
            (a, i)
            for a, i in found.items()
            if wanted.lower() in (i["name"] or "").lower()
        ]
        if len(subs) == 1:
            return subs[0]
        if len(subs) > 1:
            return ("MULTI", subs)
        return None, None
    # No filter: all FitPro-OTA* devices (default + -A/-B/-C/-D suffixes).
    cands = [
        (a, i) for a, i in found.items() if (i["name"] or "").startswith(DEFAULT_PREFIX)
    ]
    if len(cands) == 1:
        return cands[0]
    if len(cands) > 1:
        return ("MULTI", cands)
    return None, None


def batt_str(info):
    b = info.get("batt")
    if not b:
        return "--"
    s = f"raw={b['raw']} {b['mv']}mV {b['pct']}% lv{b['lv']}"
    if b.get("chg") is not None:
        s += f" {chg_str(b['chg'])}"
    if b.get("up") is not None:
        s += f" up{b['up']}s"
    if b.get("rst") is not None:
        s += f" rst{b['rst']:02X}"
    return s


def print_table(cands):
    show_batt = any(c[1].get("batt") for c in cands)
    if show_batt:
        print(f"{' #':>3}  {'Name':<20} {'MAC':<17} {'RSSI':<10} Battery")
        for idx, (addr, info) in enumerate(
            sorted(cands, key=lambda kv: kv[1]["rssi"], reverse=True), start=1
        ):
            print(f"{idx:>3}  {info['name']:<20} {addr:<17} {info['rssi']} dBm   {batt_str(info)}")
    else:
        print(f"{' #':>3}  {'Name':<20} {'MAC':<17} {'RSSI'}")
        for idx, (addr, info) in enumerate(
            sorted(cands, key=lambda kv: kv[1]["rssi"], reverse=True), start=1
        ):
            print(f"{idx:>3}  {info['name']:<20} {addr:<17} {info['rssi']} dBm")


def main():
    ap = argparse.ArgumentParser(description="FitPro HS6620C BLE OTA uploader")
    ap.add_argument("bin", nargs="?", help="firmware .bin (flash-linked)")
    ap.add_argument("target", nargs="?", default=None,
                    help="MAC, exact BLE name, or substring (also: --port value)")
    ap.add_argument("--target", default=None, help="same as TARGET positional")
    ap.add_argument("--list", action="store_true", help="scan and list watches only")
    ap.add_argument("--timeout", type=float, default=10.0, help="scan timeout seconds")
    args = ap.parse_args()

    wanted = args.target or args.target or os.environ.get("OTA_NAME") or os.environ.get("BLE_OTA_NAME")

    dbus.mainloop.glib.DBusGMainLoop(set_as_default=True)
    bus = dbus.SystemBus()
    om = dbus.Interface(bus.get_object("org.bluez", "/"), "org.freedesktop.DBus.ObjectManager")

    if args.list:
        print(f"[BLE OTA] Scanning {args.timeout:.0f}s for BLE watches...")
        found = scan_devices(bus, om, timeout=args.timeout)
        named = [(a, i) for a, i in found.items() if i["name"]]
        if not named:
            print("No named BLE devices found.")
            return
        print_table(named)
        print("\nUpload with: ble_ota_upload.py <firmware.bin> <Name|MAC>")
        return

    if not args.bin:
        print("Usage: ble_ota_upload.py <firmware.bin> [TARGET] [--list]", file=sys.stderr)
        print("  TARGET = MAC, exact name (FitPro-OTA-A), or substring (OTA-A).", file=sys.stderr)
        sys.exit(1)

    bin_path = args.bin
    data = open(bin_path, "rb").read()
    if len(data) < 0x38:
        print("ERROR: Firmware binary too small.", file=sys.stderr)
        sys.exit(1)

    magic = struct.unpack_from("<I", data, 0x34)[0]
    reset_pc = struct.unpack_from("<I", data, 4)[0]
    if magic != 0x66200400:
        print(f"ERROR: vec[13] is 0x{magic:08X}, expected 0x66200400.", file=sys.stderr)
        sys.exit(1)
    if reset_pc >= 0x20000000:
        print(f"ERROR: Reset PC (0x{reset_pc:08X}) is SRAM-linked. Compile with :boot=flash!", file=sys.stderr)
        sys.exit(1)

    crc = crc16_xmodem(data)
    print(f"[BLE OTA] Firmware: {bin_path} ({len(data)} bytes, CRC16=0x{crc:04X}, PC=0x{reset_pc:08X})")

    # Fast path: device already cached by BlueZ.
    def find_cached():
        for path, ifaces in om.GetManagedObjects().items():
            dev = ifaces.get("org.bluez.Device1")
            if not dev:
                continue
            addr = str(dev.get("Address", "")).upper()
            name = str(dev.get("Name", "") or "")
            try:
                batt_c = decode_battery_mfr(dev.get("ManufacturerData"))
            except Exception:
                batt_c = None
            info = {"name": name, "rssi": int(dev.get("RSSI", 0) or 0), "path": str(path), "batt": batt_c}
            tmp = {addr: info}
            a, i = pick_device(tmp, wanted)
            if a and a != "MULTI":
                return str(path), dev
        return None, None

    dev_path, dev_props = find_cached()
    label = wanted if wanted and not is_serial_path(wanted) else DEFAULT_PREFIX + "*"
    if not dev_path:
        print(f"[BLE OTA] Scanning for {label} ({args.timeout:.0f}s)...")
        found = scan_devices(bus, om, timeout=args.timeout)
        addr, info = pick_device(found, wanted)
        if addr == "MULTI":
            print(f"[BLE OTA] Multiple watches match '{wanted or (DEFAULT_PREFIX + '*')}':")
            print_table(info)
            if sys.stdin.isatty():
                try:
                    sel = input(f"Select watch [1-{len(info)}] (default 1): ").strip()
                    n = int(sel or "1")
                    ordered = sorted(info, key=lambda kv: kv[1]["rssi"], reverse=True)
                    addr, info = ordered[n - 1]
                except Exception:
                    print("ERROR: Invalid selection.", file=sys.stderr)
                    sys.exit(1)
            else:
                print("ERROR: Specify TARGET explicitly: ble_ota_upload.py <bin> <Name|MAC>",
                      file=sys.stderr)
                sys.exit(1)
        if not addr:
            print(f"ERROR: No watch found for '{label}'.", file=sys.stderr)
            named = [(a, i) for a, i in found.items() if i["name"]]
            if named:
                print("Seen BLE devices:")
                print_table(named)
            print("Tip: python3 tools/ble_ota_upload.py --list", file=sys.stderr)
            sys.exit(1)
        # Resolve D-Bus path for chosen address.
        dev_path = None
        for path, ifaces in om.GetManagedObjects().items():
            dev = ifaces.get("org.bluez.Device1")
            if dev and str(dev.get("Address", "")).upper() == addr.upper():
                dev_path, dev_props = str(path), dev
                break
    if not dev_path:
        print(f"ERROR: Watch '{label}' not found.", file=sys.stderr)
        sys.exit(1)

    addr = str(dev_props.get("Address", ""))
    disp_name = str(dev_props.get("Name", "") or label)
    print(f"[BLE OTA] Found {disp_name} at {addr} ({dev_path})")
    try:
        _b = decode_battery_mfr(dev_props.get("ManufacturerData"))
        if _b:
            _extra = ""
            if _b.get("up") is not None:
                _extra += f" up{_b['up']}s"
            if _b.get("rst") is not None:
                _extra += f" rst{_b['rst']:02X}"
            print(f"[BLE OTA] Battery: raw={_b['raw']} {_b['mv']}mV {_b['pct']}% lv{_b['lv']} {chg_str(_b.get('chg'))}{_extra}")
    except Exception:
        pass

    dev_obj = bus.get_object("org.bluez", dev_path)
    dev_iface = dbus.Interface(dev_obj, "org.bluez.Device1")
    dev_prop_iface = dbus.Interface(dev_obj, "org.freedesktop.DBus.Properties")

    if not dev_prop_iface.Get("org.bluez.Device1", "Connected"):
        print("[BLE OTA] Connecting...")
        dev_iface.Connect()

    # Wait for ServicesResolved
    deadline = time.time() + 12.0
    while time.time() < deadline:
        if dev_prop_iface.Get("org.bluez.Device1", "ServicesResolved"):
            break
        time.sleep(0.2)
    else:
        print("ERROR: ServicesResolved timed out.", file=sys.stderr)
        sys.exit(1)

    # Locate NUS RX and TX characteristics
    rx_path = None
    tx_path = None
    for path, ifaces in om.GetManagedObjects().items():
        if not path.startswith(dev_path + "/"):
            continue
        ch = ifaces.get("org.bluez.GattCharacteristic1")
        if not ch:
            continue
        uuid = str(ch.get("UUID", "")).lower()
        if uuid == NUS_RX_UUID:
            rx_path = path
        elif uuid == NUS_TX_UUID:
            tx_path = path

    if not rx_path or not tx_path:
        print(f"ERROR: NUS characteristics missing (rx={rx_path}, tx={tx_path}).", file=sys.stderr)
        sys.exit(1)

    rx_ch = dbus.Interface(bus.get_object("org.bluez", rx_path), "org.bluez.GattCharacteristic1")
    tx_ch = dbus.Interface(bus.get_object("org.bluez", tx_path), "org.bluez.GattCharacteristic1")

    notifications = []

    def on_prop_changed(iface, changed, invalidated):
        if iface == "org.bluez.GattCharacteristic1" and "Value" in changed:
            msg = bytes(changed["Value"]).decode("utf-8", errors="replace").strip()
            notifications.append(msg)
            print(f"[BLE OTA] <- Watch: {msg}")

    bus.add_signal_receiver(
        on_prop_changed,
        dbus_interface="org.freedesktop.DBus.Properties",
        signal_name="PropertiesChanged",
        path=tx_path,
    )
    tx_ch.StartNotify()

    loop = GLib.MainLoop()
    ctx = loop.get_context()

    def pump_events(duration_s):
        end = time.time() + duration_s
        while time.time() < end:
            while ctx.pending():
                ctx.iteration(False)
            time.sleep(0.005)

    # 1. Start packet: 0x01 + uint32 len + uint16 crc
    start_pkt = struct.pack("<B I H", 0x01, len(data), crc)
    print("[BLE OTA] Sending START (erasing inactive A/B slot)...")
    rx_ch.WriteValue(dbus.Array([dbus.Byte(b) for b in start_pkt], signature="y"), {"type": "request"})

    t_wait = time.time() + 3.0
    while time.time() < t_wait and not notifications:
        pump_events(0.05)

    if notifications and notifications[-1].startswith("ERR"):
        print(f"ERROR: Watch rejected START: {notifications[-1]}", file=sys.stderr)
        sys.exit(1)

    # 2. Stream Data packets: 0x02 + up to 19 bytes
    t0 = time.time()
    offset = 0
    last_pct_print = -10
    total = len(data)
    while offset < total:
        chunk = data[offset:offset + 19]
        pkt = bytes([0x02]) + chunk
        rx_ch.WriteValue(dbus.Array([dbus.Byte(b) for b in pkt], signature="y"), {"type": "command"})
        offset += len(chunk)
        pct = (offset * 100) // total
        if pct >= last_pct_print + 10 or offset == total:
            last_pct_print = pct
            print(f"[BLE OTA] Progress: {pct:3d}% ({offset}/{total} B)")
        pump_events(0.015)

    elapsed = time.time() - t0
    print(f"[BLE OTA] Streamed {total} bytes in {elapsed:.2f} s ({total / elapsed / 1024:.2f} KiB/s)")

    # 3. Commit packet: 0x03
    notifications.clear()
    print("[BLE OTA] Sending COMMIT (verifying CRC & updating MBR)...")
    rx_ch.WriteValue(dbus.Array([dbus.Byte(0x03)], signature="y"), {"type": "request"})

    deadline = time.time() + 6.0
    while time.time() < deadline:
        pump_events(0.05)
        if any(m in ("DONE", "ERR") for m in notifications):
            break

    if "ERR" in notifications:
        print("ERROR: Watch reported CRC/MBR failure!", file=sys.stderr)
        sys.exit(1)
    if "DONE" in notifications:
        print("[BLE OTA] SUCCESS! Watch verified CRC-16/XMODEM, updated MBR -> inactive A/B slot, and is rebooting!")
    else:
        print("[BLE OTA] Commit sent (watch may have disconnected/rebooted). Check screen!")


if __name__ == "__main__":
    main()
