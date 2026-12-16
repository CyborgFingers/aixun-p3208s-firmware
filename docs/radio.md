# P3208S radio identification

| Evidence | Finding |
| --- | --- |
| P3208S manual and AiXun product material | Confirm Wi-Fi and Bluetooth capabilities. A radio part number is absent from the material reviewed. |
| Pinned V1.04 controller package | Uses the board's USART1 wireless link at 115200 baud. The application accepts separate radio version and module-class queries. The package contains main-controller firmware. |
| AiXun Platform 1.19.1.0 | Reads the reported module class and compares it against `ESP32C3` and `BW16` in shared code. Both labels are supported families, and the P3208S catalogue entry alone does not select one. |
| AiXun generic BW16 V1.08 package | Contains the older `P3208` model prefix. Compatibility with a P3208S board remains unverified. |

The code evidence comes from the native `AiXUN.exe` shipped in Platform 1.19.1.0. The family comparisons are at `0x0092E70F` and `0x0092E769` in one path, and `0x00B8442A` and `0x00B844A2` in another. The updater's P3208S record enables Wi-Fi and names the controller image separately from the module class.

To select a radio firmware target, match the radio class and installed wireless version to the exact board revision and module marking or a revision-matched vendor service document. Verify UART, radio reset/enable, flash size, and the stock radio backup for that revision. The present offline controller build holds the radio in reset during application runtime. USB probing and firmware installation are paused on the bench unit.

Both candidate families support a hardware download mode. Espressif documents reset-time strapping for the ESP32-C3. Realtek documents a separate UART download mode for the BW16/RTL8720DN, with upload wiring that varies by carrier board. No revision-matched P3208S schematic, module photo, or pad map was found in the public sources reviewed. The H312 procedure applies to the H312 board. Leave unknown P3208S pads alone until the module and board wiring are identified.

- [AiXun P3208S manual listing](https://www.aixuntech.cn/download/)
- [AiXun Platform download](https://www.aixun.com/download/)
- [AiXun P3208S product overview](https://www.youtube.com/watch?v=KFhyYdL4dOI)
- [Generic BW16 V1.08 package](https://aixun-file.oss-cn-shenzhen.aliyuncs.com/config/20260920094422/BW16_1.08.bin)
- [ESP32-C3 boot-mode documentation](https://docs.espressif.com/projects/esptool/en/latest/esp32c3/advanced-topics/boot-mode-selection.html)
- [Realtek BW16 reference-board documentation](https://www.amebaiot.com.cn/en/amebad-bw16-arduino-getting-started/)
