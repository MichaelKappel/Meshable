# Complete LILYGO T-LoRa Pager LR1121 Hardware Architecture and Board Integration

**Research date:** December 8, 2026  
**Target:** LILYGO T-LoRa Pager, specifically the LR1121 radio configuration  
**Suggested filename:** `01-Pager-LR1121-Hardware-Architecture.md`  
**Purpose:** implementation reference for safe native firmware bring-up and physical hardware acceptance

## Executive summary

The LILYGO T-LoRa Pager is an ESP32-S3 handheld communications platform sold in multiple radio configurations. Current LILYGO material identifies LR1121, SX1262, and CC1101 variants, while LILYGO's build configuration also contains SX1280 and SI4432 board-revision selections. The current retail page separately offers 433 MHz, 868 MHz, 915 MHz, 920 MHz, and an “LR1121 Module” option. These labels must not be treated as interchangeable board configurations. citeturn420570search1turn930902view3turn131497search0

The strongest manufacturer evidence presently available identifies a **T-LoRa Pager V1.0** hardware generation. LILYGO's wiki gives V1.0 an initial-release date of August 5, 2024, while the manufacturer's repository currently contains a schematic file named `T-Lora Pager V1.0 SCH 25-06-13.pdf`. The latter filename is evidence of a V1.0 schematic artifact bearing the date string `25-06-13`; because the GitHub-hosted PDF was not exposed as a directly renderable PDF in the research interface, its internal schematic sheets were **not** treated as independently visually inspected evidence. No public manufacturer document found in this research defines a firmware-readable motherboard revision register, EEPROM ID, or revision strap. citeturn930902view2turn509774view0

The board's main processor is confirmed as an ESP32-S3, with **16 MB QSPI flash and 8 MB QSPI PSRAM** in LILYGO's current hardware documentation. The exact ESP32-S3 package/module ordering code and the flash/PSRAM vendors and supply voltages are not established by the public LILYGO sources examined here. Consequently, firmware should discover flash/PSRAM characteristics at runtime rather than hard-code an unverified module suffix such as `N16R8`. citeturn143316view3turn930902view2

The ESP32-S3 itself is a dual-core 32-bit Xtensa LX7 processor supporting up to 240 MHz, with 512 KB SRAM, 384 KB ROM, 16 KB RTC SRAM, native full-speed USB OTG, and USB Serial/JTAG. Its strapping pins are GPIO0, GPIO3, GPIO45, and GPIO46. On the Pager, several of those strapping pins are assigned to functional peripherals, so firmware must not drive them prematurely during reset. GPIO19/20 are the ESP32-S3 native USB data pins; GPIO26-32 belong to the external-memory SPI0/1 interface and should be treated as unavailable to application firmware. citeturn856374view2turn856374view1turn856374view0turn130844view2

The LR1121 version uses a **shared SPI bus on GPIO35 SCK, GPIO34 MOSI, and GPIO33 MISO**. Its ESP32-side control pins are **CS GPIO36, RESET GPIO47, BUSY GPIO48, and IRQ/DIO1 GPIO14**. The same SPI signals are also used by the ST7796U display, ST25R3916 NFC reader, microSD card, and external expansion connector. This is a central architectural constraint: every driver must deassert all non-target chip selects and serialize bus ownership, including across ISR/task boundaries. Meshtastic's release history specifically records a Pager fix for SPI sharing between radio and SD, providing independent evidence that this is not merely theoretical. citeturn143316view0turn546577view0turn555628search23

The board also has a heavily populated I2C bus on **GPIO2 SCL / GPIO3 SDA**. The documented devices are ES8311 at `0x18`, XL9555 at `0x20`, BHI260AP at `0x28`, TCA8418 at `0x34`, PCF85063A at `0x51`, BQ27220 at `0x55`, DRV2605 at `0x5A`, and BQ25896 at `0x6B`. This address set is an excellent non-destructive hardware fingerprint, but it does **not** identify the radio version or motherboard revision because most of those components are common to Pager variants. citeturn143316view3

The largest current documentation conflict concerns the **XL9555 I/O-expander upper-bank mapping**. LILYGO's current LilyGoLib hardware document assigns keyboard power to expander GPIO10, external expansion to GPIO11, SD detect to GPIO12, and SD power to GPIO14. Current Meshtastic Pager firmware instead assigns keyboard enable to expander bit 8, external GPIO enable to 9, SD detect to 10, SD pull-enable to 11, and SD enable to 12. These assignments cannot both describe the same logical hardware mapping. The conflict must be resolved on physical LR1121 units before production firmware manipulates the expander's upper bank. citeturn143316view3turn546577view0

A second significant conflict concerns NFC interrupt routing. Current LILYGO LilyGoLib documentation and Meshtastic both use **GPIO5 for ST25R3916 IRQ**, while an older/currently reachable LILYGO wiki pin table reports NFC interrupt on **GPIO1**. The newer mutually agreeing sources should be preferred provisionally, but GPIO5 should still be verified electrically or through interrupt-driven NFC operation on the exact target unit. citeturn143316view0turn546577view0turn930902view2

The most important power-management safety finding is LILYGO's warning that LilyGoLib programs the **BQ25896 charging current to 750 mA**, whereas an uninitialized BQ25896 can default to approximately 2 A; LILYGO explicitly recommends no more than 750 mA for the supplied battery. Charger configuration therefore belongs near the beginning of board initialization, not late in application startup. The BQ27220 gauge also supports one-time-programmable configuration; normal board initialization must never program gauge OTP. citeturn143316view3turn474242search0turn474242search1

The safest bring-up strategy is therefore: preserve factory recovery capability; establish harmless GPIO states; start diagnostic USB; bring up I2C; identify the expected I2C population; configure BQ25896 conservatively; leave uncertain XL9555 upper-bank outputs untouched; initialize shared SPI with every CS inactive; bring peripherals up one at a time; identify the LR1121 electronically before any RF operation; perform receive-only validation before transmission; and only then enable authorized RF transmission with an appropriate antenna/load and jurisdiction-compliant settings. No physical test is claimed in this report.

The evidence classifications used below are:

| Classification | Meaning |
|---|---|
| **Confirmed** | Direct manufacturer/component-vendor documentation for the exact function, or mutually consistent primary board sources. |
| **Supported by multiple sources** | Independent firmware/manufacturer sources agree, although the underlying schematic was not independently traced here. |
| **Inferred** | Technically well-supported conclusion from documented connections or component behavior, but not stated explicitly for the Pager. |
| **Conflicting** | Public sources disagree materially. |
| **Unknown** | No sufficiently reliable public evidence was located. |

## Hardware identification and silicon architecture

The official product family name is **LILYGO T-LoRa Pager**. The manufacturer currently markets radio/frequency choices including 433 MHz, 868 MHz, 915 MHz, 920 MHz, and an LR1121 option. LILYGO documentation separately describes Pager versions based on LR1121, SX1262, and CC1101; the Arduino/LilyGoLib board menu includes LR1121, SX1262, SX1280, CC1101, and SI4432 selections. These menu options demonstrate firmware configuration support but do not prove that every option has been sold in identical enclosure or PCB form. citeturn930902view3turn420570search1turn131497search0

iturn943331image0

**Identification procedure.** Before flashing a target unit, photograph and record the retail label, radio-module markings, PCB silkscreen/revision markings if accessible, antenna configuration, and the exact factory firmware identity. The manufacturer's V1.0 designation and schematic filename should be recorded as reference points, but neither proves that every retail LR1121 unit uses an electrically identical BOM. Radio silicon can subsequently be identified electronically: Semtech's LR11xx API exposes system version information, and Semtech's own porting-test code calls `lr11xx_system_get_version()`. That can confirm an LR11xx device and report its hardware/firmware identity; it does not provide a LILYGO motherboard revision. citeturn509774view0turn663100search1

**Regional distinction.** The LR1121 silicon covers sub-GHz and 2.4 GHz terrestrial LoRa/GFSK operation and additional satellite-oriented frequency capability, but those silicon capabilities must not be equated with the Pager's complete RF-path capability. Antennas, matching networks, filtering, switches, and certification are board-specific. A unit sold for another frequency configuration must not be assumed RF-equivalent merely because its MCU pin map resembles the LR1121 build. citeturn540508view0

**Firmware revision identification.** No documented motherboard EEPROM, board-revision ADC ladder, revision GPIO strap, or unique revision register was found. A firmware probe can identify the radio family and enumerate I2C devices, but that yields a **hardware fingerprint**, not a reliable motherboard-revision number. Until a physical-revision mechanism is proven, the production design should maintain an explicit board-profile selection and log detected component identities at startup. This conclusion is **inferred/unknown**, not a manufacturer guarantee. citeturn143316view3turn663100search1

**ESP32-S3 architecture.** The Pager uses an ESP32-S3 with external 16 MB QSPI flash and 8 MB QSPI PSRAM according to LILYGO. The ESP32-S3 architecture provides dual Xtensa LX7 cores running up to 240 MHz, 512 KB SRAM, 384 KB ROM and 16 KB RTC SRAM, Wi-Fi/Bluetooth capabilities, three UARTs, two I2C controllers, two I2S controllers, SPI controllers, SD/MMC hosts, ADCs, PWM/MCPWM, RMT, TWAI and native USB. The Pager does not expose all silicon peripherals as free pins because most high-value GPIOs are already allocated. citeturn143316view3turn856374view2

The exact flash and PSRAM voltage is **unknown from the board documentation reviewed**. The ESP32-S3 supports multiple memory configurations, and GPIO45 is itself a strap associated with VDD_SPI behavior. Firmware should therefore use the board/vendor toolchain's validated flash/PSRAM configuration and runtime memory APIs rather than changing memory voltage or eFuse settings. citeturn856374view0

**Strapping and boot.** ESP32-S3 strapping pins are GPIO0, GPIO3, GPIO45, and GPIO46. The silicon default strap biases are a weak pull-up on GPIO0, floating GPIO3, and weak pull-downs on GPIO45/46. GPIO0 participates in download-mode selection; LILYGO's recovery procedure instructs the user to hold BOOT, press/release RST, then release BOOT. GPIO3 controls a JTAG-related strap, GPIO45 participates in VDD_SPI selection, and GPIO46 participates in ROM boot behavior. Associated eFuse overrides are one-time-programmable and must not be touched by ordinary board initialization. citeturn856374view0turn131497search0

**USB and debugging.** LILYGO advertises USB OTG plus USB Serial/JTAG and configures the board for Hardware CDC/JTAG operation. ESP32-S3 native USB uses GPIO19 D- and GPIO20 D+. Accordingly, the native USB Serial/JTAG path is the preferred debugging interface; conventional JTAG is less attractive because Pager functions occupy several default JTAG-capable GPIOs, including GPIO39-42. The exact USB-C protection/mux circuitry could not be independently traced from the schematic in this research, so the physical routing detail beyond native ESP32-S3 USB support remains **supported/inferred**. citeturn930902view2turn130844view2turn131497search0

**Reset and power buttons.** BOOT is associated with GPIO0 through the ESP32-S3 download-mode mechanism. RST is a hardware reset control rather than an application GPIO. LILYGO documents the side power button as a wake/power control: after shutdown and with USB disconnected, holding it for roughly one second wakes the unit; it is not the programming BOOT control. LILYGO also warns that a fully powered-off state cannot be achieved while USB remains connected. No reliable public evidence reviewed here assigns the power button to an ESP32 GPIO. citeturn143316view3turn131497search0

**Major component inventory.**

| Function | Component | Board evidence and responsibility | Driver availability | Confidence |
|---|---|---|---|---|
| MCU | ESP32-S3 | Main dual-core MCU; LILYGO documents 16 MB QSPI flash + 8 MB QSPI PSRAM. citeturn143316view3turn856374view2 | ESP-IDF / Arduino-ESP32 | Confirmed |
| Radio | Semtech LR1121 | Multi-band LR11xx LoRa/GFSK radio in target variant. citeturn540508view0turn143316view0 | Semtech SWDR001 v2.5.3; RadioLib support. citeturn540508view1turn663100search0 | Confirmed |
| LCD controller | ST7796U | 2.33-inch 480×222 SPI display. citeturn143316view3 | LilyGoLib/LovyanGFX ecosystem | Confirmed |
| Backlight driver | AW9364 | 16-level backlight component listed by LILYGO. citeturn930902view2turn143316view3 | Board-specific pulse/control code | Confirmed component; exact electrical timing should be verified |
| Keyboard controller | TI TCA8418 | I2C keyboard/keypad controller; `0x34`; interrupt-capable. citeturn143316view3turn474242search2 | TI-compatible Arduino libraries; LilyGoLib tested TCA8418 library | Confirmed |
| RTC | NXP PCF85063A | I2C RTC at `0x51`. citeturn143316view3turn474242search4 | PCF85063/PCF8x RTC libraries | Confirmed |
| Charger/power path | TI BQ25896 | 1-cell I2C buck charger/power-path controller at `0x6B`, USB OTG capable. citeturn143316view3turn474242search0 | LilyGoLib / generic BQ2589x drivers | Confirmed |
| Battery gauge | TI BQ27220 | 1-cell CEDV fuel gauge at `0x55`. citeturn143316view3turn474242search1 | Meshtastic and open-source BQ27220 driver implementations | Confirmed |
| I/O expander | XL9555 | Power/reset/gating outputs for multiple peripherals, I2C `0x20`. citeturn143316view3 | LilyGoLib board abstraction | Confirmed; upper mapping conflicting |
| IMU/sensor hub | Bosch BHI260AP | Smart sensor/sensor hub at `0x28`. citeturn143316view3turn474242search5 | Bosch API/SensorLib | Confirmed |
| GNSS | u-blox MIA-M10Q | UART GNSS with PPS. citeturn143316view3turn474242search6 | u-blox protocols / TinyGPS-type parsers | Confirmed |
| NFC/RFID | ST ST25R3916 | NFC reader, SPI. citeturn143316view3turn474242search7 | ST RFAL; LILYGO-tested ST25R3916 RFAL library | Confirmed |
| Audio codec | Everest ES8311 | I2C `0x18`, I2S audio interface. citeturn143316view3 | LilyGoLib / Espressif-compatible ES8311 drivers | Confirmed |
| Audio amplifier | NS4150B | Speaker power amplifier, enable controlled through XL9555. citeturn930902view2turn546577view0 | GPIO/expander enable plus codec/I2S driver | Confirmed |
| Haptic driver | TI DRV2605 | I2C haptic driver at `0x5A`. citeturn143316view3turn474242search3 | Adafruit/TI-compatible DRV2605 libraries | Confirmed |
| Storage | microSD socket/interface | SPI microSD on shared bus. citeturn143316view0turn546577view0 | ESP-IDF FATFS/SD SPI; Arduino SD | Confirmed |
| External expansion | 12-pin / nRF24-oriented connector | Exposes SPI, UART, I2C and a CE/control function through XL9555. citeturn143316view3 | Application-specific | Confirmed |
| Discrete regulator/load switches | Not conclusively identified | Public documentation reviewed did not establish every downstream regulator/switch part number. | N/A | Unknown |

## Complete GPIO and shared-bus reference

The matrix below separates **hardware reset/default evidence** from **firmware-proposed safe state**. “Safe startup” does not mean that the pin has that electrical state immediately out of reset; it is the state firmware should establish once it is legally able to drive the pin.

| GPIO / line | Function on Pager LR1121 | Direction from ESP32 | Active behavior | Recommended safe startup | Evidence / confidence |
|---|---|---|---|---|---|
| GPIO0 | BOOT button / download strap | Input at reset | Low selects download path under appropriate GPIO46 strap state | Do not drive; preserve pull-up/BOOT operation | ESP32-S3 strap + LILYGO recovery procedure. citeturn856374view0turn131497search0 **Confirmed** |
| GPIO1 | RTC interrupt in newer LILYGO map | Input | Exact polarity not established here | Input, no strong drive | New LILYGO doc uses RTC INT=1; older wiki conflicts by assigning NFC IRQ here. citeturn143316view0turn930902view2 **Conflicting** |
| GPIO2 | Shared I2C SCL | Open-drain bidirectional | N/A | Input/open-drain until I2C init | LILYGO current hardware map. citeturn143316view3 **Confirmed** |
| GPIO3 | Shared I2C SDA; ESP32 strap | Open-drain bidirectional | N/A | Never actively force during reset; use I2C open-drain after boot | LILYGO + ESP32-S3 strap documentation. citeturn143316view3turn856374view0 **Confirmed** |
| GPIO4 | GNSS UART RX | Input | UART | Input | LILYGO and Meshtastic. citeturn143316view0turn546577view0 **Supported by multiple sources** |
| GPIO5 | NFC IRQ in current map | Input | Interrupt polarity should be validated from board/driver | Input | Current LILYGO + Meshtastic agree; old wiki says GPIO1. citeturn143316view0turn546577view0turn930902view2 **Conflicting, newer evidence favors GPIO5** |
| GPIO6 | TCA8418 keyboard IRQ | Input | TCA8418 INT is open-drain active-low | Input with suitable pull-up | Board map + TI device documentation. citeturn143316view0turn474242search2 **Confirmed** |
| GPIO7 | Rotary encoder center switch | Input | Button polarity should be confirmed; commonly low when pressed | Input/pull-up only after validation | LILYGO + Meshtastic. citeturn143316view0turn546577view0 **Supported by multiple sources** |
| GPIO8 | BHI260AP interrupt | Input | Device interrupt | Input | LILYGO map. citeturn143316view0turn474242search5 **Confirmed** |
| GPIO9 | External/custom socket GPIO | Bidirectional | Application-defined | Input/high-impedance | LILYGO external connector documentation. citeturn143316view3 **Confirmed** |
| GPIO10 | ES8311 I2S MCLK | Output | Clock | Low/no clock until codec startup; respect GPIO's normal reset state | LILYGO + Meshtastic. citeturn143316view0turn546577view0 **Supported** |
| GPIO11 | I2S BCLK | Output | Clock | Low/no clock until audio startup | LILYGO + Meshtastic. citeturn143316view0turn546577view0 **Supported** |
| GPIO12 | GNSS UART TX | Output | UART | Idle UART high once enabled; avoid unsolicited traffic before GNSS rail is valid | LILYGO + Meshtastic. citeturn143316view0turn546577view0 **Supported** |
| GPIO13 | GNSS PPS | Input | Pulse | Input | LILYGO + Meshtastic. citeturn143316view0turn546577view0 **Supported** |
| GPIO14 | LR1121 IRQ / DIO1 | Input | Radio interrupt | Input | LILYGO + Meshtastic. citeturn143316view0turn546577view0 **Confirmed** |
| GPIO15 | No documented Pager assignment located | Unknown | — | Input/high-impedance; do not assume free | No manufacturer assignment in reviewed pin map. citeturn143316view0 **Unknown** |
| GPIO16 | No documented Pager assignment located | Unknown | — | Input/high-impedance | Same. citeturn143316view0 **Unknown** |
| GPIO17 | ES8311 I2S data signal | Audio data | LILYGO calls this “data in”; host/device naming is ambiguous across software | Do not drive until audio configuration is known | LILYGO + Meshtastic pin definitions. citeturn143316view0turn546577view0 **Confirmed pin, direction semantics require verification** |
| GPIO18 | I2S WS/LRCK | Output | Clock/frame sync | Low/no clock until audio startup | LILYGO + Meshtastic. citeturn143316view0turn546577view0 **Supported** |
| GPIO19 | Native USB D- | USB bidirectional | USB differential | Leave to USB peripheral | ESP32-S3 USB documentation; Pager supports native USB. citeturn130844view2turn930902view2 **Supported** |
| GPIO20 | Native USB D+ | USB bidirectional | USB differential | Leave to USB peripheral | Same. citeturn130844view2turn930902view2 **Supported** |
| GPIO21 | microSD CS | Output | Active-low | **High** before SPI initialization | LILYGO + Meshtastic. citeturn143316view0turn546577view0 **Confirmed** |
| GPIO22-25 | Not implemented as ESP32-S3 GPIO numbers | — | — | — | ESP32-S3 GPIO architecture. citeturn856374view1 **Confirmed** |
| GPIO26-32 | External flash/PSRAM SPI0/1 region | Memory interface | High-speed memory signaling | Reserved; never application-drive | ESP32-S3 datasheet. citeturn856374view1 **Confirmed** |
| GPIO33 | Shared SPI MISO | Input/bidirectional SPI | N/A | Peripheral-controlled; all CS high initially | LILYGO + Meshtastic. citeturn143316view0turn546577view0 **Confirmed** |
| GPIO34 | Shared SPI MOSI | Output | N/A | Stable idle; all CS high | Same. citeturn143316view0turn546577view0 **Confirmed** |
| GPIO35 | Shared SPI SCK | Output | N/A | Stable idle; all CS high | Same. citeturn143316view0turn546577view0 **Confirmed** |
| GPIO36 | LR1121 CS/NSS | Output | Active-low | **High** | LILYGO + Meshtastic. citeturn143316view0turn546577view0 **Confirmed** |
| GPIO37 | ST7796U D/C | Output | Command/data selection | Stable; exact inactive level is transaction-dependent | LILYGO + Meshtastic. citeturn143316view0turn546577view0 **Confirmed** |
| GPIO38 | ST7796U CS | Output | Active-low | **High** | Same. citeturn143316view0turn546577view0 **Confirmed** |
| GPIO39 | ST25R3916 NFC CS | Output | Active-low | **High** | LILYGO + Meshtastic. Also occupies an ESP32-S3 JTAG-capable pin. citeturn143316view0turn546577view0turn856374view1 **Confirmed** |
| GPIO40 | Rotary encoder A | Input | Quadrature | Input; pull configuration per hardware validation | LILYGO + Meshtastic; also JTAG-capable silicon pin. citeturn143316view0turn546577view0turn856374view1 **Confirmed** |
| GPIO41 | Rotary encoder B | Input | Quadrature | Input | Same; JTAG-capable silicon pin. citeturn143316view0turn546577view0turn856374view1 **Confirmed** |
| GPIO42 | Display backlight control / AW9364 | Output | Multi-level control, not safely assumed simple Boolean | Keep backlight off until display initialization; use proven LilyGoLib sequencing | LILYGO. GPIO42 is also JTAG-capable on the S3. citeturn143316view0turn856374view1 **Confirmed function; startup waveform not fully established** |
| GPIO43 | External UART TX | Output / reusable | UART | Input or UART idle if expansion unused | LILYGO external connector map. citeturn143316view3 **Confirmed** |
| GPIO44 | External UART RX | Input / reusable | UART | Input | LILYGO external connector map. citeturn143316view3 **Confirmed** |
| GPIO45 | ES8311 I2S data signal; ESP32 strap | Audio data | Also VDD_SPI-related strap at reset | **Never drive during strap sampling**; configure only after boot | LILYGO/Meshtastic + Espressif strap documentation. citeturn143316view0turn546577view0turn856374view0 **Confirmed pin, direction naming requires validation** |
| GPIO46 | Keyboard backlight; ESP32 strap | Output after boot | Board-specific backlight control | Do not drive during reset; keep keyboard light off once safe | LILYGO + Espressif strap documentation. citeturn143316view0turn856374view0 **Confirmed** |
| GPIO47 | LR1121 RESET/NRESET | Output | Active-low reset | Avoid glitch; keep deasserted high unless intentionally resetting | LILYGO + Meshtastic. citeturn143316view0turn546577view0 **Confirmed** |
| GPIO48 | LR1121 BUSY | Input | High while radio busy | Input | LILYGO + Meshtastic. citeturn143316view0turn546577view0 **Confirmed** |

The ST7796U display reset is documented as **not connected** at the ESP32 level. A LilyGoLib expander table reserves an XL9555 bit for “display reset” but marks it NC; production code should not invent a display-reset pulse path. citeturn143316view3

The LR1121 RF switch uses **LR1121-internal DIO control**, not extra ESP32 GPIOs. LILYGO's RadioLib example configures LR11xx DIO5/DIO6 states for radio modes, and Meshtastic's Pager configuration enables `LR11X0_DIO_AS_RF_SWITCH` with a 3.0 V TCXO setting. Treat those as radio configuration, not motherboard GPIO assignments. citeturn637488search0turn546577view0

**XL9555 expander matrix.**

| XL9555 line | LILYGO current document | Meshtastic current configuration | Recommended status |
|---|---|---|---|
| 0 | Haptic/DRV enable | `EXPANDS_DRV_EN` | Agreement; initialize disabled. citeturn143316view3turn546577view0 |
| 1 | Amplifier enable | `EXPANDS_AMP_EN` | Agreement; active-high behavior is demonstrated in Meshtastic code; initialize low/off. citeturn546577view0turn514347search0 |
| 2 | Keyboard reset | `EXPANDS_KB_RST` | Agreement; reset polarity still should be verified before production. citeturn143316view3turn546577view0 |
| 3 | LoRa/radio power | `EXPANDS_LORA_EN` | Agreement; keep off until radio startup. citeturn143316view3turn546577view0 |
| 4 | GNSS power | `EXPANDS_GPS_EN` | Agreement. citeturn143316view3turn546577view0 |
| 5 | NFC power | `EXPANDS_NFC_EN` | Agreement. citeturn143316view3turn546577view0 |
| 6 | Display reset / NC | Not used in current Meshtastic mapping | Do not drive for display-reset assumptions. citeturn143316view3 |
| 7 | GNSS reset | `EXPANDS_GPS_RST` | Agreement. citeturn143316view3turn546577view0 |
| 8 | Not stated as keyboard power in current LILYGO table | Keyboard enable | **Conflict/unknown**; avoid until verified. citeturn143316view3turn546577view0 |
| 9 | — | External GPIO enable | **Conflict/unknown**. citeturn143316view3turn546577view0 |
| 10 | Keyboard power | SD detect | **Direct conflict. Do not manipulate blindly.** citeturn143316view3turn546577view0 |
| 11 | External connector control | SD pull-enable | **Direct conflict.** citeturn143316view3turn546577view0 |
| 12 | SD detect | SD enable | **Direct conflict.** citeturn143316view3turn546577view0 |
| 13 | No confirmed assignment located | No confirmed assignment located | Leave untouched. |
| 14 | SD power | No matching Meshtastic assignment | **Conflict.** citeturn143316view3turn546577view0 |
| 15 | No confirmed assignment located | No confirmed assignment located | Leave untouched. |

This conflict is sufficiently serious that a driver should not merely choose whichever mapping is convenient. An incorrect write could power-cycle storage during a filesystem operation, hold the keyboard in reset, or switch an external rail unexpectedly.

**Shared-bus inventory.**

| Bus/domain | Pins | Clients | Integration rule |
|---|---|---|---|
| Shared SPI | SCK35, MOSI34, MISO33 | LR1121 CS36; ST7796U CS38; ST25R3916 CS39; microSD CS21; expansion SPI | All CS lines inactive before enabling SCK; one owner at a time; bus transaction settings must be restored per device. citeturn143316view0turn555628search23 |
| Shared I2C | SCL2, SDA3 | ES8311 `0x18`, XL9555 `0x20`, BHI260AP `0x28`, TCA8418 `0x34`, PCF85063A `0x51`, BQ27220 `0x55`, DRV2605 `0x5A`, BQ25896 `0x6B` | Start conservatively; scan read-only; serialize drivers. GPIO3 is a strap pin. citeturn143316view3turn856374view0 |
| I2S/audio | GPIO10,11,17,18,45 | ES8311 codec, NS4150B speaker path | Configure codec and clocks before enabling amplifier. citeturn143316view0turn546577view0 |
| GNSS UART | GPIO12 TX, GPIO4 RX | MIA-M10Q | Enable GNSS power first; then UART. citeturn143316view0turn474242search6 |
| GNSS PPS | GPIO13 | MIA-M10Q | Input only. citeturn143316view0 |
| USB | GPIO19/20 | Native ESP32-S3 USB | Reserve for USB OTG / Serial-JTAG. citeturn130844view2turn930902view2 |
| External expansion | SPI + I2C + UART43/44 + expander CE/control | nRF24-style or custom shield | External hardware can contend with motherboard buses; keep unused expansion controls disabled. citeturn143316view3 |

No manufacturer-documented general-purpose status LED assignment was found in the sources examined. Battery monitoring is through BQ27220 I2C rather than a documented direct ESP32 ADC battery pin; charging control is through BQ25896 I2C. Speaker and vibrator are likewise not direct ESP32 loads: the speaker path is codec/amplifier based, while the vibration path is controlled through DRV2605 plus an expander-controlled enable. citeturn143316view3

## Power architecture and safe initialization

The documented energy sources are USB-C and a 1-cell 3.7 V, nominal 1500 mAh battery. LILYGO identifies the BQ25896 as the charger/power-path controller and BQ27220 as the battery gauge. The BQ25896 itself supports single-cell charging, input protection, power-path behavior and OTG boost operation. LILYGO's current hardware document gives USB input as 4.7-6 V, while an older wiki page states 3.9-6 V; therefore **4.7 V is the safer documented lower bound until the hardware is physically characterized**. citeturn143316view3turn930902view2turn474242search0

The board's exact downstream regulator topology, regulator part numbers, every rail voltage, and the complete load-switch arrangement could not be conclusively extracted from primary textual material. Consequently, it would be unsafe to invent a “3.3 V rail map” beyond what the individual peripheral specifications and LILYGO's enable map establish. The public evidence does establish switchable domains for radio, GNSS, NFC, keyboard, microSD, haptic circuitry and audio amplifier through the XL9555. citeturn143316view3

The LR1121 power domain must remain enabled throughout radio reception. The MCU and shared SPI infrastructure must also remain available whenever host interaction with the radio is required. Display/backlight, audio amplifier, haptic circuitry, GNSS, NFC and SD can in principle be disabled when their functions are unused, provided software first leaves each device in a safe state and, for SD, completes filesystem synchronization and unmount. The latter is an engineering inference from their documented switched domains rather than an explicit LILYGO power-policy specification. citeturn143316view3

LILYGO publishes representative low-power figures of approximately 530 µA deep sleep, 2.26 mA light sleep, and 26 µA shutdown in its current hardware documentation. These should be treated as manufacturer reference measurements rather than guaranteed acceptance limits for every production unit. Complete shutdown requires USB to be disconnected. citeturn143316view3

**Dependency-ordered initialization proposal:**

1. **Preserve recovery and inspect reset state.** Do not erase the whole flash, program security eFuses, alter flash-voltage eFuses, or write BQ27220 OTP. Capture reset reason, chip identity, flash size/mode, PSRAM size and boot diagnostics. LILYGO publishes factory images for Pager variants, including an LR1121 factory binary, so preserving or archiving the installed factory build provides a valuable recovery baseline. citeturn493987search6turn856374view0turn474242search1
2. **Establish harmless ESP GPIO states.** Before starting shared SPI, drive confirmed active-low chip selects GPIO21, GPIO36, GPIO38 and GPIO39 high. Do not drive GPIO3, GPIO45 or GPIO46 during strap sampling. Do not send clocks while an uninitialized SPI client might still be selected. Keep radio reset free from accidental low glitches. citeturn143316view0turn856374view0
3. **Start diagnostic USB.** Enable native Hardware CDC/USB Serial-JTAG early so all subsequent identification and failure events are observable without depending on the display. LILYGO's board configuration explicitly supports Hardware CDC/JTAG. citeturn131497search0
4. **Initialize I2C conservatively.** Bring up GPIO2/3 and perform a read-only address scan. Expected addresses are `18,20,28,34,51,55,5A,6B` hexadecimal. Missing or additional devices should be logged, not “fixed” by immediately toggling unknown power rails. citeturn143316view3
5. **Configure charging before lengthy powered operation.** Identify BQ25896, read its status/configuration, and constrain fast charge to the board-approved value. LILYGO says its library sets 750 mA and warns that the uninitialized/default charger behavior can be around 2 A; this is a high-priority safety configuration. citeturn143316view3turn474242search0
6. **Read the fuel gauge without programming OTP.** Use BQ27220 status/voltage/current/state-of-charge functions first. Treat OTP configuration as a manufacturing-only action unless a separately reviewed calibration procedure explicitly requires it. citeturn474242search1
7. **Initialize XL9555 cautiously.** For the agreed lower bank, leave haptic, amplifier, radio, GNSS and NFC domains disabled until needed. Do not write upper-bank bits 8-15 as a blanket output register until the LILYGO/Meshtastic mapping discrepancy has been resolved on the exact PCB.
8. **Initialize shared SPI at a conservative speed.** Use a lock/mutex or equivalent ownership primitive. Confirm every CS is high, then initialize one client at a time. Per-device SPI frequency/mode settings should be transaction-scoped. Meshtastic's current display settings use a substantially higher display write rate than many radio/storage operations, reinforcing the need for per-client configuration. citeturn546577view0
9. **Bring up the display without relying on a nonexistent ESP reset pin.** Configure ST7796U through CS38/DC37, then enable AW9364/backlight only after the controller is initialized. citeturn143316view3
10. **Bring up controls.** Configure rotary A/B/center inputs and TCA8418 IRQ. Keyboard power/reset must remain gated behind revision validation because the expander mapping is disputed. The TCA8418 interrupt is active-low/open-drain. citeturn474242search2turn546577view0
11. **Bring up SD with disposable media first.** Enable the validated SD power path, keep other SPI CS lines high, mount a test card, create/write/read/verify a disposable file, flush it, unmount it, and only then test power cycling. Never remove SD power while mounted or while writes are pending.
12. **Bring up audio muted.** Configure ES8311 and I2S first, set conservative output levels, and enable NS4150B last. Meshtastic's implementation uses an active-high expander amplifier enable; disabling the amplifier promptly when audio is inactive also reduces unwanted noise and power consumption. citeturn546577view0turn514347search0
13. **Bring up haptics at minimum duration.** Initialize DRV2605 over I2C, then enable its power path only for a short, low-risk identification pulse. citeturn474242search3
14. **Bring up GNSS/NFC only after their expander controls are validated.** GNSS uses MIA-M10Q on GPIO4/12 plus PPS13; NFC uses shared SPI and, provisionally, IRQ5. citeturn143316view0turn474242search6
15. **Bring up LR1121 last among hazardous peripherals.** Enable radio power, allow the rail to settle, perform a deliberate reset, wait on BUSY, and issue a read-only LR11xx version query. Configure the 3.0 V TCXO and DIO-based RF switch exactly as proven implementations do. Start in standby/receive-only mode. citeturn663100search1turn637488search0turn546577view0
16. **Do not transmit during basic acceptance.** Only after the radio identity, antenna, intended band, matching network, and lawful test conditions are known should a transmission be attempted. The LR1121's silicon-wide frequency capability is not evidence that every Pager antenna/RF path is safe or certified for every band. citeturn540508view0

**Shutdown proposal.** Stop RF activity; put the radio in a documented low-power state; flush and unmount SD; mute codec and disable amplifier; stop haptic output; blank/backlight-off and sleep the display; stop GNSS/NFC if not required for wake; then disable validated switched domains. A complete “off” test must be performed without USB connected because LILYGO states that USB prevents full shutdown. citeturn143316view3

**Brownout/data-loss risks.** The highest-confidence risks are SD corruption if storage power is removed before unmount/flush, charge-current misconfiguration if BQ25896 is left at an unsuitable default, bus contention when multiple shared-SPI devices are simultaneously selected, audible transients or high current if the speaker amplifier is enabled before the codec is stable, and boot failure or incorrect flash-voltage behavior if strap/eFuse settings are modified. citeturn143316view3turn856374view0turn555628search23

## Proven firmware and driver evidence

LILYGO's primary software source is **LilyGoLib**, which includes the Pager board definition, hardware documentation, examples and factory-firmware references. The repository is MIT licensed. The quick-start instructions provide a specific `LilyGo-T-LoRa-Pager` board selection and radio-revision choices, and specify Arduino-ESP32 3.3.11 or newer in the current documentation. citeturn161074view0turn131497search0

LILYGO also publishes merged factory-image naming for the radio variants, including `tlora-pager-lr1121-factory-xxxx-0x0.bin`. That is strong evidence that the manufacturer has an LR1121-specific factory build path, although the mere presence of a binary does not prove complete support for every peripheral or manufacturing revision. citeturn493987search6

**Manufacturer code/configuration evidence**

| Source | URL / location | Relevant evidence | Revision status |
|---|---|---|---|
| LilyGoLib | `https://github.com/Xinyuan-LilyGO/LilyGoLib` | Manufacturer library and board support; MIT license. citeturn161074view0 | Current public repository; exact retrieved HEAD SHA was not exposed and is intentionally not fabricated |
| Pager hardware doc | `https://github.com/Xinyuan-LilyGO/LilyGoLib/blob/master/docs/hardware/lilygo-t-lora-pager.md` | Current component list, GPIO assignments, I2C addresses, expansion mapping, electrical/power notes. citeturn143316view3turn143316view0 | `master`, retrieved 2026-12-08 |
| Pager quick start | `https://github.com/Xinyuan-LilyGO/LilyGoLib/blob/master/docs/lilygo-t-lora-pager.md` | Board menu, radio revision choices, USB mode, CPU 240 MHz, recovery sequence. citeturn131497search0 | `master`, retrieved 2026-12-08 |
| Pager schematic artifact | `https://github.com/Xinyuan-LilyGO/LilyGoLib/blob/master/schematic/T-Lora%20Pager%20V1.0%20SCH%2025-06-13.pdf` | Confirms existence/name of V1.0 schematic artifact. citeturn509774view0 | Filename `T-Lora Pager V1.0 SCH 25-06-13.pdf`; internal pages not visually relied upon here |
| Factory firmware README | `https://github.com/Xinyuan-LilyGO/LilyGoLib/blob/master/firmware/README.md` | LR1121 and SX1262 factory image naming and recovery images. citeturn493987search6 | Current public file |
| Third-party compatibility | `https://github.com/Xinyuan-LilyGO/LilyGoLib/blob/master/docs/third_party.md` | Pager-tested libraries including TCA8418, RadioLib, SensorLib, ST25R3916 RFAL, LVGL, audio packages. citeturn493987search2 | Current public file |

LILYGO's tested third-party list records, for the Pager, RadioLib 7.7.1, SensorLib 0.5.0, TCA8418 1.0.2, LVGL 9.6.0, ESP8266Audio 2.4.1, NimBLE 2.5.1 and ST25R3916-NFC-RFAL 1.0.1 among other dependencies. This is useful compatibility evidence but should not be interpreted as an ABI guarantee for a different toolchain revision. citeturn493987search2

**Meshtastic.** Current Meshtastic firmware has an explicit `variants/esp32s3/tlora-pager/` target. Its `variant.h` agrees with LILYGO on the core ESP32-side pins for display, radio, SD CS, encoder, keyboard interrupt/backlight, audio and GNSS; it is also a principal source of the XL9555 upper-bank contradiction described earlier. citeturn546577view0

Relevant files are:

- `https://github.com/meshtastic/firmware/blob/develop/variants/esp32s3/tlora-pager/variant.h`
- `https://github.com/meshtastic/firmware/blob/develop/variants/esp32s3/tlora-pager/platformio.ini`

The PlatformIO configuration currently uses the `t-deck-pro` base board definition, a 16 MB partition configuration and Pager-specific build defines/dependencies. Exact dependency commits visible in that configuration include ESP8266Audio commit `343024632ee78d6216907b2353fc943a62422d80`, PCF8xRTC commit `efe1d9c92f79d8413f8ac4e9bdce0c48410600de`, a BQ27220 dependency at `07d92be846abd8a0258a50c23198dac0858b22ed`, and RotaryEncoder at `da958a21389cbcd485989705df602a33e092dd88`. citeturn546577view3

Meshtastic's protobuf board enumeration assigns `T_LORA_PAGER = 103`. Its current device documentation lists T-LoRa Pager as an ESP32-S3/LR1121-supported device. However, Meshtastic's own history includes hardware-specific Pager fixes, including an SPI-sharing fix for SX1262/SD, demonstrating that a board's inclusion in the project is not equivalent to proof of every peripheral/revision combination. citeturn654508search7turn420570search8turn555628search23

Meshtastic also has an NFC alignment audit pinned to firmware commit `62df860` which observed that the Pager variant defined ST25R3916 pins but did not yet have corresponding full driver/library integration at the audited state. This is a useful distinction between **pin-definition existence** and **working feature support**. citeturn555628search8

Meshtastic firmware is GPL-3.0 licensed; code copied or adapted into another distributed firmware must be reviewed for license compatibility rather than treated as a pin-map-only public-domain source. citeturn265594search2turn265594search3

**MeshCore.** MeshCore's official flasher configuration contains T-Pager LR1121 firmware options, including an LR1121 Ripple GUI build and an LR1121 Ripple GUI build with data on SD, with file patterns containing `Ultra-TPager-LR1121`. Current MeshCore releases reached 1.19.0 on December 3, 2026. citeturn654508search5turn265594search11

That support should not be overstated as universal physical validation. A MeshCore issue specifically reported T-LoRa Pager LR1121 receive failures across earlier Ripple versions, with later discussion continuing to report LR1121 problems before the issue was closed in July 2026. Thus, “build exists in official flasher” and “known-good RF operation on every LR1121 Pager revision” are different evidence levels. citeturn555628search16

A dedicated community project, `CJvanSoest/meshcore-lilygo-pager-LR1121`, targets the LR1121 Pager and describes PlatformIO environments for LR1121 companion/repeater firmware, LVGL UI, GPS, microSD and battery functionality. This is valuable implementation evidence and the repository claims operation on actual Pager hardware, but it is community evidence rather than an independently witnessed hardware acceptance test. citeturn654508search2turn654508search3

MeshCore is MIT licensed. citeturn265594search0turn265594search1

**Semtech.** The authoritative low-level LR1121 driver is Semtech's `SWDR001`, covering LR1110/LR1120/LR1121; Semtech's software index currently lists SWDR001 version 2.5.3 and LR1121 transceiver microcode `SWMC021` 1.3. The API is the appropriate reference when implementing low-level radio identity, status, reset and command handling rather than reverse-engineering a community wrapper. citeturn540508view1turn663100search0

Semtech source headers identify the **Clear BSD License** in SWDR001, so individual Semtech files should retain their notices when reused. citeturn265594search16

## Hardware hazards, acceptance plan and implementation backlog

The principal unresolved hardware blocker is the **XL9555 upper-bank mapping conflict**. It directly affects keyboard power, SD detect, SD power/pull controls and external expansion. Until the exact LR1121 PCB is tested, production firmware should treat these bits as revision-dependent and refuse potentially destructive operations such as SD power switching based only on one public map. citeturn143316view3turn546577view0

The NFC IRQ discrepancy is lower risk but still important: current LILYGO and Meshtastic say GPIO5, while older LILYGO wiki material says GPIO1. A polling-mode NFC identification test followed by a controlled IRQ test can resolve it without RF transmission. citeturn143316view0turn546577view0turn930902view2

Other unresolved items are the precise ESP32-S3 module/package marking, flash/PSRAM vendors and voltage, exact discrete regulator/load-switch BOM, complete rail topology, and the hardware-reset defaults of every expander-controlled enable. These are **unknown**, not assumptions to fill with generic ESP32 development-board behavior.

**Potentially irreversible or damaging actions** include ESP32 eFuse programming; changing flash-memory voltage/security settings; BQ27220 OTP programming; full-flash erase without preserving a known recovery path; excessive battery charge current; SD power removal during filesystem activity; transmitting into an absent/inappropriate antenna or RF path; and indiscriminate XL9555 upper-bank writes while the mapping remains contradictory. ESP32 eFuses and BQ27220 OTP deserve explicit manufacturing-only APIs or should be completely absent from ordinary application builds. citeturn856374view0turn474242search1turn143316view3

**Staged physical acceptance checklist**

| Stage | Procedure | Pass criterion | Fail / stop condition |
|---|---|---|---|
| Physical identity | Photograph enclosure, PCB silk if accessible, radio module markings, antenna arrangement, factory boot screen/version and labels. | Target is traceably associated with an LR1121-marked unit; all markings archived. | Radio/PCB identity cannot be established; do not transmit. |
| Recovery | Exercise BOOT+RST into ESP download mode; verify USB serial/programmer enumeration without erasing flash. | Reliable recovery entry and exit. LILYGO documents BOOT-hold/RST sequence. citeturn131497search0 | Cannot enter recovery; stop destructive flashing. |
| MCU/memory | Read chip info, flash size/mode, PSRAM size and reset reason. | ESP32-S3; approximately 16 MB flash and 8 MB PSRAM visible as expected. citeturn143316view3 | Size/type differs materially; create separate hardware profile. |
| I2C fingerprint | Read-only scan GPIO2/3. | Expected addresses `18,20,28,34,51,55,5A,6B` found, allowing for devices legitimately powered off. citeturn143316view3 | Bus stuck low, unexpected current, or address set inconsistent with documented board. |
| Charger | Read BQ25896 state; configure charge current to <=750 mA per LILYGO; monitor battery/USB current and temperature. | Configuration accepted; current remains within intended battery/test limits. citeturn143316view3 | Unexpected multi-amp charging, overheating, unstable rail or repeated resets. |
| Fuel gauge | Read voltage/current/SOC/status only. | Stable plausible readings; no OTP write performed. | Gauge absent or write procedure unexpectedly requests OTP. |
| Expander lower bank | Exercise one agreed enable at a time with current monitoring. | Only intended domain changes. | Any unrelated rail/peripheral toggles. |
| Expander upper bank | Use continuity/voltage observation or an extremely conservative one-bit test to resolve bits 8-15 against both published maps. | A definitive per-PCB mapping is recorded. | Mapping remains ambiguous; disable SD power/keyboard-power automation. |
| Display | With all other SPI CS high, initialize ST7796U; draw solid fields/test pattern; then step backlight. | Stable 480×222 output, no bus errors, expected backlight control. citeturn143316view3 | Corruption, unexpected radio/SD selection or excessive current. |
| Rotary/buttons | Record A/B transitions and center/BOOT controls. | Correct direction and one event per detent/press after debounce. | Cross-coupling or strap interference. |
| Keyboard | After power/reset mapping is validated, initialize TCA8418 and test every key plus IRQ6. | Correct key codes and active interrupt behavior. citeturn474242search2 | Wrong expander rail or IRQ failure. |
| IMU | Identify BHI260AP and read benign sensor data. | Device ID/driver initialization and plausible stationary values. | Bus lock or unexpected reset. |
| RTC | Read/write a disposable test time and verify progression/interrupt behavior. | PCF85063A responds at `0x51`; clock advances. citeturn474242search4 | Clock stalls or GPIO1 behavior conflicts with NFC assumptions. |
| GNSS | Enable validated GNSS rail; read UART and PPS without requiring a fix. | Recognizable u-blox traffic and/or device response; PPS when conditions permit. citeturn474242search6 | Unexpected rail behavior or UART contention. |
| NFC | Enable validated NFC rail; identify ST25R3916 in polling mode first; then test IRQ5 vs GPIO1 hypothesis. | Device responds and IRQ route is empirically resolved. | IRQ route contradicts configured profile; keep feature disabled until mapped. |
| microSD | Use disposable media; mount, write known data, flush, read back/checksum, unmount, then test controlled power cycle. | Data verifies after remount; other SPI clients remain functional. | Corruption, bus collision or uncertain power-bit mapping. |
| Audio | Configure ES8311 with amplifier disabled; then enable amp at low volume and play short test tone/sample; disable amp. | Clear low-level output without persistent DC/noise/reset. | Pop/overcurrent/heating/codec instability. |
| Haptic | Initialize DRV2605; run shortest low-intensity effect. | Expected vibration only. | Continuous drive, excess current or unrelated rail activation. |
| LR1121 identity | Power radio; reset; wait BUSY; call system-version query. | LR11xx/LR1121-compatible identity and sane firmware data. citeturn663100search1 | No response, wrong radio family or BUSY stuck. |
| Receive-only RF | Configure TCXO/RF switch and listen for an authorized known signal; record RSSI/SNR and packet integrity. | Repeatable reception without TX. | Receiver nonfunctional; do not proceed to TX. |
| Authorized TX | With correct antenna or laboratory RF load, legal test frequency and initially low power, send short controlled packets. | Expected conducted/radiated result, stable current and no reset. | High VSWR/no antenna, wrong band, excessive current or regulatory uncertainty. |
| Power modes | Individually disable display, GNSS, audio, haptic, NFC, SD and radio after clean shutdown; test deep sleep and shutdown with USB removed. | No data loss; wake works; current trends toward LILYGO reference values. citeturn143316view3 | Brownout, filesystem damage, inability to wake or unexpected current. |

No row above represents a test performed during this research; it is a proposed acceptance procedure.

**Dependency-ordered implementation backlog**

| Priority | Work item | Dependency / completion gate |
|---|---|---|
| P0 | Immutable board-profile structure distinguishing LR1121 from SX1262/other variants | No mixed variant constants |
| P0 | Startup diagnostic record: MCU, flash, PSRAM, reset cause, I2C fingerprint, radio version | Runs before high-risk peripherals |
| P0 | Native USB recovery/logging | Confirm BOOT/RST recovery |
| P0 | BQ25896 safe charger initialization | Demonstrate <=750 mA configured value per LILYGO guidance |
| P0 | Shared-SPI arbitration layer | CS-high invariant and per-device transactions tested |
| P0 | XL9555 lower-bank safe driver | No upper-bank bulk writes |
| P0 | Physical resolution of XL9555 bits 8-15 | Required before keyboard/SD power automation |
| P0 | LR1121 identity + receive-only driver | `GetVersion`, reset/BUSY, TCXO, RF-switch operation verified |
| P1 | ST7796U + AW9364 display/backlight | SPI arbiter complete |
| P1 | Rotary encoder and center button | Input debounce verified |
| P1 | TCA8418 keyboard | Expander mapping resolved |
| P1 | SD storage lifecycle | Expander mapping resolved; mount/flush/unmount/power tests pass |
| P1 | ES8311/NS4150B audio | Amp-enable sequence verified |
| P1 | DRV2605 haptics | Enable behavior verified |
| P1 | BQ27220 read-only gauge integration | No OTP path in normal firmware |
| P1 | PCF85063A RTC | GPIO1 behavior verified |
| P1 | MIA-M10Q GNSS/PPS | GNSS power/reset validated |
| P2 | BHI260AP sensor support | Stable I2C baseline |
| P2 | ST25R3916 NFC | Resolve GPIO5 versus GPIO1 interrupt discrepancy |
| P2 | Sleep/shutdown state machine | All peripheral stop sequences tested |
| P2 | Runtime radio-family probe, if desired | Must not substitute for motherboard-revision identification |
| P3 | Power optimization and wake-source validation | Functional acceptance complete |
| P3 | Authorized RF transmit qualification | Antenna/band/regulatory/test setup documented |

## Source, licensing and machine-readable reference

**Primary and high-value source index**

| Source | Complete URL | Revision / location | Finding / confidence |
|---|---|---|---|
| LILYGO T-LoRa Pager product page | `https://lilygo.cc/products/t-lora-pager` | Current page retrieved 2026-12-08 | Retail variants; ESP32-S3, 16 MB flash/8 MB PSRAM, display/sensor/power/audio feature list. **Confirmed.** citeturn930902view3 |
| LILYGO T-LoRa Pager wiki | `https://wiki.lilygo.cc/products/t-lora-series/t-lora-pager/` | Current page; version-history entry V1.0 dated 2024-08-05 | Product versions, feature list, electrical details; contains NFC/expander pin contradictions versus newer sources. **Confirmed with conflicts noted.** citeturn930902view2turn420570search1 |
| LilyGoLib Pager hardware documentation | `https://github.com/Xinyuan-LilyGO/LilyGoLib/blob/master/docs/hardware/lilygo-t-lora-pager.md` | `master`, retrieved 2026-12-08 | Best current manufacturer text for GPIOs, I2C addresses, components and power enables. **Primary.** citeturn143316view3turn143316view0 |
| LILYGO schematic artifact | `https://github.com/Xinyuan-LilyGO/LilyGoLib/blob/master/schematic/T-Lora%20Pager%20V1.0%20SCH%2025-06-13.pdf` | Filename V1.0 / `25-06-13` | Establishes schematic artifact identity; internal drawing not relied on because direct PDF rendering was unavailable here. citeturn509774view0 |
| LILYGO quick-start | `https://github.com/Xinyuan-LilyGO/LilyGoLib/blob/master/docs/lilygo-t-lora-pager.md` | `master` | Board menu, LR1121/SX1262/etc. selection, USB/CPU settings and bootloader recovery. citeturn131497search0 |
| LilyGoLib firmware README | `https://github.com/Xinyuan-LilyGO/LilyGoLib/blob/master/firmware/README.md` | Current public file | LR1121-specific factory image naming. citeturn493987search6 |
| LilyGoLib | `https://github.com/Xinyuan-LilyGO/LilyGoLib` | Public repo | Manufacturer board-support software; MIT. citeturn161074view0 |
| ESP32-S3 Datasheet | `https://wiki.lilygo.cc/datasheet/esp32-s3_datasheet_en.pdf` | Espressif Datasheet v2.2; relevant pp. 3, 25, 32 in viewed document | CPU, memory, GPIO restrictions, strapping, boot/eFuse and USB information. citeturn856374view2turn856374view1turn856374view0 |
| Semtech LR1121 product | `https://www.semtech.com/products/wireless-rf/lora-connect/lr1121` | Current product documentation; datasheet release listed 2025-04-26 | Radio capabilities/orderable device. citeturn540508view0 |
| Semtech LoRa software index | `https://www.semtech.com/products/wireless-rf/software-library-protocol-solution` | Current; SWDR001 v2.5.3 | Official LR11xx driver/SDK/microcode references. citeturn540508view1 |
| Semtech SWDR001 | `https://github.com/Lora-net/SWDR001` | Current public repo | Official LR1110/LR1120/LR1121 driver. citeturn663100search0 |
| Semtech LR11xx porting test | `https://github.com/Lora-net/SWL2001/blob/master/lbm_examples/main_examples/main_porting_tests.c` | Current public file | Demonstrates `lr11xx_system_get_version()` identity/version query. citeturn663100search1 |
| TI BQ25896 | `https://www.ti.com/product/BQ25896` | Datasheet Rev. C | Charger/power-path/OTG characteristics. citeturn474242search0 |
| TI BQ27220 | `https://www.ti.com/product/BQ27220` | Datasheet Rev. A; TRM Rev. A | Battery gauge; RAM configuration and OTP capability. citeturn474242search1 |
| TI TCA8418 | `https://www.ti.com/product/TCA8418` | Datasheet Rev. G | Keyboard controller; 18 I/O, FIFO, active-low open-drain interrupt. citeturn474242search2 |
| TI DRV2605 | `https://www.ti.com/product/DRV2605` | Datasheet Rev. E | ERM/LRA haptic driver. citeturn474242search3 |
| NXP PCF85063A | `https://www.nxp.com/products/PCF85063A` | Datasheet Rev. 7.3, 2026-07-14 | RTC. citeturn474242search4 |
| Bosch BHI260AP | `https://www.bosch-sensortec.com/en/products/smart-sensor-systems/bhi260ap` | Current product page | Smart sensor hub / 6-axis motion subsystem. citeturn474242search5 |
| u-blox MIA-M10 series | `https://www.u-blox.com/en/product/mia-m10-series` | Current product page | GNSS capabilities and interfaces. citeturn474242search6 |
| ST ST25R3916 | `https://www.st.com/en/nfc/st25r3916.html` | Current product page | NFC reader functionality. citeturn474242search7 |
| Meshtastic Pager variant | `https://github.com/meshtastic/firmware/blob/develop/variants/esp32s3/tlora-pager/variant.h` | `develop`, retrieved 2026-12-08; exact HEAD SHA not exposed | Working board configuration; key corroboration and XL9555 contradiction. citeturn546577view0 |
| Meshtastic Pager PlatformIO config | `https://github.com/meshtastic/firmware/blob/develop/variants/esp32s3/tlora-pager/platformio.ini` | `develop` | Build configuration/dependencies. citeturn546577view3 |
| Meshtastic firmware license | `https://github.com/meshtastic/firmware/blob/develop/LICENSE` | GPL-3.0 | License applicable to Meshtastic firmware. citeturn265594search2 |
| MeshCore | `https://github.com/meshcore-dev/MeshCore` | Current public repo; release 1.19.0 dated 2026-12-03 | MeshCore upstream and support context; MIT. citeturn265594search1turn265594search11 |
| MeshCore license | `https://github.com/meshcore-dev/MeshCore/blob/main/license.txt` | MIT | License. citeturn265594search0 |
| MeshCore flasher config | `https://github.com/meshcore-dev/flasher.meshcore.io/blob/main/config.json` | Current public file | LR1121 Pager firmware entries. citeturn654508search5 |
| Community LR1121 MeshCore Pager port | `https://github.com/CJvanSoest/meshcore-lilygo-pager-LR1121` | Current public repo | LR1121-specific community implementation; claims UI/GPS/SD/battery operation. citeturn654508search2turn654508search3 |

**Licensing implications.** LilyGoLib and MeshCore are MIT licensed, allowing reuse subject to copyright/license-notice preservation. Meshtastic firmware is GPL-3.0 and therefore should be treated as a reference implementation unless the receiving project's distribution model is intentionally GPL-compatible. Semtech SWDR001 source carries Clear BSD notices; preserve the license conditions for any copied source. Component datasheets and manufacturer documentation are reference materials, not source-code licenses. citeturn161074view0turn265594search0turn265594search2turn265594search16

**Machine-readable findings — JSON**

```json
{
  "board": {
    "manufacturer": "LILYGO",
    "product": "T-LoRa Pager",
    "target_radio": "LR1121",
    "documented_hardware_revision": "V1.0",
    "pcb_revision_electronic_id": null,
    "confidence": "confirmed product; electronic PCB revision identification unknown"
  },
  "mcu": {
    "family": "ESP32-S3",
    "exact_module_or_package": null,
    "cpu": "dual-core Xtensa LX7",
    "max_clock_mhz": 240,
    "flash_mb": 16,
    "flash_interface": "QSPI",
    "flash_voltage": null,
    "psram_mb": 8,
    "psram_interface": "QSPI",
    "psram_voltage": null,
    "usb": [
      "USB OTG",
      "USB Serial/JTAG"
    ],
    "strapping_gpio": [0, 3, 45, 46]
  },
  "spi": {
    "sck": 35,
    "mosi": 34,
    "miso": 33,
    "clients": {
      "lr1121_cs": 36,
      "display_cs": 38,
      "nfc_cs": 39,
      "sd_cs": 21
    },
    "external_expansion_shares_bus": true
  },
  "lr1121": {
    "reset": 47,
    "busy": 48,
    "irq_dio1": 14,
    "cs": 36,
    "tcxo_volts_from_working_configs": 3.0,
    "rf_switch": "LR1121 internal DIO control",
    "initial_validation": "receive-only"
  },
  "display": {
    "controller": "ST7796U",
    "width": 222,
    "height": 480,
    "dc": 37,
    "cs": 38,
    "reset": null,
    "backlight_gpio": 42,
    "backlight_driver": "AW9364"
  },
  "i2c": {
    "scl": 2,
    "sda": 3,
    "expected_addresses": {
      "ES8311": "0x18",
      "XL9555": "0x20",
      "BHI260AP": "0x28",
      "TCA8418": "0x34",
      "PCF85063A": "0x51",
      "BQ27220": "0x55",
      "DRV2605": "0x5A",
      "BQ25896": "0x6B"
    }
  },
  "inputs": {
    "rotary_a": 40,
    "rotary_b": 41,
    "rotary_center": 7,
    "keyboard_irq": 6,
    "keyboard_backlight": 46,
    "boot": 0
  },
  "gnss": {
    "part": "MIA-M10Q",
    "uart_rx": 4,
    "uart_tx": 12,
    "pps": 13
  },
  "audio": {
    "codec": "ES8311",
    "amplifier": "NS4150B",
    "mclk": 10,
    "bclk": 11,
    "ws": 18,
    "data_pin_a": 17,
    "data_pin_b": 45,
    "data_direction_note": "verify codec/host naming against driver before implementation"
  },
  "power": {
    "charger": "BQ25896",
    "fuel_gauge": "BQ27220",
    "battery_nominal_volts": 3.7,
    "battery_nominal_capacity_mah": 1500,
    "recommended_fast_charge_ma_max": 750,
    "full_shutdown_requires_usb_disconnected": true
  },
  "expander": {
    "part": "XL9555",
    "address": "0x20",
    "agreed_lower_bank": {
      "0": "haptic_enable",
      "1": "amplifier_enable",
      "2": "keyboard_reset",
      "3": "radio_power",
      "4": "gnss_power",
      "5": "nfc_power",
      "6": "display_reset_nc",
      "7": "gnss_reset"
    },
    "upper_bank_status": "conflicting public mappings; do not use in production until physical verification"
  },
  "known_conflicts": [
    {
      "subject": "NFC IRQ",
      "newer_lilygo_and_meshtastic": 5,
      "older_lilygo_wiki": 1
    },
    {
      "subject": "XL9555 upper bank",
      "status": "LILYGO hardware documentation and Meshtastic variant disagree on keyboard/SD/external-control bits"
    }
  ],
  "irreversible_or_high_risk_operations": [
    "ESP32-S3 eFuse programming",
    "BQ27220 OTP programming",
    "unreviewed flash-voltage configuration",
    "full flash erase without recovery image",
    "SD power-off while mounted or writing",
    "radio transmission without verified antenna/band/test authorization",
    "bulk writes to unresolved XL9555 upper-bank mapping"
  ]
}
```

**Machine-readable GPIO extract — CSV**

```csv
domain,line,function,direction,active_state,recommended_start_state,evidence_status
ESP32,0,BOOT,input,low,do_not_drive,confirmed
ESP32,1,RTC_interrupt,input,unknown,input,conflicting_with_old_NFC_mapping
ESP32,2,I2C_SCL,bidirectional,NA,open_drain,confirmed
ESP32,3,I2C_SDA_and_strap,bidirectional,NA,open_drain_do_not_force_at_reset,confirmed
ESP32,4,GNSS_UART_RX,input,NA,input,confirmed
ESP32,5,NFC_IRQ,input,device_interrupt,input,conflicting_but_newer_sources_agree
ESP32,6,keyboard_IRQ,input,active_low,input_with_pullup,confirmed
ESP32,7,rotary_center,input,verify,input,confirmed
ESP32,8,BHI260AP_IRQ,input,device_interrupt,input,confirmed
ESP32,9,external_GPIO,bidirectional,NA,input_high_impedance,confirmed
ESP32,10,I2S_MCLK,output,clock,off,confirmed
ESP32,11,I2S_BCLK,output,clock,off,confirmed
ESP32,12,GNSS_UART_TX,output,UART_idle,idle_until_GNSS_powered,confirmed
ESP32,13,GNSS_PPS,input,pulse,input,confirmed
ESP32,14,LR1121_IRQ,input,interrupt,input,confirmed
ESP32,17,I2S_data,bidirectional_or_audio,verify,no_drive_until_codec_init,confirmed_pin_direction_verify
ESP32,18,I2S_WS,output,clock,off,confirmed
ESP32,19,USB_D-,usb,NA,usb_controlled,supported
ESP32,20,USB_D+,usb,NA,usb_controlled,supported
ESP32,21,SD_CS,output,active_low,high,confirmed
ESP32,33,SPI_MISO,input_or_bus,NA,all_CS_high,confirmed
ESP32,34,SPI_MOSI,output,NA,all_CS_high,confirmed
ESP32,35,SPI_SCK,output,NA,idle_all_CS_high,confirmed
ESP32,36,LR1121_CS,output,active_low,high,confirmed
ESP32,37,display_DC,output,transaction_dependent,stable,confirmed
ESP32,38,display_CS,output,active_low,high,confirmed
ESP32,39,NFC_CS,output,active_low,high,confirmed
ESP32,40,rotary_A,input,quadrature,input,confirmed
ESP32,41,rotary_B,input,quadrature,input,confirmed
ESP32,42,display_backlight,output,driver_specific,off,confirmed
ESP32,43,external_UART_TX,output,UART_idle,input_or_idle,confirmed
ESP32,44,external_UART_RX,input,NA,input,confirmed
ESP32,45,I2S_data_and_strap,audio,verify,do_not_drive_at_reset,confirmed_pin_direction_verify
ESP32,46,keyboard_backlight_and_strap,output,driver_specific,do_not_drive_at_reset_then_off,confirmed
ESP32,47,LR1121_RESET,output,active_low,deassert_high,confirmed
ESP32,48,LR1121_BUSY,input,high_busy,input,confirmed
XL9555,0,haptic_enable,output,likely_active_high,off,supported
XL9555,1,amplifier_enable,output,active_high,low,confirmed_by_working_firmware
XL9555,2,keyboard_reset,output,verify,assert_safe_reset_if_verified,supported
XL9555,3,radio_power,output,enable,off,supported
XL9555,4,GNSS_power,output,enable,off,supported
XL9555,5,NFC_power,output,enable,off,supported
XL9555,6,display_reset_NC,output_or_unused,NA,untouched,confirmed_NC
XL9555,7,GNSS_reset,output,verify,safe_reset_state_after_validation,supported
XL9555,8-15,upper_bank_mixed_functions,unknown,unknown,untouched,conflicting
```

The central implementation conclusion is that the **ESP32-side LR1121, display, encoder, GNSS, audio and shared-bus pin assignments are sufficiently corroborated for controlled bring-up**, while the **XL9555 upper bank, NFC IRQ legacy discrepancy, exact memory/device package, and detailed regulator topology remain explicit physical-verification gates**. A firmware design that encodes those uncertainties rather than silently choosing one source can bring the LR1121 Pager up safely without conflating it with SX1262 or other Pager variants.