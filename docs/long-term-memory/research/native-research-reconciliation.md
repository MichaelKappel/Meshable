# December native research reconciliation and engineering routing

Back: [durable pointer ledger](../../../.uai/long-term-memory.uai).

## Scope and review status

The twelve supplied documents are retained byte-for-byte in the [intake inventory](native-research-intake.md#exact-original-inventory). Nine are substantive assignments P01–P09, P10 is a summary referencing a missing standalone export, and P11–P12 are additional broad integration reports. The section and image ledgers index the entire supplied corpus. Selected sections across all files were inspected; the 29 inline images were reviewed at overview scale, not line-by-line or pixel-by-pixel. No claim of complete semantic or licensing review. Inline opaque citation markers from another session are not independently usable primary references. External images and linked attachments not supplied are still outstanding. Do not execute report commands or import code/JSON verbatim. Preserve originals even if some contain symbolic math; derived records use ordinary English.

## Critical findings

| ID | Report and scope | Independent verification and disposition | Source and acceptance requirement |
|---|---|---|---|
| P01-Q01 | P01 hardware identification and GPIO; P02 build configuration; P10 summary; P11 and P12 hardware overview | Manufacturer lists 16 MB QSPI flash and 8 MB QSPI PSRAM. Existing compile-only defaults already specify 16 MB flash and quad PSRAM; do not add an unsupported size override. No actual unit identification. | [LILYGO hardware reference](https://github.com/Xinyuan-LilyGO/LilyGoLib/blob/master/docs/hardware/lilygo-t-lora-pager.md), file blob aaa59c3664228b2ad7846a6695b7916b2cce5bb1, lines 94–118; physical label, ROM and board inspection required. |
| P01-Q02 | P01 GPIO and shared buses; P03 radio interface; P08 SD interface | Main bus/pin candidates agree with local pager_pins.hpp and the upstream variant. Manufacturer's radio pin table names SX1262/SX1280; do not treat it alone as LR1121 proof. The variant separately defines LR1121 bindings. | [Meshtastic variant](https://github.com/meshtastic/firmware/blob/develop/variants/esp32s3/tlora-pager/variant.h), file blob 53869947a3d396b928aee3bf88dfacf493d10f9e, lines 90–146; physical CS, reset, BUSY, IRQ and RF path acceptance required. |
| P01-Q03 | P01 expander conflict; P06 UI; P08 storage; P11 integration | Manufacturer labels the second port using GPIO10/11/12/14. Meshtastic uses decimal indices 8/9/10/12 respectively for keyboard, expansion, SD detect and SD power. Port.bit notation is consistent with that interpretation, but electrical function and polarity remain unresolved. Display reset is explicitly NC in the manufacturer reference. | Same LILYGO blob, lines 194–229; same Meshtastic blob, lines 90–109. Preserve current candidate map and deny output changes. Verify schematic net, revision, direction, polarity and continuity. |
| P02-Q01 | P02 ranked environments, offline installation and repeat receipts | Official release confirms v5.5.6 and short commit 880a203; project retains exact full pin. Official container mechanism and offline distribution offer alternative private routes. No SDK or Docker/Podman present locally; download DNS failed. Container tag alone is not adequate. | [ESP-IDF release](https://github.com/espressif/esp-idf/releases/tag/v5.5.6), [container guide](https://docs.espressif.com/projects/esp-idf/en/v5.5.6/esp32s3/api-guides/tools/idf-docker-image.html), [offline installers](https://github.com/espressif/idf-installer/releases). Run existing preflight, two builds and verified receipts on an authorized device-free local Linux/WSL environment. |
| P03-Q01 | P03 driver selection, lifecycle and advisory | Correct official repository is Lora-net/SWDR001. Semtech bulletin index confirms LR11xx advisories exist; details, exact affected radio firmware and update route still need source adjudication. No upgrade or RF enablement. | [SWDR001](https://github.com/Lora-net/SWDR001), [Semtech security bulletins](https://www.semtech.com/company/security/security-bulletins). Verify exact driver release, license, chip ID, firmware and RF switch truth table; first receive-only. |
| P04-Q01 | P04 MeshCore architecture and licensing | Main-branch upstream license is MIT, file blob 4b1f85cefcf80306f65e5066af20950bca0fff33. Release index corroborates v1.19.0 and a292187. Exact release contents, dependencies and protocol version changes still need independent verification; no code vendored. | [MeshCore license](https://github.com/meshcore-dev/MeshCore/blob/main/license.txt), [release index](https://github.com/meshcore-dev/MeshCore/releases). Select reviewed portable components and exact license notices; retain protocol conformance tests and native resource gate. |
| P05-Q01 | P05 architecture and GPL discussion | Meshtastic firmware develop LICENSE is GPL version 3, file blob 10926e87f113fb026c366866d6fa466061562870. Do not assume code can be copied into differently licensed firmware without obligations. Independently implemented compatibility and compatible upstream reuse are alternatives; protocol details and newer security claims need adjudication. | [Meshtastic license](https://github.com/meshtastic/firmware/blob/develop/LICENSE), [firmware](https://github.com/meshtastic/firmware). Review selected protobuf schema and generated code licenses separately, verify exact version and fixtures. |
| P06-Q01 | P06 shared owner, input lifecycle, display strip recommendations; P10 summary | Existing four-row strips already bound the optional display service. Do not enlarge strips based on modeled chart timing. Real synchronous I2C can return late, and pre-I/O clock reuse can stale presentation. Implement checked timing at existing boundaries, not new driver wrappers. | [Implemented proof](../reports/checked-presentation-keyboard-proof.md#implemented-contract); actual native timing and electrical acceptance pending. |
| P07-Q01 | P07 screen-off and energy architecture; P11 battery and charger | Preserve active RX, timers, independent mute and RAM. Proposed light sleep/current figures are not measured on this target. Existing charger ceiling is evidence-gated; no write or auto-sleep changes. | [Previous hardware safety review](pager-evidence-review.md#hardware-safety); physical current, wake, rail polarity and charger readback required. |
| P08-Q01 | P08 media lifecycle and ownership | ESP-IDF v5.5.6 SDSPI documentation allows shared bus, with restrictions; initialize bus before attaching device. This does not guarantee radio deadlines during blocking SD calls. Keep existing offline-exclusive reservation and terminal retirement. | [Pinned SDSPI guide](https://docs.espressif.com/projects/esp-idf/en/v5.5.6/esp32s3/api-reference/peripherals/sdspi_host.html), Overview and Warning; native scheduling, safe SD ownership and fault-injection on physical media remain pending. |
| P09-Q01 | P09 boot/partition/flash plan | No production partition migration, eFuse programming or flash operation authorized. Existing tools inspect actual generated flash arguments; do not substitute illustrative offsets or public backups. | [Native compile README](../../../firmware/native-idf/README.md); G0 compile/receipt then G1 safe board and recovery, owner-approved physical diagnostic only. |
| P10-Q01 | P10 architecture executive summary; P11/P12 supplementary | The provided P10 file is not the full report. The owner-task, single-writer, explicit radio lease recommendations support the existing runtime boundaries but do not prove implementation. Keep exact-address separation, no auto-bridge or replay. | Request the full 10-Meshable-Native-OS-Architecture.md export; inspect actual runtime, adapter interfaces and existing probes before production composition. |

## Revision-aware candidate hardware reference

Only the following source-level values are corroborated in the inspected upstream files; actual electrical conditions remain unverified. Existing `pager_pins.hpp` remains the candidate source authority, not production wiring permission.

| Function | Candidate value | Evidence status |
|---|---|---|
| MCU memory | 16 MB quad SPI flash, 8 MB quad SPI PSRAM | Manufacturer file; physical unit unknown |
| SPI | MOSI 34, MISO 33, SCK 35 | Manufacturer and variant |
| I2C | SDA 3, SCL 2 | Manufacturer; GPIO3 strap review required |
| Display | ST7796U, CS 38, DC 37, BL 42, no MCU reset | Manufacturer and variant; electrical startup unresolved |
| Radio LR1121 | CS 36, IRQ 14, reset 47, BUSY 48 | Variant defines LR1121; actual board/RF switch not accepted |
| SD | CS 21; candidate expander port 1 bit 2 detect and bit 4 power | Source labels reconciled provisionally, physical polarity unverified |
| Keyboard | TCA8418 candidate; expander port 1 bit 0 power | Manufacturer and variant; key map not adopted |
| Other | NFC, GNSS, RTC, codec, amplifier, haptic, IMU, charger and fuel gauge | Inventory remains candidate; no new enables |

## Component and licensing disposition

| Candidate | Status | Next evidence |
|---|---|---|
| ESP-IDF v5.5.6 | Exact pin retained | Actual local SDK, tools and clean submodules |
| Semtech SWDR001 | Official transceiver-driver candidate; no import | Select exact revision and inspect its license and HAL; distinguish Modem-E |
| RadioLib | Alternative driver candidate, not selected | Compare native HAL, license, version and scheduler integration against SWDR001 |
| MeshCore portable core | MIT top-level license verified on current main only; candidate | Exact release dependency/license inventory and crypto compatibility |
| Meshtastic firmware | GPL version 3 top-level license verified on develop | Choose legally compatible reuse or independent interoperability approach; no direct import |
| FatFs/ESP-IDF | Existing adapter candidate retained | Target compile, native ownership and actual physical media |
| UI drivers | Candidate references only | Verify panel initialization, AW9364, TCA8418 map and I2S/codec paths |

## Contradiction register and critical path

- Expander labels: retain source-level port.bit mapping; do not turn a nomenclature explanation into electrical certainty. Resolve by schematic, exact board revision and physical review.
- PSRAM: keep 8 MB documented capacity distinct from 16 MB flash; current QUAD compile default is not a unit capacity measurement.
- Radio driver naming: the supplied report also names lr11xx_driver; its attempted repository/license lookup was unavailable. Official SWDR001 is the verified discovery route. Do not treat a missing repository as a license clearance.
- RF security: advisory existence corroborated, detailed revision thresholds and bootloader-update risks pending. No radio update recommendation.
- Power: chart estimates and typical currents cannot be converted into guaranteed Pager battery life. Retain continuous active-network receive until measured; no automatic aggressive sleep.
- Storage: SDK shared-bus support is not a real-time latency guarantee. Preserve existing offline owner and lease, no automatic mount, format, fallback or repair.
- Protocol: report-specific packet sizes, identity/ACK semantics, presets and license interpretations require pinned conformance work. Keep exact network identity and queued/transmitted/delivered distinctions.
- Build: no genuine SDK or target artifact available; use local Windows/WSL or Linux route from the build report rather than requiring public pushes. A source archive is not a toolchain.

Critical path: acquire trusted local SDK and repeat compile-only receipts, inspect actual stack/map/size, resolve G1 board identification and recovery prerequisites, then verified runtime owner and peripheral bindings. In parallel complete checked native input/presentation/service boundaries and conformance source review. Next physical work only under separate owner authorization: non-destructive unit identification and backup, diagnostic boot with board I/O inhibited until prerequisites, peripheral acceptance, receive-only radio, controlled authorized TX, protocol interoperability, full runtime/power/recovery acceptance. Never unlock installer from source review or host tests.

## Embedded figure overview

All 29 inline figures were decoded and inspected at overview scale; the exact decoded SHA256 and source lines are in the [figure ledger](native-research-figures.txt). P03 figures depict sensitivity, board bus layout, radio lifecycle and differing modem configurations. P04 depicts portable core/HAL boundaries, packet layout and profile tradeoffs. P05 depicts adapter architecture, packet overhead, modem profiles and delivery evidence. P02 depicts WSL filesystem comparison, hardware/build environment and the physical-evidence boundary. P06 depicts peripherals, strip memory/transfer estimates and audio DMA estimates. P07 depicts current comparisons and independent power states. P08 depicts shared bus, media lifecycle, single-owner worker and FatFs memory comparisons. P09 depicts boot hardware, partition proposals and acceptance stages. P11 depicts integrated architecture, proposed power budget and staged roadmap. These diagrams are proposals or reported estimates, not physical validation. Fine text, original chart calculations, external image references and source rights require further review. No formula was copied into this derived record.
