# Flagship-first capability strategy

## Product principle

Owner directive, 2026-12-04: full support of all available LILYGO T-LoRa Pager LR1121 features across multiple networks is the defining purpose and competitive advantage of Meshable OS. Future devices should be supported by flexible modular architecture, not by limiting the flagship to capabilities common to all devices. The owner explicitly authorized modification of the protected Totem. The other protected anchors remain unchanged. The product destination is accepted; this document's implementation and acceptance details are proposed for review, not proof of hardware support.

Start with native MeshCore and Meshtastic interoperability, without restricting future networks. Shared device functions should work regardless of active network where physically and semantically applicable. A single half-duplex transceiver does not receive both networks simultaneously; no automatic forwarding, encryption downgrade or cross-network identity merging is implied. A feature may be staged for technical, regulatory, safety or dependency reasons, but not because other boards lack it.

## Capability inventory

Inventory derived from the supplied [hardware report](../reports/pager-ecosystem-report.md#hardware-architecture-and-onboard-features) and [feature proposals](../reports/pager-feature-report.md#proposed-firmware-feature-ideas). Exact board revision, electrical limits, antenna matching and driver behavior require verification; these are research-derived requirements, not independent verification of the unit. Preserve this inventory and extend it as more hardware evidence becomes available.

| ID | Hardware or system capability | Intended user-facing support / evidence | Staging |
|---|---|---|---|
| CAP-01 | ESP32-S3, flash, PSRAM | Responsive offline apps, bounded memory, persistent settings, measured resource budgets | G0–G8 |
| CAP-02 | USB-C/native USB | Safe local install, diagnostics and approved recovery; validate power/data behavior | G1/G2/G7 |
| CAP-03 | BQ25896 charger | Safe initialization, charge status, verified current and reset behavior | G1/G3 |
| CAP-04 | BQ27220 fuel gauge and battery | Measured battery level, health/status, low-battery handling and unknown-data indication | G3 |
| CAP-05 | XL9555 power/IO expander and shared buses | Correct rail sequencing, fault isolation, power budgets, no bus ownership conflicts | G1 onward |
| CAP-06 | ST7796 color LCD and backlight | Native full-color UI, brightness, display timeout, wake and readable layouts | G3 |
| CAP-07 | TCA8418 QWERTY keyboard and illumination | Full text entry, navigation shortcuts, backlight control; safe wake, no accidental sends | G3 |
| CAP-08 | Rotary encoder and buttons | Accessible focus, scroll, selection, verified power/reset/boot guidance; no unsupported button remapping | G3 |
| CAP-09 | LR1121 sub-GHz radio and antenna paths | Verified region/SKU, native peer messaging, diagnostics, legal settings, receive and ACK behavior | G4–G6 |
| CAP-10 | LR1121 2.4 GHz and other documented radio modes | Evaluate each physically supported mode, matching antenna path, protocol and peer feasibility; no unsupported S-band or LR-FHSS receive promise | G8 |
| CAP-11 | GNSS MIA-M10Q and RTC PCF85063A | Local position/time, optional sharing, offline navigation and verified fix/time status | G8 |
| CAP-12 | microSD | Local history, maps, files/media and opt-in diagnostics; removal/corruption handling, privacy and storage budget | G6/G8 |
| CAP-13 | BHI260AP motion sensor | Useful gesture/activity/wake controls with calibrated behavior; measure impact on RX and battery | G8 |
| CAP-14 | ST25R3916 NFC | User-initiated read/write of compatible tags, supported operations verified; consent and privacy | G8 |
| CAP-15 | ES8311 audio codec, mic, speaker, headphone jack | Local sound/alerts and media, controlled capture and playback; evaluate lawful interoperable voice separately | G3/G8 |
| CAP-16 | DRV2605 haptics | Configurable notifications and feedback with quiet mode | G3/G8 |
| CAP-17 | Wi-Fi and BLE | Local connectivity, companion workflows, authenticated pairing and sleep/reconnect; offline core stays independent | G8 |
| CAP-18 | Expansion header and supported peripheral interfaces | Document safe electrical/interface limits and extensible support for validated add-ons, not a promise to drive every accessory | G8 |
| CAP-19 | Power modes and peripheral gating | Measured battery life, explicit receive availability, safe sleep/wake and recovery | G1/G3/G8 |
| CAP-20 | Device software lifecycle | Reviewed firmware updates, recovery, provenance, optional OTA and security features subject to hardware and partition feasibility | G7/G8 |

All listed physical features remain unverified on the actual device. Current host-only charger and messaging components do not establish physical support. See [roadmap](../architecture/pager-roadmap.md#stage-gates) and [verification matrix](../architecture/verification-matrix.md#physical-and-release-evidence).

## Cross-network acceptance

For each capability, record applicability and evidence in offline mode, MeshCore active, Meshtastic active, and during network switching/failure recovery. Common functions such as screen, input, battery, storage, navigation and local notifications should remain usable independent of the active network when safe. Network-specific functionality must respect actual protocol semantics: address namespaces, message sizes, ACKs, encryption, privacy, band profiles and supported native operations. If not applicable or technically impossible, explain the constraint and record review; never fake a feature or silently omit it. Track actual coverage separately for each network and board. New networks extend the same inventory without forcing unsupported combinations or eliminating existing functions.

## Architecture and delivery

Keep rich board-specific drivers and UI where appropriate. Expose small capability-specific interfaces to shared applications, rather than a universal HAL that suppresses features. A second board may reuse services and supply only its own capabilities. Maintain exclusive radio ownership and preserve network-qualified identity, data and configuration. Add justified dependencies for real features after licensing and resource review. Keep G0/G1 safety gates before any physical boot, and release only independently reviewed scope with truthful feature coverage. Full flagship completion is distinct from the first safe messaging release.

Back: [Totem](../../../.uai/totem.uai), [decisions](../../../.uai/decisions.uai), [pointer ledger](../../../.uai/long-term-memory.uai).

Additional owner directive: [screen-off messaging, sounds and easy Energy Saver](../architecture/energy-saver.md#product-directive) is a primary product requirement spanning CAP-06, CAP-07, CAP-09, CAP-15, CAP-17 and CAP-19; acceptance follows [ENG-01–06](../architecture/energy-saver.md#physical-integration-and-acceptance).

0.1.18 owner SD-first preference and persistence acceptance: [storage specification](../architecture/sd-first-state.md#product-directive). Host preference journal only; history, profiles, keys and physical card remain pending.
