# AiXun P3208S firmware

Development repository for the P3208S controller, wired temperature probe, and GitHub-only updates. The bench unit reports a BW16 radio running firmware V1.08. [Radio findings](docs/radio.md)

## Update design

The H312 already checks signed releases from its wireless firmware and asks for confirmation on the gun. The P3208S will use its own release assets, board compatibility ID, and pinned public key. The controller must keep DC output off during installation and restart. The wireless implementation will use GitHub and its HTTPS release-asset hosts for updates, with no AiXun endpoints or background SNTP client. [H312 firmware](https://github.com/CyborgFingers/aixun-h312-firmware)

GitHub Releases in this public repository will serve signed update assets without a login once a release is published. Radio development targets the Realtek Ameba-D BW16 family. The board-specific stock image, flash layout, and installation path remain under investigation.

`tools/inspect_bw16_ota.py` checks the vendor OTA package locally and can locate its exact payload in a private stock radio flash read. See the [radio findings](docs/radio.md#confirmed-on-the-bench-unit) for usage and hardware evidence.

## Host release tooling

`tools/github_release.py` takes a verified P3208S image and a private signing key outside the checkout. It emits the controller binary, canonical manifest, and detached signature. The check command verifies a pinned public key and enforces the model, board, build number, image length, SHA-256, and embedded controller CRC before saving a candidate. It only stages a file on the computer.

Use Python 3 and OpenSSL. Substitute the confirmed board ID and tracked build numbers before preparing a release.

```sh
python3 tools/github_release.py pack CONTROLLER.bin NEW_ASSET_DIR \
  --board BOARD_ID --build BUILD_NUMBER --private-key /path/to/signing-key.pem
python3 tools/github_release.py check CyborgFingers/aixun-p3208s-firmware EXISTING_STAGE_DIR \
  --board BOARD_ID --installed-build CURRENT_BUILD --public-key /path/to/public-key.pem
```

## Signed BW16 radio packages

Use `--target bw16` with either command for a verified single-image Ameba-D OTA package. The radio uses its own asset names and build counter. Use the measured board compatibility ID and a radio build number. `pack` creates the assets locally and `check` validates and stages them. The default controller commands and assets retain their original format.

```sh
python3 tools/inspect_bw16_ota.py km0_km4_image2.bin --wrap-output BW16_OTA.bin
python3 tools/github_release.py pack BW16_OTA.bin NEW_ASSET_DIR \
  --target bw16 --board BOARD_ID --build RADIO_BUILD --private-key /path/to/signing-key.pem
python3 tools/github_release.py check CyborgFingers/aixun-p3208s-firmware EXISTING_STAGE_DIR \
  --target bw16 --board BOARD_ID --installed-build CURRENT_RADIO_BUILD --public-key /path/to/public-key.pem
```

`radio/bw16_github.cpp` fetches the three radio assets anonymously from this repository. It follows HTTPS redirects to GitHub's release asset hosts, verifies the signed manifest before requesting the binary, and checks the SHA-256 of both the download stream and an independent read from scratch storage before sealing it. The scratch sink must remain separate from bootable firmware and discard partial downloads. The radio application calls `downloadBw16Release` with its release public key, board ID, installed radio build and measured slot capacity.

`radio/bw16_ameba_https.cpp` provides the Ameba-D TLS adapter. Supply trusted root certificates, authenticated UTC and a cryptographic RNG from the radio application. The adapter verifies the hostname, certificate chain and certificate dates. It does not obtain time from a network service. SDK DNS and TCP connection establishment use the SDK's timeouts, with additional idle and session limits during TLS and HTTP I/O.

The downloader passed host tests with signed fixtures and linked on Realtek AmebaD 3.1.7 for the RTL8720DN. The H312 release served the expected redirect chain and length-delimited body in an anonymous Mac check. The P3208S release URL currently returns HTTP 404. Controller integration, scratch storage on the finished board, radio flash installation and a live TLS test remain open.
