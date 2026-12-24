#!/usr/bin/env python3
"""Read-only TOPPING E2x2 HID meter capture. No USB writes or audio recording."""
import argparse
import collections
import datetime
import json
import os
from pathlib import Path
import select
import sys
import time

METER_IDS = {0x2105, 0x2205, 0x4101, 0x4102, 0x4201, 0x4202,
             0x4301, 0x4302, 0x3103, 0x3104, 0x3203, 0x3204, 0x3303, 0x3304}
def decode(raw):
    b = raw[1:] if len(raw) == 17 and raw[0] == 0 else raw
    if len(b) != 16 or b[:5] != bytes.fromhex("2233200101") or b[13:15] != b"\x66\x77":
        return None
    crc = 65535
    for v in b[2:11]:
        crc ^= v
        for _ in range(8):
            crc = (crc >> 1) ^ (0xa001 if crc & 1 else 0)
    if crc != int.from_bytes(b[11:13], "big"):
        return None
    return int.from_bytes(b[5:7], "big"), int.from_bytes(b[7:11], "big", signed=True)

def find_devices(root=Path("/sys/class/hidraw")):
    found = []
    for node in sorted(root.glob("hidraw*")):
        try:
            dev = (node / "device").resolve(strict=True)
            iface = None
            usb = None
            for parent in (dev, *dev.parents):
                if iface is None and (parent / "bInterfaceNumber").is_file():
                    iface = (parent / "bInterfaceNumber").read_text().strip().lower()
                if (parent / "idVendor").is_file() and (parent / "idProduct").is_file():
                    usb = ((parent / "idVendor").read_text().strip().lower(),
                           (parent / "idProduct").read_text().strip().lower())
                    break
            if usb == ("152a", "8752") and iface == "04":
                found.append(Path("/dev") / node.name)
        except OSError:
            continue
    return found

def compact(counter):
    return {f"0x{k:04x}": {"count": sum(c.values()), "distinct": len(c),
                           "min": min(c), "max": max(c),
                           **({"values": sorted(c)} if len(c) <= 32 else {})}
            for k, c in sorted(counter.items())}

def drain(fd):
    # Each Linux hidraw open has its own queue. Discard only this reader's old reports.
    end = time.monotonic() + 0.25
    while time.monotonic() < end:
        try:
            if not os.read(fd, 64):
                raise OSError("HID device disconnected")
        except BlockingIOError:
            break

def capture(fd, seconds, phase, emit):
    stats = collections.defaultdict(collections.Counter)
    rejected = 0
    count = 0
    drain(fd)
    start = time.monotonic()
    end = start + seconds
    emit({"event": "start", "phase": phase, "duration_s": seconds})
    while True:
        remaining = end - time.monotonic()
        if remaining <= 0:
            break
        ready, _, _ = select.select([fd], [], [], min(0.25, remaining))
        if not ready:
            continue
        try:
            raw = os.read(fd, 64)
        except BlockingIOError:
            continue
        if not raw:
            raise OSError("HID device disconnected")
        count += 1
        decoded = decode(raw)
        item = {"phase": phase, "ms": round((time.monotonic()-start)*1000), "raw": raw.hex()}
        if decoded is None:
            rejected += 1
        else:
            address, value = decoded
            stats[address][value] += 1
            item.update(address=f"0x{address:04x}", value=value)
        emit(item)
    report = {"event": "summary", "phase": phase, "frames": count, "rejected": rejected,
              "meters": compact({k:v for k,v in stats.items() if k in METER_IDS}),
              "other_addresses": compact({k:v for k,v in stats.items() if k not in METER_IDS})}
    emit(report)
    print(f"Done: {count} reports, {rejected} rejected.", flush=True)
    return report

def main():
    ap = argparse.ArgumentParser(description=__doc__)
    ap.add_argument("--output", type=Path, default=Path("e2x2-meters.txt"))
    ap.add_argument("--seconds", type=int, default=15, choices=range(1, 61), metavar="1-60")
    args = ap.parse_args()
    if not sys.platform.startswith("linux"):
        print("Run this script on Linux Mint with E2Mix running.", file=sys.stderr)
        return 2
    devices = find_devices()
    if len(devices) != 1:
        print(f"Expected exactly one E2x2 HID interface 04; found {devices}.", file=sys.stderr)
        return 2
    print("Keep E2Mix running. Disconnect headphones and switch off speakers before reproducing overload.")
    print("This captures HID level values and timing only; no audio or device writes.", flush=True)
    fd = None
    try:
        fd = os.open(devices[0], os.O_RDONLY | os.O_NONBLOCK)
        with args.output.open("x", encoding="utf-8", buffering=1) as out:
            def emit(row):
                out.write(json.dumps(row, separators=(",", ":")) + "\n")
            emit({"event": "header", "format": 1, "usb": "152a:8752", "interface": "04",
                  "read_only": True, "started": datetime.datetime.now().astimezone().isoformat()})
            print(f"Capturing {args.seconds} seconds now...", flush=True)
            capture(fd, args.seconds, "meters", emit)
        print(f"Send this file: {args.output.resolve()}")
        return 0
    except (OSError, EOFError, KeyboardInterrupt) as exc:
        print(f"Capture stopped: {exc}. Existing log, if created, is preserved.", file=sys.stderr)
        return 1
    finally:
        if fd is not None:
            os.close(fd)

if __name__ == "__main__":
    raise SystemExit(main())
