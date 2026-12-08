# Pager evidence review

## Sources and authority

- [Feature report](../reports/pager-feature-report.md#key-findings-and-pain-points): user-supplied needs and proposed acceptance tests; reviews are not device measurements.
- [Ecosystem report](../reports/pager-ecosystem-report.md#hardware-architecture-and-onboard-features): user-supplied BOM, RF constraints, firmware comparisons, embedded figures and source list. Treat all third-party claims, runtime estimates, dates and compatibility as reported unless separately verified.
- [Manufacturer hardware reference](https://github.com/Xinyuan-LilyGO/LilyGoLib/blob/master/docs/hardware/lilygo-t-lora-pager.md) and [quick start](https://wiki.lilygo.cc/products/t-lora-series/t-lora-pager/quick-start.html): checked 2026-12-04 for power, shared buses and SDK constraints; mutable upstream documents, pin a revision before implementation. [Factory firmware](https://github.com/Xinyuan-LilyGO/LilyGoLib/blob/master/firmware/README.md) is a recovery lead, not a validated restore on the operator's unit.
- [Current board guide](../../../firmware/boards/lilygo/tlora-pager-lr1121/README.md), [sketch](../../../firmware/boards/lilygo/tlora-pager-lr1121/bringup/bringup.ino), [core header](../../../firmware/core/include/dualmesh/messaging.hpp) and [compile wrapper](../../../tools/compile_probe.py): implementation authority. The sketch initializes USB serial and fake protocol logic only; it does not initialize the charger. No actual firmware, real protocol integration or physical evidence exists in this checkout.

## Hardware safety

Manufacturer reference identifies a 1500 mAh battery, BQ25896 charger and BQ27220 fuel gauge. Uninitialized charger may default to 2 A; manufacturer calls for 750 mA or less, with a conservative target below that ceiling and verified register readback. This is a release-blocking safety issue, not merely a UI improvement. Do not flash or boot the existing diagnostic on the physical Pager: it has no PMIC initialization. Compile-only use remains permitted. Verify actual cell/revision, vendor setup, fault handling, safe initial charger state and behavior across reset before any approved physical test. Do not guess PMIC register values or write to unknown hardware. Never change battery chemistry, charging limits or protection as a convenience feature.

Manufacturer documents a shared SPI bus and I2C peripheral bus, including XL9555 expander power control. Board adapter owns all pin mappings and bus/rail transitions; never let UI or network adapters manipulate them directly. Start peripherals disabled where supported by verified board design. Audit vendor board initialization for hidden radio or other side effects.

## Evidence conflicts

| Topic | Report claim or tension | Resolution / boundary |
|---|---|---|
| SDK | Ecosystem report says 3.3.11+; existing wrapper pins 3.3.0 | Official quick start states 3.3.0-alpha1 or later; vendor library path and older PlatformIO path differ. Preserve compile-only baseline; test and pin a compatible vendor-library set separately. No silent upgrade. |
| Power | Feature report proposes suspending radio, deep sleep or motion wake | Messaging must remain available when display is off; do not suspend RX by default. Measure missed packets, current and BLE reconnect separately. |
| Battery | Reports describe 5–10 h active, 12–18 h idle and fast charge | Anecdotal, not a Meshable benchmark. Do not promise runtime or calibrate SOC from voltage alone; verify gauge and compare against controlled charge/discharge measurements. |
| Buttons | Feature report suggests exact positional labels and shutdown actions; ecosystem describes wake-only PWR | Verify schematic and actual controls; no positional recovery instructions or shutdown promise until confirmed. |
| RF | Silicon supports multiple bands, but board SKU and antenna matching vary | LR1121 is half-duplex; one receive profile at a time. No simultaneous reception claim, no satellite capability claim; verify SKU and legal regional profile. |
| Crypto | Feature report suggests radio hardware AES | Protocol-specific security is an interoperability contract. Do not replace protocol crypto or use hardware AES as a generic compatibility claim. |
| OTA | Report mixes HTTPS/TFTP | Signed, authenticated updates with recovery/rollback only if implemented later; no TFTP recommendation. |
| Ecosystem | Report describes upstream fixes, products and paid features | Research leads only; verify exact revision and license before relying on code. |
| Figures | Two embedded figures in ecosystem source | Retained intact as report artifacts, not benchmark proof. |

## Integration leads

Investigate [LilyGoLib](https://github.com/Xinyuan-LilyGO/LilyGoLib), [vendor third-party set](https://github.com/Xinyuan-LilyGO/LilyGoLib-ThirdParty), [Meshtastic firmware](https://github.com/meshtastic/firmware), [MeshCore](https://github.com/meshcore-dev/MeshCore), [LR1121 community port](https://github.com/CJvanSoest/meshcore-lilygo-pager-LR1121), and [Trail Mate](https://github.com/vicliu624/trail-mate) for integration boundaries and known device behavior. No source imported, no licensing decision. Investigate reported MeshCore ACK-cycle hang with repeated alternating send/receive tests; verify exact upstream issue before citing a fix. Factory UI is a reference for usable hardware coverage, not a component copied into Meshable. Other OSes and security toolkits are comparison material, not project scope.

Back: [report synthesis](../../../.uai/report-synthesis.uai), [risks](../../../.uai/risk-register.uai), [pointer ledger](../../../.uai/long-term-memory.uai).
