# Meshable OS — Native Hardware and Firmware Integration Research

## Executive engineering assessment

The shortest technically sound path to a safely flashable Meshable OS candidate is **not** to re-create the T-LoRa Pager board support from scratch. The public evidence now supports a narrower path: use **ESP-IDF v5.5.6 at the requested commit**, construct a small native board-support layer around the manufacturer’s published hardware definition, port proven initialization behavior from LILYGO’s Pager implementation, use the **exact-device LR1121 MeshCore port** and current Meshtastic Pager support as behavioral references, and place both protocol stacks behind a **single-radio ownership boundary**. MeshCore and Meshtastic should be mutually exclusive radio modes in the first candidate; no simultaneous operation and no automatic bridging should be assumed. citeturn579770search0turn103245search0turn810829search3turn982282search5

The requested ESP-IDF pin is valid: **ESP-IDF v5.5.6 corresponds to commit `880a203ae603d08a94d06aa01e0d6761958e5e9e`**. I found no discrepancy requiring the requested pin to be changed. citeturn579770search0turn103245search0

The public Meshable repository must be treated as a baseline only. At this research snapshot it identifies itself as a **v0.1.113 development handoff**, while the user-supplied unpublished checkpoint is v0.1.120. The public README explicitly says that native target/RF work is not yet demonstrated there: the documented state is largely host/synthetic plus compile-only diagnostic work, and it warns that genuine embedded compilation, a physical radio driver, physical RF receive, production encryption, a physical Pager GUI, a flashable target binary and USB flasher are not yet established in that public checkpoint. citeturn215380view0 Nothing in this report therefore claims knowledge of unpublished v0.1.120 code.

Meshable’s public repository already establishes useful project-memory and publication conventions. `AGENTS.md` instructs agents to read `.uai/startup-packet.uai` and then the records in `.uai/index.uai` in the prescribed order, and treats reviewed `.uai` records as active project memory while keeping credentials, private material and restricted information out of the public tree. citeturn929069view4 The public licensing documents state an intended **GPL-3.0-only** license for project-owned software while preserving third-party terms and explicitly caution that the existing notices are not a complete legal audit. citeturn929069view1turn929069view2

The most important implementation discovery is that there are now **two independent lines of exact or near-exact device evidence**:

| Evidence | What it demonstrates | What it does **not** demonstrate |
|---|---|---|
| LILYGO LilyGoLib / factory firmware | Manufacturer-supported Pager board initialization, Pager radio-revision selection including `Radio-LR1121`, peripheral definitions, official factory-recovery image. citeturn810829search4turn810829search7turn810829search10 | Native ESP-IDF-only implementation; Meshable protocol behavior. |
| `CJvanSoest/meshcore-lilygo-pager-LR1121` | Open-source firmware specifically for the **LILYGO T-LoRa Pager LR1121**, including ST7796 display, TCA8418 keyboard, rotary input, GPS, battery subsystem, microSD and LR1121; provides PlatformIO build environments and merged/application binaries. citeturn810829search3turn982282search0 | Proof that the same implementation works unchanged under native ESP-IDF or across every hardware revision. |
| Meshtastic current device tree | T-LoRa Pager listed as ESP32-S3/LR1121-supported, current firmware contains LR1121 radio integration, Pager-specific input handling and hardware-model schema. citeturn982282search5turn982282search9turn982282search20 | Proof that every Pager peripheral is fully supported, especially NFC; Meshtastic design material itself records missing NFC support. citeturn982282search12 |

The primary release blocker is therefore no longer “does any firmware work on this device?” The blockers are **exact board-revision identification, reconciliation of conflicting Pager pin documentation, native-IDF porting of the proven initialization behavior, safe LR1121 RF-switch configuration, and physical acceptance testing**.

The reusable research bundle generated with this report contains machine-readable hardware, driver, backlog, source and findings records:

[Download the complete research package](sandbox:/mnt/data/meshable_os_research_package.zip)

The bundle contains `hardware_gpio.csv`, `driver_inventory.csv`, `backlog.csv`, `sources.csv`, `findings.json`, `findings.yaml`, and `README.md`. The findings schema is deliberately named `meshable-public-research-findings/v0-proposed` because the public `.uai` workflow could be established from `AGENTS.md`, but a complete formal `.uai` data schema was not reliably machine-extracted during this research session. citeturn929069view4

## Hardware architecture and proven board initialization

LILYGO documents the Pager as an **ESP32-S3** design with external **16 MB QSPI flash** and **8 MB QSPI PSRAM**, Wi-Fi, a 2.33-inch 480×222 ST7796U display, TCA8418 keyboard, rotary encoder, BHI260AP IMU, PCF85063A RTC, BQ25896 charger, BQ27220 fuel gauge, DRV2605 haptic driver, ES8311 audio codec, GNSS, ST25R3916 NFC and microSD. citeturn349364view1turn810829search4 The official documentation also says the ESP32-S3 uses external rather than integrated flash/PSRAM. citeturn810829search4

The following table is the safest current hardware map. “Confirmed” means supported by current manufacturer documentation. “Provisional” means the public Pager material is generic across radio variants or conflicts with another LILYGO document and must not yet be hard-coded as an immutable Meshable board fact.

| Function | Device / assignment | Evidence status |
|---|---|---|
| CPU | ESP32-S3, dual core, up to 240 MHz | Confirmed by LILYGO. citeturn349364view1 |
| Flash | 16 MB QSPI | Confirmed by LILYGO. citeturn349364view1 |
| PSRAM | 8 MB QSPI | Confirmed by LILYGO. citeturn349364view1turn810829search4 |
| Shared SPI | SCK GPIO35, MOSI GPIO34, MISO GPIO33 | Confirmed. Display, SD, NFC and LoRa share the SPI fabric; LILYGO warns inactive chip selects must remain high. citeturn349364view2turn992945view1 |
| LCD | ST7796U, 480×222, CS GPIO38, DC GPIO37, reset NC | Confirmed. citeturn810829search4turn349364view2 |
| LCD backlight | AW9364 / GPIO42 control in Pager documentation | Confirmed at board-document level; exact brightness programming should be ported from manufacturer implementation rather than guessed. citeturn349364view1turn349364view2 |
| microSD | CS GPIO21; power through XL9555 IO14; detect through XL9555 IO12 | Confirmed by Pager documentation. citeturn349364view2turn294724search4 |
| I²C | SDA GPIO3, SCL GPIO2 | Confirmed shared peripheral bus. citeturn810829search4 |
| TCA8418 keyboard | I²C address 0x34, INT GPIO6 | Confirmed. citeturn810829search4 |
| Keyboard backlight | GPIO46 | Confirmed in newer LilyGoLib hardware documentation. citeturn810829search4 |
| Rotary encoder | A GPIO40, B GPIO41, center GPIO7 | Confirmed. citeturn810829search4 |
| ES8311 codec | I²C 0x18; WS 18, BCK 11, MCLK 10, DOUT 45, DIN 17 | Confirmed by Pager documentation. citeturn349364view2turn810829search4 |
| Speaker amplifier | NS4150B / enable on XL9555 IO1 | Confirmed at board level. citeturn349364view1turn810829search4 |
| DRV2605 haptic | I²C 0x5A, enable XL9555 IO0 | Confirmed. citeturn810829search4 |
| PCF85063A RTC | I²C 0x51 | Confirmed. citeturn810829search4 |
| BQ25896 charger | I²C 0x6B | Confirmed. citeturn810829search4 |
| BQ27220 fuel gauge | I²C 0x55 | Confirmed. citeturn810829search4 |
| BHI260AP | I²C 0x28, interrupt GPIO8 | Confirmed. citeturn810829search4turn349364view2 |
| MIA-M10Q GNSS | ESP pins documented as TX 12, RX 4, PPS 13; XL9555 power IO4, reset IO7 | Confirmed at documentation level; UART direction names should be checked from the ESP point of view before freezing the BSP API. citeturn349364view2turn294724search4 |
| ST25R3916 NFC | CS GPIO39, power XL9555 IO5 | Confirmed. citeturn294724search4 |
| NFC interrupt | Newer documentation indicates GPIO5; older table associates NFC INT with GPIO1 | **Conflict — do not freeze yet.** citeturn294724search4turn349364view2 |
| RTC interrupt | Newer LilyGoLib material associates GPIO1 with RTC interrupt | Likely explains the older NFC/RTC conflict, but must be checked against the exact V1.0 schematic/unit. citeturn294724search4 |
| LoRa power | XL9555 IO3 | Confirmed for Pager radio power rail. citeturn294724search4 |
| LoRa host wiring | CS 36, INT/IRQ 14, reset 47, BUSY 48 | **Provisional for LR1121**: published Pager table is generic and has historically been presented with multiple radio options. Verify against the exact LR1121 board source/schematic and a physical unit before treating it as a permanent HAL contract. citeturn349364view2turn810829search10 |
| BOOT | GPIO0 | Confirmed ROM-download recovery input. citeturn992945view1 |

The manufacturer also publishes an I²C-address inventory: ES8311 `0x18`, XL9555 `0x20`, BHI260AP `0x28`, TCA8418 `0x34`, PCF85063A `0x51`, BQ27220 `0x55`, DRV2605 `0x5A` and BQ25896 `0x6B`. citeturn810829search4 This makes an **I²C discovery/self-test before enabling dependent services** particularly useful: Meshable can compare the observed device set to the expected board profile and refuse unsafe peripheral activation if the hardware identity is inconsistent.

LILYGO’s documented XL9555 power/control mapping is especially important because most “drivers” are not independent of board power state. Current documentation maps IO0 to DRV2605 enable, IO1 to speaker, IO3 to LoRa, IO4 to GNSS, IO5 to NFC, IO8/10 depending documentation revision to keyboard-related control, and IO14 to SD power. citeturn810829search4turn294724search4 Because those expander definitions show documentation drift, Meshable should keep them in a board-revision descriptor rather than scatter literal values through drivers.

The current manufacturer setup explicitly requires selection of the correct **Board Revision → `Radio-LR1121`**; LILYGO warns that SX1262 is the default in its Arduino flow. citeturn810829search10 This is a strong reason to include a compile-time target profile such as `MESHABLE_BOARD_TLORA_PAGER_V1_LR1121` and refuse to bring up the radio unless the profile is explicit.

The exact-device MeshCore fork provides the strongest practical initialization reference currently found. Its public description states support for the LR1121 variant and identifies ESP32-S3/PSRAM, LR1121, ST7796, TCA8418 plus rotary encoder, GPS, BQ25896/BQ27220, XL9555 and microSD. It publishes PlatformIO environments for a standalone companion UI and repeater. citeturn810829search3turn982282search1 That repository is therefore the first codebase to inspect line-by-line when implementing `board_init`, even though its Arduino/PlatformIO infrastructure should not be imported wholesale into a native ESP-IDF architecture.

A manufacturer schematic named **`T-Lora Pager V1.0 SCH 25-06-13.pdf`** is present in LilyGoLib. The GitHub viewer exposed the file and its repository revision but did not yield the raw PDF to the research browser for page-level screenshot analysis. citeturn810829view0turn337678view0 Therefore **no claim in this report is presented as having been visually verified from that schematic PDF**. This is an explicit unresolved evidence gap. Before the LR1121 GPIO table is frozen, download that PDF directly in the engineering workspace, visually compare the LR1121 sheet/net names, and record the schematic file hash and Git commit.

The initialization order I recommend is an engineering inference from the shared buses and power-control topology:

```text
ROM / bootloader
      |
      v
minimal GPIO safe state
  - all SPI CS high
  - radio / SD / NFC / speaker / haptic / GNSS disabled
      |
      v
I2C controller
      |
      +--> XL9555 first
      +--> charger + fuel gauge
      +--> RTC
      +--> keyboard / haptic / codec presence probes
      |
      v
shared SPI bus manager
      |
      +--> SD card enters SPI mode before unrelated shared-bus traffic
      +--> display transport
      +--> NFC only after its exact INT mapping is verified
      +--> LR1121 power + reset + identity read
      |
      v
display / input / audio services
      |
      v
radio owner
      |
      +--> MeshCore adapter OR Meshtastic adapter
```

The special SD ordering is not arbitrary: ESP-IDF’s SDSPI documentation warns that when an SD card shares a bus, other device chip selects must be inactive and the SD card should be initialized into SPI mode before unrelated bus communications. citeturn201070search2turn201070search3

For display acceleration, LILYGO’s own Pager examples use LVGL 9.x and demonstrate a `480 × 20` line buffer with DMA-backed display transfer. citeturn992945view1 That is a useful **starting value**, not a mandatory native-IDF buffer size. In Meshable, an `esp_lcd` SPI panel transport plus a Pager-specific ST7796 initialization table should own the LCD. LVGL should render strips into DMA-capable internal memory; large immutable assets, map metadata and non-DMA UI caches can live in PSRAM. ESP-IDF’s capability allocator distinguishes ordinary/PSRAM allocations from DMA-capable allocations, so “PSRAM available” must not be treated as equivalent to “safe LCD/SPI DMA buffer.” citeturn201070search4

For input, the keyboard should be interrupt-driven from TCA8418 rather than polled at a UI-frame rate. Meshtastic already contains Pager-specific rotary handling, making its state machine a useful reference for detent/bounce behavior. citeturn816283search0 The first hardware acceptance test should verify every keyboard position, encoder clockwise/counter-clockwise detent, center short/long press, keyboard backlight, and wake behavior independently.

## LR1121 radio and protocol integration architecture

Semtech’s LR1121 is a multi-band transceiver covering sub-GHz and 2.4-GHz operation, with distinct power capabilities across bands. citeturn611147search0 Its integration should be split into four layers so protocol stacks never manipulate GPIOs or power rails directly:

```text
+---------------------------------------------+
| Meshable UI / conversations / notifications |
+--------------------+------------------------+
                     |
                protocol API
              +------+------+
              |             |
      +-------v-----+ +-----v----------+
      | MeshCore    | | Meshtastic     |
      | adapter     | | adapter        |
      +-------+-----+ +-----+----------+
              |             |
              +------v------+
                     |
          +----------+-----------+
          | Radio ownership svc  |
          | one active mode only |
          +----------+-----------+
                     |
          +----------v-----------+
          | LR1121 radio driver  |
          | modem/rf parameters  |
          +----------+-----------+
                     |
          +----------v-----------+
          | Pager LR1121 HAL/BSP |
          | SPI/BUSY/IRQ/reset   |
          | power/RF switch      |
          +----------------------+
```

Semtech’s official **SWDR001** is the primary low-level reference driver for LR1110/LR1120/LR1121. Its architecture separates bootloader, register/memory access, system configuration, radio, crypto and ancillary functions, and its HAL expects platform implementations for reset, wakeup, read/write and related transport primitives. citeturn611147search1turn982282search3 The Semtech material also requires the host to wake a sleeping transceiver and wait until it is ready before proceeding with SPI activity. citeturn552265search9

For Meshable, the LR1121 HAL should therefore expose at least:

```c
lr1121_power(bool on);
lr1121_reset(void);
lr1121_wait_busy_clear(timeout);
lr1121_wakeup(void);
lr1121_spi_write(opcode, tx, len);
lr1121_spi_read(opcode, rx, len);
lr1121_irq_read_and_clear(void);
lr1121_set_rf_profile(profile);
lr1121_sleep(retention);
```

No ISR should perform SPI transactions directly. The DIO/IRQ ISR should set an event bit or notify the radio task; the radio task then waits for BUSY semantics, reads/clears IRQ state and advances the protocol state machine.

**Firmware version management is a separate concern from ESP32 flashing.** Semtech maintains LR1121 firmware images separately from the ESP host firmware. The current Semtech updater material has evolved beyond early LR1121 package numbering; the updater changelog includes newer LR1121 transceiver images and bootloader/update support. citeturn611147search4turn611147search6turn982282search27 The first Meshable candidate should therefore **read and log LR1121 firmware identity but never auto-update it**. A radio-firmware update should be a deliberate maintenance operation with an exact Semtech image hash, compatibility check and recovery procedure.

Semtech also offers **Modem-E** tooling, but it is not the shortest path for native MeshCore/Meshtastic packet operation. Modem-E introduces a higher-level modem architecture and its own restrictions around direct-radio access. citeturn611147search2turn982282search23 Meshable needs deterministic control over LoRa packet parameters and protocol scheduling, so the direct transceiver firmware plus SWDR001 or an appropriately constrained RadioLib layer is the more natural fit.

RadioLib is highly valuable as an accelerator. MeshCore’s published PlatformIO configuration pins RadioLib at commit **`6d8934836678d8894e3d556550475b37dce3e2b6`**, giving Meshable a concrete, known MeshCore-side reference rather than “whatever RadioLib is latest.” citeturn644026search3 LILYGO’s LR1121 examples also demonstrate RF-switch table configuration and explicit TCXO configuration for LR11xx-family hardware. citeturn982282search17 Those examples are **not Pager-specific proof**, however; the Pager’s exact RF-switch/TCXO wiring must be taken from its LR1121 board implementation or schematic, not copied from another LILYGO LR1121 product.

The bring-up sequence should be deliberately conservative:

1. Enable the Pager’s LoRa power rail through XL9555.
2. Assert/deassert reset according to the proven Pager implementation.
3. Initialize SPI with all other shared-bus chip selects high.
4. Confirm BUSY becomes usable.
5. Issue a read-only LR1121 system/version command.
6. Read current IRQ/reset status.
7. Apply only the exact Pager TCXO/RF-switch configuration supported by the board source/schematic.
8. Enter standby.
9. Configure legal receive parameters and demonstrate RX before any TX.
10. Only after RX is stable, perform controlled low-power TX under the region configured by Meshable.

MeshCore’s packet format is compact and materially different from Meshtastic. Current MeshCore documentation describes a v1 header whose bits encode route type, payload type and version, with path information and constrained packet payloads; its payload documentation describes node advertisements and encrypted group datagrams separately. citeturn644026search5turn644026search6 Upstream MeshCore is MIT licensed, as is the exact Pager LR1121 fork. citeturn644026search4turn982282search0

Meshtastic is structurally different. The firmware repository currently contains explicit `LR1121Interface` integration, and its hardware documentation lists the T-LoRa Pager as an ESP32-S3/LR1121 supported target. citeturn982282search5turn982282search9 Its canonical protobuf schemas live separately in the protobuf repository, including the `T_LORA_PAGER` hardware model. citeturn982282search20 Current Meshtastic documentation describes channel encryption based on AES-CTR for legacy channel traffic, newer AES-CCM authenticated encryption capabilities, and distinct direct-message cryptographic behavior; the over-air header remains separate from the encrypted protobuf payload. citeturn240733search4turn240733search5

That leads to the following practical compatibility model:

| Concern | MeshCore | Meshtastic | Meshable approach |
|---|---|---|---|
| Radio | LR1121 supported through current implementations / exact Pager fork. citeturn810829search3turn644026search7 | LR1121 and T-LoRa Pager supported upstream. citeturn982282search5turn982282search9 | One `RadioService`; adapter supplies complete modulation/frequency/packet profile. |
| Wire format | MeshCore packet/header/payload conventions. citeturn644026search5turn644026search6 | Meshtastic header + protobuf `Data` model. citeturn240733search5turn982282search20 | Keep codecs entirely separate. |
| Encryption/key state | MeshCore-specific identity/channel crypto. citeturn644026search6 | Meshtastic PSKs, AES modes and direct-message mechanisms. citeturn240733search4 | Separate credential stores and key namespaces. |
| Routing | MeshCore route/path semantics. citeturn644026search5 | Meshtastic’s own routing algorithms and packet fields. citeturn240733search5 | Never translate automatically. |
| License | MIT. citeturn644026search4turn982282search0 | Firmware GPL-3.0. citeturn240733search3 | Compatible with a GPL-3.0-only Meshable combined work in broad terms, but preserve notices and perform file-level license review before copying. |
| Simultaneous use | Not required | Not required | Explicitly unsupported in first release. |

The switch operation should be transactional:

```text
request protocol B
      |
stop accepting new A TX
      |
wait A TX/RX state idle
      |
mask radio IRQ -> read/clear pending IRQ
      |
standby / reset if adapter requires it
      |
replace complete radio profile:
 frequency
 bandwidth
 spreading factor
 coding rate
 sync/public-private settings
 packet type
 RX/TX timeout
 RF switch / PA mode
 IRQ mask
      |
start protocol B
      |
re-enable IRQ
```

The switch should fail closed. If BUSY remains asserted, an IRQ cannot be cleared, or the radio identity/profile cannot be validated, the UI should report radio unavailable and **not transmit**.

Regulatory configuration belongs above the raw radio driver. The LR1121 can operate across multiple bands, but legal frequency, EIRP/duty-cycle and band-use rules vary by jurisdiction. citeturn611147search0 Meshable should select an explicit region profile and prohibit a protocol adapter from bypassing its maximum-power/frequency constraints.

## Native ESP-IDF build, memory, storage and power design

The requested build base should be treated as immutable:

```bash
git clone --recursive https://github.com/espressif/esp-idf.git
cd esp-idf
git checkout 880a203ae603d08a94d06aa01e0d6761958e5e9e
git submodule update --init --recursive

./install.sh esp32s3
. ./export.sh

git rev-parse HEAD
idf.py --version
```

The final two commands should be captured in every release-build manifest. The expected Git revision is `880a203ae603d08a94d06aa01e0d6761958e5e9e`. Espressif documents the install/export workflow and the IDF 5.5.6 release independently. citeturn579770search0turn579770search5

For **Windows**, Espressif’s Installation Manager is the lowest-friction native option for developers who want Windows-hosted tools. citeturn579770search3 For **WSL2**, use Linux ESP-IDF inside WSL and pass USB devices through with `usbipd-win`; Espressif documents WSL2 USB workflows. citeturn396794search2 For **Linux**, the direct pinned-source installation above is sufficient. For **containers**, Espressif publishes official IDF images, including an `espressif/idf:v5.5.6` tag. citeturn396794search0turn396794search1 A reproducible CI pipeline should resolve and record the **full container image digest**, not merely the floating tag.

Private source does not need to be published to obtain reproducible builds. Suitable configurations are:

- local WSL/Linux + the pinned IDF source;
- local Docker/Podman with a pinned official image digest;
- a private Git repository with a private CI runner;
- a self-hosted GitHub Actions runner pulling the private source and pinned toolchain;
- a private Codespace when repository access and secret scope are acceptable.

GitHub documents Codespaces secret scoping, but access policy remains an organization/repository decision rather than a firmware requirement. citeturn396794search4turn396794search7 For an unpublished Meshable checkpoint, **local/container first, self-hosted CI second** minimizes disclosure and supply-chain ambiguity.

A useful release manifest should record at least:

```yaml
meshable_version: "<exact source version>"
meshable_git_sha: "<exact private/public build source SHA>"
idf_version: "v5.5.6"
idf_git_sha: "880a203ae603d08a94d06aa01e0d6761958e5e9e"
idf_target: "esp32s3"
board: "lilygo-t-lora-pager"
radio: "lr1121"
sdkconfig_sha256: "<hash>"
partition_csv_sha256: "<hash>"
bootloader_sha256: "<hash>"
partition_table_sha256: "<hash>"
app_sha256: "<hash>"
container_digest: "<if used>"
third_party_lock_sha256: "<hash>"
```

For memory placement, task stacks and objects touched by DMA should be deliberately separated from general PSRAM allocations. ESP-IDF’s heap-capability API supports this distinction and documents PSRAM/capability considerations. citeturn201070search4 Recommended policy:

| Allocation | Preferred memory |
|---|---|
| ISR data, FreeRTOS control objects | Internal RAM |
| SPI/LCD DMA strip buffers | DMA-capable memory |
| LR1121 command/IRQ scratch buffers | Internal RAM |
| UI asset cache / decoded map tiles | PSRAM |
| Large history/index structures | PSRAM where latency permits |
| Protocol crypto working buffers | Internal memory unless the implementation explicitly supports external memory safely |
| Task stacks for latency-critical radio/input tasks | Internal RAM initially; measure before relaxing |
| SD staging buffer | DMA-capable memory if directly used by SPI DMA |

SD access should have **one filesystem owner**. ESP-IDF documents SDSPI bus initialization and shared-device ownership, and explicitly warns about SD SPI-mode initialization on a shared bus. citeturn201070search2turn201070search3 Meshable should expose file operations through a storage service rather than let UI, protocol and logging tasks call FATFS independently. On removal or SPI failure, the owner should stop new transactions, close/flush handles, unmount, power-cycle only the SD rail if needed, and re-probe before mounting again. A corrupt volume should be reported, never automatically reformatted without explicit user action.

For power management, LILYGO publishes example Pager measurements of about **530 µA deep sleep, ~2.26 mA light sleep and ~26 µA “power off”**. citeturn992945view2 Those are manufacturer-reported figures, **not Meshable measurements**, and should not be used as release claims until reproduced on the LR1121 Pager revision under test.

ESP-IDF’s sleep model matters directly to the Meshable requirement for screen-off reception. Light sleep retains CPU/RAM state while clock-gating much of the digital subsystem; deep sleep powers down most digital state and restarts the application on wake. citeturn201070search0 Therefore the first power modes should be:

| Mode | Display | LR1121 | ESP state | Intended behavior |
|---|---|---|---|---|
| Normal | on | active RX/TX | running | full UI |
| Screen Off | LCD/backlight off | **continuous receive** | running/tickless idle where safe | immediate messages and notifications |
| Energy Saver | LCD off; optional GNSS/NFC/IMU/audio rails gated | receive maintained | light sleep between radio/input events if validated | reversible without reboot |
| Deep Sleep | off | optionally wake-capable only if hardware design and IRQ wake are proven | deep sleep | not advertised as uninterrupted receive |
| Power Off | off | off | board power-management state | no reception |

The LR1121 is an external chip and can continue its own receive state while the ESP32-S3 sleeps, but a usable design must prove that its DIO/IRQ path can wake the S3 and that bus/power state survives the transition. ESP-IDF documents GPIO/external wake mechanisms and automatic light-sleep behavior. citeturn201070search0turn201070search1 That makes **light sleep a testable optimization, not a prerequisite** for the first firmware candidate. The safest initial implementation is screen/backlight off plus normal or tickless-idle CPU operation; add light sleep only after missed-packet testing.

Notification sound should be logically independent of display power. Turning off the backlight must not implicitly disable ES8311 or the speaker rail. Conversely, “silent” mode should not need to keep the display awake.

A measurable power test matrix should include USB disconnected, controlled battery voltage, fixed radio profile, fixed receive duty, and at least these states: normal idle screen on; screen off/RX; Energy Saver/RX; GNSS on/off; audio rail on/off; SD mounted/unmounted; light sleep enabled/disabled. Report mean current, peak current and sample duration; do not publish LILYGO’s reference values as Meshable measurements.

## Flashing, partitioning and recovery

The first rule is: **do not write anything until the existing device can be recovered**.

Before flashing a development unit:

```bash
espefuse.py --port PORT summary --format json --file efuses-before.json
esptool.py --port PORT flash_id
esptool.py --port PORT read_flash 0 ALL pager-original-flash.bin
```

`espefuse summary` is an official read operation for inspecting eFuse state, including read/write protection. citeturn810829search8 `esptool read_flash` supports `ALL` to autodetect and dump the attached flash. citeturn810829search0 Hash both output files immediately.

**Stop** before any write if secure-boot or flash-encryption status is unexpected, if the flash cannot be backed up, if the detected flash capacity does not match the expected 16 MB board, or if the board identity/radio variant is uncertain. Espressif specifically warns that plaintext flashing onto a flash-encrypted device can soft-brick it, and secure boot changes bootloader reflashing requirements. citeturn810829search1 Do not burn or modify eFuses during Meshable bring-up.

LILYGO provides a factory image specifically named for the LR1121 Pager, `tlora-pager-lr1121-factory-xxxx-0x0.bin`. citeturn810829search7 This should be archived alongside the unit-specific full-flash backup. The unit-specific backup remains preferable because it preserves whatever factory/state data was actually present on that device.

If USB flashing becomes inaccessible, LILYGO documents the standard **hold BOOT/GPIO0 and reset** procedure to enter download mode. citeturn992945view1turn810829search10 Recovery should be tested **before** first Meshable release qualification.

Do not copy flash offsets from the MeshCore Pager fork into Meshable. That fork documents a merged image at `0x0` and an application-only image at `0x10000`, but those addresses describe that build’s partition/merge process, not a Meshable partition contract. citeturn810829search3 ESP-IDF must be the source of truth for Meshable’s bootloader, partition table and application locations.

ESP-IDF v5.5.6 supports single-factory and factory-plus-OTA partitioning, builds the binary table from CSV, validates application fit and prints the partition map through `idf.py partition-table`. citeturn810829search2 Rather than invent fixed offsets before Meshable’s actual binary size is known, define the **roles** first:

```text
bootloader                 generated by ESP-IDF
partition table            generated by ESP-IDF
NVS                        configuration / persistent metadata
otadata                     if OTA rollback is enabled
phy_init                    if selected by build configuration
app slot A                  Meshable firmware
app slot B                  recommended once OTA/rollback is enabled
coredump                    optional but strongly useful during development
persistent data FS          only if truly needed; large user data should prefer SD
```

Then use:

```bash
idf.py partition-table
idf.py size
idf.py build
```

and preserve the generated flash command. ESP-IDF states that successful build output prints the recommended `esptool.py` arguments. citeturn810829search1turn810829search2 **Those generated arguments are the release flashing specification.**

A safe release script should therefore never contain manually maintained offsets such as:

```text
write 0x0000 something.bin
write 0x10000 app.bin
```

unless those values were produced by the exact build’s generated flashing metadata and validated against its partition table.

The host ESP32 firmware and the LR1121 internal firmware must be treated as two separate update domains:

```text
ESP32-S3 flash
   -> esptool / IDF generated flash args
   -> bootloader + partitions + Meshable app

LR1121 internal firmware
   -> Semtech bootloader/update process
   -> Semtech LR1121 image
   -> never touched by normal Meshable ESP flashing
```

Semtech explicitly maintains LR1121 firmware images and an associated updater/reference process. citeturn982282search27turn611147search6 The first Meshable flasher should **not contain LR1121 firmware-update code**.

A release-candidate recovery drill should pass this sequence:

1. Capture `efuses-before.json`.
2. Read and SHA-256 hash all ESP flash.
3. Confirm LR1121 factory image is locally available.
4. Enter ROM download mode intentionally.
5. Flash the Meshable image using only generated arguments.
6. Verify boot log, flash/PSRAM identity and board profile.
7. Run no-TX hardware smoke test.
8. Run RX test.
9. Run explicitly regionalized low-power TX.
10. Re-enter ROM downloader.
11. Restore the original full-flash image or official factory image.
12. Confirm the restored UI boots.

No “safely flashable” claim should be made until that restoration exercise has actually been performed on the target revision.

## Implementation backlog and acceptance gates

The dependency order below minimizes the chance of diagnosing protocol bugs that are actually power, SPI or board-revision errors.

| ID | Dependency | Work | Acceptance gate |
|---|---|---|---|
| **HW-001** | none | Identify exact unit revision, LR1121 module and visible board markings. | Photos/markings recorded; hardware profile selected. |
| **SAFE-001** | HW-001 | Save eFuse/security state and complete ESP flash. | SHA-256 hashes recorded; backup readable; no unexpected secure-boot/encryption state. |
| **SRC-001** | none | Pin every imported/reference repository by SHA. | Public Meshable, LilyGoLib, exact Pager fork, MeshCore, Meshtastic, protobufs, SWDR001 and RadioLib SHAs in lock manifest. |
| **BSP-001** | SAFE-001 | Native IDF project boots with peripheral rails safe/off. | 100 cold boots without unintentional radio/SD/NFC/audio activation. |
| **I2C-001** | BSP-001 | XL9555 and I²C peripheral discovery. | Expected devices respond; no stuck bus across reset/power cycles. |
| **SPI-001** | BSP-001 | One shared-SPI manager; CS discipline. | Automated assertion that only one device CS is active; concurrent task stress passes. |
| **DISP-001** | SPI-001 | Native ST7796 transport, DMA strips, backlight. | Test pattern/full refresh/partial refresh/sleep-wake with no corruption. |
| **INPUT-001** | I2C-001 | TCA8418 + encoder + wake. | Every key and encoder transition verified; wake tested. |
| **POWER-001** | I2C-001 | Charger/gauge read-only integration. | Battery voltage/SOC/status plausible; no charge-limit changes. |
| **RADIO-001** | SPI-001,I2C-001 | LR1121 power/reset/BUSY/IRQ and version read. | Read-only identification succeeds repeatedly; zero RF transmission. |
| **RADIO-002** | RADIO-001 | Pager-specific RF-switch, TCXO, calibration and frequency plan. | RX-only interoperability with known-good peer. |
| **RADIO-003** | RADIO-002 | Legal low-power transmit. | Packet received by calibrated/reference peer; correct frequency/profile confirmed. |
| **MC-001** | RADIO-003 | MeshCore codec/crypto/routing adapter. | Known-good MeshCore peer exchanges advertisement and representative message classes. |
| **MT-001** | RADIO-003 | Meshtastic codec/crypto/routing adapter. | Known-good Meshtastic peer exchanges representative direct/channel traffic. |
| **MUX-001** | MC-001,MT-001 | Explicit protocol-mode switching. | 1,000 switch cycles without stuck BUSY, stale IRQ or cross-protocol packet interpretation. |
| **SD-001** | SPI-001 | SD mount/unmount/storage service. | Power-cycle and simulated removal tests; no unrelated SPI corruption. |
| **AUDIO-001** | I2C-001 | ES8311/speaker notifications. | Tone/PCM works with screen on and off; silent mode independent. |
| **PM-001** | RADIO-002,DISP-001 | Screen-off receive. | Known peer sends periodic packets; no statistically significant loss attributable to display-off transition. |
| **PM-002** | PM-001 | Reversible Energy Saver and optional light sleep. | Enter/exit without reboot; radio/input wake works; current measured. |
| **GNSS-001** | I2C-001 | GNSS rail/UART/PPS. | Power-on/off, fix acquisition and PPS verified. |
| **IMU-001** | I2C-001 | BHI260AP. | Init and interrupt behavior verified. |
| **NFC-001** | schematic/revision resolution | ST25R3916. | Interrupt pin independently verified; tag-read test passes. |
| **PART-001** | actual firmware-size data | Final partition CSV. | `idf.py partition-table` reviewed; application has explicit growth margin. |
| **ROLLBACK-001** | PART-001 | OTA/rollback if enabled. | Known-bad update automatically/manual rolls back to known-good image. |
| **REL-001** | all P0 gates | Full recovery/acceptance drill. | Backup → Meshable flash → functional tests → factory restore repeated successfully. |

The **usable first candidate** does not need every advanced peripheral before it can be useful, but “complete physical capabilities” ultimately means all functions above must leave the unsupported/untested state. The minimum release-candidate subset should include display, keyboard, encoder, battery/charge status, speaker notification, haptic notification, SD, GNSS, radio, screen-off receive and both protocol modes. NFC and IMU can be kept behind feature flags until their exact initialization and hardware evidence are complete, but the release should then clearly say those capabilities are not yet complete.

A good no-RF factory-test screen would expose:

```text
Board profile       Pager V1 LR1121
ESP flash           detected size / JEDEC
PSRAM               detected size / test result
I2C:
  XL9555            PASS/FAIL
  TCA8418           PASS/FAIL
  BQ25896           PASS/FAIL
  BQ27220           PASS/FAIL
  PCF85063A         PASS/FAIL
  ES8311            PASS/FAIL
  DRV2605           PASS/FAIL
  BHI260AP          PASS/FAIL
SPI:
  display           PASS/FAIL
  SD                PASS/ABSENT/FAIL
  NFC               DISABLED/PASS/FAIL
LR1121:
  identity          <version>
  IRQ/BUSY          PASS/FAIL
  RF transmit       LOCKED until regional test
Recovery:
  ROM download      documented/tested
```

This turns hardware assumptions into observable release gates rather than hidden constants.

## Source, dependency and licensing reference index

The following source set should be archived or submodule-pinned before implementation. “Current upstream” in this report means observed in the public sources on **December 8, 2026**; it does not mean Meshable should continuously track branch heads.

| Component | Important path/source | Licensing / use |
|---|---|---|
| Meshable | `github.com/MichaelKappel/Meshable.org`; `README.md`, `AGENTS.md`, `LICENSING.md`, `THIRD_PARTY_NOTICES.md`, `.uai/` | Project-owned software declares GPL-3.0-only intent; preserve third-party terms. citeturn215380view0turn929069view1turn929069view2 |
| LilyGoLib | `github.com/Xinyuan-LilyGO/LilyGoLib`; `docs/hardware/lilygo-t-lora-pager.md`, `docs/lilygo-t-lora-pager.md`, `firmware/README.md`, `schematic/T-Lora Pager V1.0 SCH 25-06-13.pdf` | Manufacturer board implementation and documentation; audit each imported dependency/file license before copying. citeturn810829search4turn810829search7turn810829view0 |
| Exact Pager MeshCore port | `github.com/CJvanSoest/meshcore-lilygo-pager-LR1121`, especially `variants/lilygo_tlora_pager_lr1121/` | MIT; strongest exact-device open-source reference found. citeturn982282search0turn982282search1 |
| MeshCore | `github.com/meshcore-dev/MeshCore` | MIT; protocol implementation candidate. citeturn644026search4turn644026search7 |
| MeshCore RadioLib pin | MeshCore `platformio.ini` | RadioLib commit `6d8934836678d8894e3d556550475b37dce3e2b6` observed in upstream configuration. citeturn644026search3 |
| MeshCore flasher | `github.com/meshcore-dev/flasher.meshcore.io`, `config.json` | Confirms Pager/LR1121 firmware distribution entries; not a Meshable partition specification. citeturn982282search19 |
| Meshtastic firmware | `github.com/meshtastic/firmware`; `src/mesh/RadioInterface.cpp`, Pager variant/input code | GPL-3.0; direct code reuse in a conveyed combined firmware entails GPL obligations. citeturn240733search3turn982282search9 |
| Meshtastic protobufs | `github.com/meshtastic/protobufs`, `meshtastic/mesh.proto` | Canonical wire schema source; regenerate generated code rather than hand-editing. citeturn982282search20 |
| Semtech LR11xx driver | `github.com/Lora-net/SWDR001` | Official LR1110/LR1120/LR1121 reference driver; inspect the exact pinned LICENSE when vendoring. citeturn982282search3 |
| Semtech radio images | `github.com/Lora-net/radio_firmware_images` | Official radio firmware source; keep separate from ESP firmware process. citeturn982282search27 |
| ESP-IDF | `github.com/espressif/esp-idf`, tag v5.5.6 / commit `880a203ae603d08a94d06aa01e0d6761958e5e9e` | Apache-2.0 plus bundled component licenses; use ESP-IDF notice material in binary distributions as applicable. citeturn579770search0turn103245search0 |

The public Meshable notices already make the correct distinction: existence of MeshCore/Meshtastic research or parser work does not itself mean upstream code has been integrated, and exact revision/license/dependency review is required before import. citeturn929069view2 That policy should remain.

The following provenance rule would fit well into public `.uai` memory:

```yaml
schema: meshable-public-research-findings/v0-proposed
finding:
  id: RADIO-PAGER-LR1121-PINS
  subject: lilygo-t-lora-pager-lr1121
  statement: >
    Generic Pager documentation lists LoRa CS=36, IRQ=14,
    RESET=47 and BUSY=48.
  evidence_status: provisional
  evidence_scope: manufacturer-pager-documentation
  revision_applicability: unresolved-lr1121-v1
  sources:
    - authority: LILYGO
      repository: Xinyuan-LilyGO/LilyGoLib
      path: docs/hardware/lilygo-t-lora-pager.md
      revision: pin-before-import
  conflicts: []
  physical_verification:
    required: true
    procedure:
      - identify board and radio module revision
      - compare exact schematic net labels
      - continuity-check or inspect proven board source
      - read LR1121 identity before enabling TX
  related_backlog:
    - HW-001
    - RADIO-001
```

For conflicting evidence, record both claims rather than selecting one silently:

```yaml
finding:
  id: PAGER-NFC-INT
  statement: NFC interrupt GPIO assignment is inconsistent in public LILYGO material.
  evidence_status: conflicting
  candidates:
    - value: GPIO5
      source_scope: newer LilyGoLib hardware document
    - value: GPIO1
      source_scope: older Pager wiki table
  inferred_explanation: >
    Newer documentation associates GPIO1 with the RTC interrupt,
    which may explain the older table discrepancy.
  inference_is_confirmed: false
  physical_verification:
    required: true
  related_backlog:
    - NFC-001
```

That distinction—**confirmed, provisional, conflicting, inferred, physical-test-required**—is more valuable than forcing every discovery into a single “truth” field.

The current highest-value unresolved items are narrowly defined rather than architectural: obtain and visually inspect the exact LR1121 Pager schematic PDF; pin exact SHAs for the public Meshable baseline and every upstream repository before import; compare LilyGoLib, the exact Pager MeshCore fork and Meshtastic’s Pager variant for LR1121 RF-switch/TCXO details; verify the NFC/RTC interrupt discrepancy; and perform the backup/restore drill on an actual LR1121 Pager. The public evidence is already strong enough to start a native BSP without guessing about protocol architecture, but **not** strong enough to claim safe RF transmission or complete board compatibility before those physical gates are passed. citeturn810829view0turn810829search3turn982282search5turn294724search4