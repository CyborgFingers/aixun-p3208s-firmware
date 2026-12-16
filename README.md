# AiXun P3208S firmware

Development repository for the P3208S controller, wired temperature probe, and GitHub-only updates. The exact Wi-Fi module in the bench unit is still being identified. [Radio findings](docs/radio.md)

## Update design

The H312 already checks signed releases from its wireless firmware and asks for confirmation on the gun. The P3208S will use its own release assets, board compatibility ID, and pinned public key. The controller must keep DC output off during installation and restart. The wireless implementation will use GitHub and its HTTPS release-asset hosts for updates, with no AiXun endpoints or background SNTP client. [H312 firmware](https://github.com/CyborgFingers/aixun-h312-firmware)

This repository is private while the hardware path is being verified. The host tool's download command expects publicly readable release assets. Before enabling device updates, choose a release visibility that lets the PSU fetch assets without embedding a GitHub credential in firmware.

## Host release tooling

`tools/github_release.py` takes a verified P3208S image and a private signing key outside the checkout. It emits the controller binary, canonical manifest, and detached signature. The check command verifies a pinned public key and enforces the model, board, build number, image length, SHA-256, and embedded controller CRC before saving a candidate. It only stages a file on the computer.

Use Python 3 and OpenSSL. Substitute the confirmed board ID and tracked build numbers before preparing a release.

```sh
python3 tools/github_release.py pack CONTROLLER.bin NEW_ASSET_DIR \
  --board BOARD_ID --build BUILD_NUMBER --private-key /path/to/signing-key.pem
python3 tools/github_release.py check CyborgFingers/aixun-p3208s-firmware EXISTING_STAGE_DIR \
  --board BOARD_ID --installed-build CURRENT_BUILD --public-key /path/to/public-key.pem
```
