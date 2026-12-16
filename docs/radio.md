# P3208S radio identification

## Confirmed on the bench unit

With the PSU isolated from its saved networks, a temporary controller diagnostic enabled the radio for up to ten seconds and permitted the two read-only identity queries. The live responses were **`BW16`** for the module class and **`1.08`** for the radio firmware. Realtek identifies BW16 as based on the **RTL8720DN**. The radio identification does not supply the carrier revision, boot-pad wiring, or flash layout. The generic AiXun BW16 V1.08 file matches the reported version and still needs verification as a backup for this board. [Realtek BW16 documentation](https://www.amebaiot.com.cn/en/amebad-bw16-arduino-getting-started/)

The Mac serial driver intermittently delivered no application data although the USB device appeared. Using the same rear cable and the FTDI-style bulk endpoints directly recovered main-controller identity and the radio results. The previous Home UI controller image was restored with all blocks acknowledged and verified to answer after a full power and USB disconnect. The stock radio image was left in place.

The AiXun CDN candidate `BW16_1.08.bin` is 1,007,648 bytes with SHA-256 `7ca242896c601bf853015b7e04ed78650477dfad32e3ae08cde8cdd4d5bc2023`. It is an OTA package. It still needs comparison against a revision-matched factory image or a verified read of the radio flash before it can serve as a recovery backup. [Vendor OTA candidate](https://aixun-file.oss-cn-shenzhen.aliyuncs.com/config/20260920094422/BW16_1.08.bin)

## Evidence before the live check

| Evidence | Finding |
| --- | --- |
| P3208S manual and AiXun product material | Confirm Wi-Fi and Bluetooth capabilities. A radio part number is absent from the material reviewed. |
| Pinned V1.04 controller package | Uses the board's USART1 wireless link at 115200 baud. The application accepts separate radio version and module-class queries. The package contains main-controller firmware. |
| AiXun Platform 1.19.1.0 | Reads the reported module class and compares it against `ESP32C3` and `BW16` in shared code. Both labels are supported families, and the P3208S catalogue entry alone does not select one. |
| AiXun generic BW16 V1.08 package | Contains the older `P3208` model prefix. Compatibility with a P3208S board remains unverified. |

The code evidence comes from the native `AiXUN.exe` shipped in Platform 1.19.1.0. The family comparisons are at `0x0092E70F` and `0x0092E769` in one path, and `0x00B8442A` and `0x00B844A2` in another. The updater's P3208S record enables Wi-Fi and names the controller image separately from the module class.

The TCP device handler checks for a P3208S/P3208 model earlier in the code at `0x00B83D3B`. It also parses the separate module-class property tagged `0x5C` at `0x00B843C5`; that property's value controls the family comparisons. A different, legacy update branch at `0x00B8584F` checks an April 2023 build timestamp before selecting `JCID_ESP32C3_1.00.bin`. The other filename in that branch is `JCID_P3208_1.00.bin`. Neither name establishes a P3208S radio match. The compiled HTTP asset URL for the generic ESP32-C3 image returned 404 during the lookup.

## Firmware catalog cross-check

The public mirror lists 24 P3208S entries and 15 generic BW16 releases. The latest P3208S V1.04 entry resolves to the same 801,024-byte controller package used in the bench analysis. Its SHA-256 is `3677303c11d73a133dd06abbd1bf8e16ae11ac30d71c4c2528f06f7328a24e3d`.

All 15 BW16 packages were retrieved from AiXun's CDN and inspected offline. Every package begins with a Realtek-style `OTA1` header marker at offset 8. BW16 V1.01 through V1.08 contain the older `P3208_` model prefix. No package yielded a `P3208S` literal in ASCII or UTF-16. The BW16 V1.00 changelog describes triggering the radio's OTA process over UART. These files establish a generic BW16 update mechanism. Compatibility with a P3208S revision is still unknown. [Public firmware catalog](https://aixun-updates.github.io/) · [BW16 V1.00 package](https://aixun-file.oss-cn-shenzhen.aliyuncs.com/config/20240228194516/BW16_1.00.bin)

The Windows client also contains a separate config-file catalogue query that passes a filename and session token. An unauthenticated HTTPS lookup using the known P3208S controller filename was refused at connection time. No unit serial number or credentials were sent.

## Radio programming paths

The Windows client's legacy `send_upgrade_commands` routine at `0x00B859A0` includes a firmware URL and version data in a command, then sends it through its connected TCP socket (`0x00B85BD1` and `0x00B856EC`). This path requires a running wireless application. Whether the P3208S radio accepts this update command or a custom image remains unverified.

The stock V1.04 main controller has an application-level radio bridge over rear USB. Its USB handler forwards the `JC_to_esp32:` payload to the radio UART at 115200 baud. The radio receiver at `0x08040C2C` checks AiXun length and CRC fields, then wraps the accepted reply in `JC_from_esp32:`. Emulation passed a benign module-class request and reply through these handlers and confirmed that a synthetic ESP32-C3 ROM sync reply produced no USB response. The ROM uses SLIP in both directions, so the stock bridge cannot act as a transparent `esptool` connection. [ESP32-C3 ROM serial protocol](https://docs.espressif.com/projects/esptool/en/latest/esp32c3/advanced-topics/serial-protocol.html)

Stock initialization at `0x08040AC8` clears and then sets controller GPIO PA15. The radio toggle at `0x080409F4` also controls PA15. This establishes a controller-side radio enable/reset signal. The reviewed code does not establish control over a separate radio boot strap or reveal which pad carries it. The rear USB loader identified as `JC_boot` V0.06 on the bench is the main-controller loader.

To select a radio firmware target, match the radio class and installed wireless version to the exact board revision and module marking or a revision-matched vendor service document. Verify UART, radio reset/enable, flash size, and the stock radio backup for that revision. The present offline controller build holds the radio in reset during application runtime. USB probing and firmware installation are paused on the bench unit.

Both candidate families support a hardware download mode. Espressif documents reset-time strapping for the ESP32-C3. Realtek documents a separate UART download mode for the BW16/RTL8720DN, with upload wiring that varies by carrier board. No revision-matched P3208S schematic, module photo, or pad map was found in the public sources reviewed. The H312 procedure applies to the H312 board. Leave unknown P3208S pads alone until the module and board wiring are identified.

A hardware revision or a “Contains FCC ID” identifier on the exterior label may let us locate the module's certification photographs without opening the unit. If the label gives no radio identifier, ask AiXun for the module part number, revision-matched radio image and checksum, and the service pad map for that board.

- [AiXun P3208S manual listing](https://www.aixuntech.cn/download/)
- [AiXun Platform download](https://www.aixun.com/download/)
- [AiXun P3208S product overview](https://www.youtube.com/watch?v=KFhyYdL4dOI)
- [Generic BW16 V1.08 package](https://aixun-file.oss-cn-shenzhen.aliyuncs.com/config/20260920094422/BW16_1.08.bin)
- [ESP32-C3 boot-mode documentation](https://docs.espressif.com/projects/esptool/en/latest/esp32c3/advanced-topics/boot-mode-selection.html)
- [Realtek BW16 reference-board documentation](https://www.amebaiot.com.cn/en/amebad-bw16-arduino-getting-started/)
