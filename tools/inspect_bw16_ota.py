#!/usr/bin/env python3
"""Inspect a BW16 OTA package, compare it with a flash read, or wrap an Ameba-D build."""

import argparse
import hashlib
import json
from pathlib import Path
import struct


HEADER = struct.Struct("<II4sIIIII")
MAX_FILE_SIZE = 16 * 1024 * 1024
APPLICATION_PREFIX = b"81958711"


def read_local(path):
    if not path.is_file():
        raise ValueError(f"{path} must be a regular file")
    with path.open("rb") as stream:
        data = stream.read(MAX_FILE_SIZE + 1)
    if len(data) > MAX_FILE_SIZE:
        raise ValueError(f"{path} exceeds the offline inspection limit")
    return data


def inspect(package):
    if len(package) < HEADER.size:
        raise ValueError("Incomplete BW16 OTA header")
    version, count, tag, header_size, checksum, size, offset, target = HEADER.unpack_from(package)
    if (count, tag, header_size, offset) != (1, b"OTA1", 24, HEADER.size):
        raise ValueError("Unsupported header. Expected the AiXun single-image BW16 OTA layout")
    if size != len(package) - offset or size < 32:
        raise ValueError("BW16 OTA payload length does not match the file")
    payload = package[offset:]
    if not payload.startswith(APPLICATION_PREFIX):
        raise ValueError("Ameba-D application prefix is missing")
    if (sum(payload) & 0xFFFFFFFF) != checksum:
        raise ValueError("BW16 OTA payload checksum mismatch")
    return payload, {
        "format": "ameba-d-ota1",
        "package_sha256": hashlib.sha256(package).hexdigest(),
        "header_version_word": f"0x{version:08x}",
        "header_target_word": f"0x{target:08x}",
        "payload_offset": offset,
        "payload_bytes": size,
        "payload_sum32": f"0x{checksum:08x}",
        "payload_sha256": hashlib.sha256(payload).hexdigest(),
    }


def wrap(payload):
    if not 32 <= len(payload) <= MAX_FILE_SIZE - HEADER.size or not payload.startswith(APPLICATION_PREFIX):
        raise ValueError("Expected the unwrapped Realtek km0_km4_image2.bin application")
    return HEADER.pack(
        0xFFFFFFFF, 1, b"OTA1", 24, sum(payload) & 0xFFFFFFFF,
        len(payload), HEADER.size, 0xFFFFFFFF,
    ) + payload


def compare(payload, flash):
    offsets = []
    start = 0
    while (offset := flash.find(payload, start)) != -1:
        offsets.append(offset)
        start = offset + 1
    return {"read_bytes": len(flash), "exact_payload_offsets": offsets}


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("input", type=Path)
    mode = parser.add_mutually_exclusive_group()
    mode.add_argument("--flash-read", type=Path, help="Optional private local full-flash read")
    mode.add_argument("--wrap-output", type=Path, help="Wrap an unmodified km0_km4_image2.bin into a new OTA file")
    args = parser.parse_args()
    try:
        data = read_local(args.input)
        package = wrap(data) if args.wrap_output is not None else data
        payload, report = inspect(package)
        if args.wrap_output is not None:
            with args.wrap_output.open("xb") as output:
                output.write(package)
        if args.flash_read is not None:
            report["flash_comparison"] = compare(payload, read_local(args.flash_read))
    except (OSError, ValueError) as exc:
        parser.exit(1, f"{exc}\n")
    print(json.dumps(report, indent=2))


if __name__ == "__main__":
    main()
