#!/usr/bin/env python3
"""Inspect rabbitOS v0.8.293 locally. Only derived board metadata goes to stdout."""
import argparse
import hashlib
import json
import struct
import subprocess
import sys
import tempfile
import zipfile
import zlib
from pathlib import Path

PREFIX = "rabbit_OS_v0.8.293_20250516110545/"
IMAGES = {
    "boot.img": (33554432, "0480ffab24e208ca20e761ebc07c15c0992ee3c91a3f55377731fdec532ae30f"),
    "dtbo.img": (8388608, "de91deb66ca18aada0e3fd1ad3766cc7d3e96c578cd02c35e9d88bffa815be2e"),
}


def read_image(archive, name):
    size, digest = IMAGES[name]
    entry = archive.getinfo(PREFIX + name)
    if entry.file_size != size:
        raise ValueError(f"unexpected {name} size for v0.8.293")
    data = archive.read(entry)
    if hashlib.sha256(data).hexdigest() != digest:
        raise ValueError(f"{name} differs from the inspected v0.8.293 release")
    return data


def table_entry(table):
    magic, total, header, stride, count, entries, _, version = struct.unpack_from(">8I", table)
    if (magic, header, stride, count, version) != (0xD7B7AB1E, 32, 32, 1, 0):
        raise ValueError("expected the R1 single-entry Android DT table")
    size, offset = struct.unpack_from(">II", table, entries)
    if offset + size > total or total > len(table):
        raise ValueError("DT table entry exceeds container")
    blob = table[offset:offset + size]
    if struct.unpack_from(">II", blob) != (0xD00DFEED, size):
        raise ValueError("invalid FDT entry")
    return blob


def arm64_kernel_metadata(payload):
    # This payload comes from the digest-checked release image.
    image = zlib.decompress(payload, wbits=31)
    if image[56:60] != b"ARM\x64":
        raise ValueError("expected the Linux arm64 Image header")
    offset, memory_bytes, flags = struct.unpack_from("<3Q", image, 8)
    begin = image.index(b"IKCFG_ST") + 8
    end = image.index(b"IKCFG_ED", begin)
    config = zlib.decompress(image[begin:end], wbits=31).decode()
    keys = {"CONFIG_CUSTOM_KERNEL_LCM", "CONFIG_TOUCHSCREEN_MTK_GT1151", "CONFIG_OCH1970",
            "CONFIG_STEP_MOTOR_MS35774", "CONFIG_SERIAL_8250_MT6577"}
    selected = dict(line.split("=", 1) for line in config.splitlines()
                    if line.partition("=")[0] in keys)
    return {"format": "gzip-linux-arm64-Image", "uncompressed_bytes": len(image),
            "text_offset": hex(offset), "image_size": memory_bytes, "flags": hex(flags),
            "selected_config": selected}


def unpack_stock(archive_path, work):
    with zipfile.ZipFile(archive_path) as archive:
        boot = read_image(archive, "boot.img")
        overlay = read_image(archive, "dtbo.img")
    kernel, kernel_address, ramdisk, _, second, _, _, page, version = struct.unpack_from("<9I", boot, 8)
    recovery, _, header, dt_size = struct.unpack_from("<IQII", boot, 1632)
    if boot[:8] != b"ANDROID!" or (version, page, header, recovery) != (2, 2048, 1660, 0):
        raise ValueError("unexpected stock boot header")
    start = page + sum((size + page - 1) // page * page for size in (kernel, ramdisk, second))
    base_path, overlay_path, merged = (work / name for name in ("base.dtb", "board.dtbo", "merged.dtb"))
    base_path.write_bytes(table_entry(boot[start:start + dt_size]))
    overlay_path.write_bytes(table_entry(overlay))
    subprocess.run(["fdtoverlay", "-i", base_path, "-o", merged, overlay_path], check=True)
    return merged, {"version": version, "page_size": page, "dt_table_offset": start,
                    "dt_table_bytes": dt_size, "kernel_bytes": kernel, "ramdisk_bytes": ramdisk,
                    "stock_kernel_load_address": hex(kernel_address),
                    "stock_kernel": arm64_kernel_metadata(boot[page:page + kernel])}


def header_reservations(path):
    # The flattened tree can reserve ranges independently of /reserved-memory.
    with path.open("rb") as stream:
        magic, total, _, _, offset = struct.unpack(">5I", stream.read(20))
        if magic != 0xD00DFEED or offset < 40 or offset % 8:
            raise ValueError("invalid FDT reservation block offset")
        stream.seek(offset)
        ranges = []
        while stream.tell() + 16 <= total:
            address, size = struct.unpack(">QQ", stream.read(16))
            if (address, size) == (0, 0):
                return ranges
            ranges.append({"address": hex(address), "size": hex(size)})
    raise ValueError("unterminated FDT reservation block")


def inspect_tree(path):
    def query(*args):
        return subprocess.check_output(["fdtget", *args], text=True).strip()

    def children(node):
        return query("-l", path, node).splitlines()

    def properties(node, fields):
        available = query("-p", path, node).splitlines()
        return {field: query("-t", kind, path, node, field)
                for field, kind in fields.items() if field in available}

    roots = children("/")
    identity = properties("/", {"compatible": "s", "model": "s", "#address-cells": "u", "#size-cells": "u"})
    if "mediatek,mt6765" not in identity.get("compatible", "").lower().split():
        raise ValueError("expected an MT6765 device tree")
    memory = {}
    devices = {}
    reg_fields = {"reg": "x", "size": "x", "alignment": "x", "alloc-ranges": "x",
                  "alloc-range": "x", "status": "s", "no-map": "x", "reusable": "x"}
    bootargs = properties("/chosen", {"bootargs": "s"}) if "chosen" in roots else {}
    for name in roots:
        if name.split("@")[0] == "memory":
            memory[name] = properties("/" + name, {"reg": "x"})
        if name.startswith(("serial@", "interrupt-controller@")) or name in ("timer", "psci", "touch"):
            devices[name] = properties("/" + name, {"compatible": "s", "reg": "x", "status": "s",
                                       "interrupts": "x", "clock-frequency": "u",
                                       "method": "s", "tpd-resolution": "u"})
    reserved = {name: properties("/reserved-memory/" + name, reg_fields)
                for name in children("/reserved-memory")} if "reserved-memory" in roots else {}
    return {"root": identity, "memory": memory, "reserved_nodes": reserved, "devices": devices,
            "header_reservations": header_reservations(path),
            "console_arguments": [s for s in bootargs.get("bootargs", "").split() if s.startswith("console=")]}


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("stock_zip", type=Path, help="official v0.8.293 release ZIP")
    parser.add_argument("--live-dtb", type=Path, help="optional local DTB captured from a running R1")
    args = parser.parse_args()
    with tempfile.TemporaryDirectory() as temp:
        merged, header = unpack_stock(args.stock_zip, Path(temp))
        report = {"release": "v0.8.293", "boot_header": header, "stock_tree": inspect_tree(merged)}
        if args.live_dtb is not None:
            report["supplied_tree"] = inspect_tree(args.live_dtb)
        print(json.dumps(report, indent=2, sort_keys=True))


if __name__ == "__main__":
    try:
        main()
    except (OSError, ValueError, KeyError, struct.error, zlib.error, zipfile.BadZipFile, subprocess.CalledProcessError) as exc:
        sys.exit(f"R1 inspection failed: {exc}")
