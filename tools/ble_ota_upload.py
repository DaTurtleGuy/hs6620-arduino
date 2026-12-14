#!/usr/bin/env python3
"""
BlueZ D-Bus BLE OTA uploader for FitPro LH716 (HS6620C) running 06_BLEOTAReceiver.
Streams a flash-linked .bin (vec[13] == 0x66200400) over Nordic UART Service (NUS)
to Slot B (0x030000) and triggers CRC-16/XMODEM verification + reboot.
"""
import struct
import sys
import time
import dbus
import dbus.mainloop.glib
from gi.repository import GLib

NUS_RX_UUID = "6e400002-b5a3-f393-e0a9-e50e24dcca9e"
NUS_TX_UUID = "6e400003-b5a3-f393-e0a9-e50e24dcca9e"
TARGET_NAME = "FitPro-OTA"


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
        print("Usage: ble_ota_upload.py <firmware.bin> [MAC_ADDR]")
        sys.exit(1)

    bin_path = sys.argv[1]
    target_mac = sys.argv[2].upper() if len(sys.argv) >= 3 else None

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

    dbus.mainloop.glib.DBusGMainLoop(set_as_default=True)
    bus = dbus.SystemBus()
    om = dbus.Interface(bus.get_object("org.bluez", "/"), "org.freedesktop.DBus.ObjectManager")

    def find_device():
        objs = om.GetManagedObjects()
        for path, ifaces in objs.items():
            dev = ifaces.get("org.bluez.Device1")
            if not dev:
                continue
            name = str(dev.get("Name", ""))
            addr = str(dev.get("Address", "")).upper()
            if (target_mac and addr == target_mac) or (not target_mac and name == TARGET_NAME):
                return path, dev
        return None, None

    dev_path, dev_props = find_device()
    if not dev_path:
        print(f"[BLE OTA] Scanning for {target_mac or TARGET_NAME}...")
        adapter = dbus.Interface(bus.get_object("org.bluez", "/org/bluez/hci0"), "org.bluez.Adapter1")
        try:
            adapter.SetDiscoveryFilter({"Transport": "le"})
        except Exception:
            pass
        adapter.StartDiscovery()
        deadline = time.time() + 10.0
        while time.time() < deadline:
            dev_path, dev_props = find_device()
            if dev_path:
                break
            time.sleep(0.3)
        try:
            adapter.StopDiscovery()
        except Exception:
            pass

    if not dev_path:
        print("ERROR: FitPro-OTA device not found.", file=sys.stderr)
        sys.exit(1)

    addr = str(dev_props.get("Address", ""))
    print(f"[BLE OTA] Found {TARGET_NAME} at {addr} ({dev_path})")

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
    print("[BLE OTA] Sending START (erasing Slot B 0x030000)...")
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
