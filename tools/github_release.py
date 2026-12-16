#!/usr/bin/env python3
"""Sign P3208S GitHub release assets or automatically stage a verified newer controller image."""

import argparse
import hashlib
import json
import os
from pathlib import Path
import re
import struct
import subprocess
import tempfile
import urllib.error
import urllib.parse
import urllib.request

MODEL = "AIXUN_P3208S"
IMAGE = "p3208s-controller.bin"
MANIFEST = "p3208s-manifest.json"
SIGNATURE = "p3208s-manifest.sig"
RELEASE_HOSTS = {"github.com", "release-assets.githubusercontent.com", "objects.githubusercontent.com"}
BOARD_PATTERN = re.compile(r"[A-Za-z0-9][A-Za-z0-9._-]{0,31}")
REPO_PATTERN = re.compile(r"[A-Za-z0-9][A-Za-z0-9-]{0,38}/[A-Za-z0-9._-]{1,100}")
HASH_PATTERN = re.compile(r"[0-9a-f]{64}")
MAX_IMAGE_SIZE = 16 * 1024 * 1024  # Host download limit. Installation must use the detected board's limit.
MAX_SIGNATURE_SIZE = 512
MAX_BUILD = (1 << 32) - 1


def crc16_modbus(data):
    crc = 0xFFFF
    for byte in data:
        crc ^= byte
        for _ in range(8):
            crc = (crc >> 1) ^ 0xA001 if crc & 1 else crc >> 1
    return crc


def read_limited(stream, limit):
    data = stream.read(limit + 1)
    if len(data) > limit:
        raise ValueError(f"Release asset exceeds the {limit:,}-byte limit")
    return data


def metadata(board, build, image):
    if not BOARD_PATTERN.fullmatch(board) or not 0 < build <= MAX_BUILD:
        raise ValueError("Specify a board compatibility ID and a positive 32-bit build number")
    validate_image(image)
    return {
        "schema": 1, "model": MODEL, "board": board, "build": build, "image": IMAGE,
        "size": len(image), "sha256": hashlib.sha256(image).hexdigest(),
    }


def validate_image(image):
    if not 0x110 <= len(image) <= MAX_IMAGE_SIZE or image[:5] != b"AIXUN":
        raise ValueError("Invalid AiXun controller package")
    model = image[0x20:0x30].rstrip(b"\x00\xff")
    if model != MODEL.encode():
        raise ValueError("Controller package targets a different model")
    size, crc = struct.unpack_from(">IH", image, 0x60)
    if size != len(image) - 0x100 or crc != crc16_modbus(image[0x100:]):
        raise ValueError("Controller package length or CRC mismatch")


def encode(manifest):
    return (json.dumps(manifest, sort_keys=True, separators=(",", ":"), ensure_ascii=True) + "\n").encode()


def authenticate(data, signature, public_key):
    with tempfile.TemporaryDirectory() as directory:
        signature_path = Path(directory) / SIGNATURE
        signature_path.write_bytes(signature)
        result = subprocess.run(
            ["openssl", "dgst", "-sha256", "-verify", str(public_key), "-signature", str(signature_path)],
            input=data, capture_output=True, check=False,
        )
    if result.returncode:
        raise ValueError("GitHub release manifest signature failed verification")

    manifest = json.loads(data)
    fields = {"schema", "model", "board", "build", "image", "size", "sha256"}
    if not isinstance(manifest, dict) or manifest.keys() != fields or encode(manifest) != data:
        raise ValueError("Invalid or non-canonical manifest")
    if (type(manifest["schema"]) is not int or manifest["schema"] != 1 or manifest["model"] != MODEL
            or manifest["image"] != IMAGE):
        raise ValueError("Manifest targets a different product or format")
    if (not isinstance(manifest["board"], str) or not BOARD_PATTERN.fullmatch(manifest["board"])
            or type(manifest["build"]) is not int or not 0 < manifest["build"] <= MAX_BUILD
            or type(manifest["size"]) is not int or not 0x110 <= manifest["size"] <= MAX_IMAGE_SIZE
            or not isinstance(manifest["sha256"], str) or not HASH_PATTERN.fullmatch(manifest["sha256"])):
        raise ValueError("Invalid board, build, length, or SHA-256 in manifest")
    return manifest


class GitHubRedirects(urllib.request.HTTPRedirectHandler):
    def redirect_request(self, req, fp, code, msg, headers, newurl):
        url = urllib.parse.urlsplit(newurl)
        if url.scheme != "https" or url.hostname not in RELEASE_HOSTS or url.port not in (None, 443):
            raise ValueError("GitHub release redirected outside the HTTPS asset hosts")
        return super().redirect_request(req, fp, code, msg, headers, newurl)


def github_fetch(repo):
    if not REPO_PATTERN.fullmatch(repo) or repo.split("/")[1] in (".", ".."):
        raise ValueError("GitHub target must be an owner/repository name")
    root = f"https://github.com/{repo}/releases/latest/download/"
    opener = urllib.request.build_opener(GitHubRedirects())

    def fetch(name, limit):
        request = urllib.request.Request(root + name, headers={"User-Agent": "P3208S-Firmware-Staging/1"})
        with opener.open(request, timeout=15) as response:
            return read_limited(response, limit)

    return fetch


def stage(fetch, board, installed_build, key, destination):
    if not BOARD_PATTERN.fullmatch(board) or not 0 <= installed_build <= MAX_BUILD:
        raise ValueError("Invalid connected-board ID or installed build")
    manifest = authenticate(fetch(MANIFEST, 2048), fetch(SIGNATURE, MAX_SIGNATURE_SIZE), key)
    if manifest["board"] != board:
        raise ValueError("Release is signed for a different board")
    if manifest["build"] <= installed_build:
        return None
    image = fetch(IMAGE, manifest["size"])
    if metadata(board, manifest["build"], image) != manifest:
        raise ValueError("Controller image failed manifest verification")
    # A second release check never overwrites an existing file.
    path = Path(destination) / f"P3208S-{board}-{manifest['build']}.bin"
    with tempfile.NamedTemporaryFile(dir=destination) as stream:
        stream.write(image)
        stream.flush()
        try:
            os.link(stream.name, path)
        except FileExistsError:
            if path.is_symlink():
                raise
            with path.open("rb") as existing:
                if read_limited(existing, len(image)) != image:
                    raise
    return path


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    commands = parser.add_subparsers(dest="command", required=True)
    pack = commands.add_parser("pack", help="create local release assets with an explicit signing key")
    pack.add_argument("image", type=Path)
    pack.add_argument("directory", type=Path)
    pack.add_argument("--board", required=True)
    pack.add_argument("--build", required=True, type=int)
    pack.add_argument("--private-key", required=True, type=Path)
    check = commands.add_parser("check", help="download a newer signed controller to a local directory")
    check.add_argument("repo")
    check.add_argument("directory", type=Path)
    check.add_argument("--board", required=True)
    check.add_argument("--installed-build", required=True, type=int)
    check.add_argument("--public-key", required=True, type=Path)
    args = parser.parse_args()
    try:
        if args.command == "pack":
            with args.image.open("rb") as stream:
                image = read_limited(stream, MAX_IMAGE_SIZE)
            manifest = encode(metadata(args.board, args.build, image))
            signature = subprocess.run(
                ["openssl", "dgst", "-sha256", "-sign", str(args.private_key)],
                input=manifest, stdout=subprocess.PIPE, check=True,
            ).stdout
            if not 0 < len(signature) <= MAX_SIGNATURE_SIZE:
                raise ValueError("Signature does not fit the P3208S release format")
            args.directory.mkdir()
            (args.directory / IMAGE).write_bytes(image)
            (args.directory / MANIFEST).write_bytes(manifest)
            (args.directory / SIGNATURE).write_bytes(signature)
            print(args.directory)
        else:
            result = stage(github_fetch(args.repo), args.board, args.installed_build, args.public_key, args.directory)
            print(result or "No newer signed controller build")
    except (ValueError, OSError, subprocess.CalledProcessError) as exc:
        parser.exit(1, f"{exc}\n")


if __name__ == "__main__":
    main()
