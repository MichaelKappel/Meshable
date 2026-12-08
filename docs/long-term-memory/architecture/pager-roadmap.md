# Meshable hardware delivery roadmap

Status: proposed implementation sequence, informed by operator requirements and supplied reports; no new hardware functionality in this update. First target only: LILYGO T-LoRa Pager LR1121. Preserve dependency-free portal, C++17 portable core, and private source distribution. The product destination is complete flagship hardware support across multiple networks, initially Meshtastic and MeshCore, not a general RF research toolkit. See [owner-directed strategy](../decisions/flagship-capabilities.md#product-principle).

## Stage gates

| Gate | Deliverable | Exit evidence | Current |
|---|---|---|---|
| G0 | Real compile-only diagnostic | Exact core/FQBN, compiler log, size report, verified receipt and private app binary | Blocked: SDK absent |
| G1 | Safe board bootstrap and recovery | Exact SKU/PCB, charger initialization and verified limit/fault state; reviewed bus/rail ownership; approved recovery image, backup and rollback plan | Host-tested candidate charger and read transport; no safe board owner; G1 open |
| G2 | First physical no-RF board test | Approved bench procedure, USB log, safe charger readback, repeatable reboot and recovery | Pending G0/G1 and separate authority |
| G3 | Usable color UI and controls | Display, keyboard, encoder, backlight, battery/charge indicators; no accidental send on wake; repeatable power measurements | Host-tested Shell/input; physical display and key mapping pending |
| G4 | MeshCore native messaging | Approved region/profile, send/receive/ACK with real peer, repeated ACK cycles, loss and timeout behavior | Proposed |
| G5 | Meshtastic native messaging | Native peer interoperability, addressing, channel/security semantics, tested size and ACK handling | Proposed |
| G6 | Unified messaging | Manual exclusive radio selection, network-labelled inbox, contacts, per-protocol settings, truthful delivery status | Host release-failure contract and integrated network-qualified draft/inbox tested; physical gate open |
| G7 | Release and browser installer | Correct flash segments/offsets, board match, integrity/authenticity, recovery, browser USB and operator approval | Locked |
| G8 | Complete flagship capability coverage | Every documented hardware capability tracked with evidence, network applicability, measured resource budgets and explicit review; no omissions for portability | Staged; not implemented |

G0 can proceed without physical hardware. G1 safety design may proceed alongside G0; G2 never precedes G1. No schedule promised. A failed gate is recorded, not bypassed. Manual switch first; hybrid scheduling/bridging requires independent timing and consent evidence.

## Capability requirements and acceptance

The owner accepts full hardware coverage as the product destination; the IDs below are staged implementation requirements, not completed support. OPT IDs retain their stable labels but no longer imply optional hardware coverage. Estimates are qualitative; prioritize proof over feature count. Source references: [feature proposals](../reports/pager-feature-report.md#proposed-firmware-feature-ideas), [hardware overview](../reports/pager-ecosystem-report.md#hardware-architecture-and-onboard-features), [evidence review](../research/pager-evidence-review.md#evidence-conflicts).

| ID | Priority / gate | Requirement | Acceptance / negative case |
|---|---|---|---|
| SAFE-01 | P0 G1 | Safe charger initialization, actual board verified | Correct configured/read-back current at or below manufacturer ceiling; on error enter safe reviewed state; no unsafe boot or release |
| SAFE-02 | P0 G1 | Exact LR1121 SKU and restore path | Confirm revision, radio band, partitions and approved recovery image; no cross-variant image |
| HAL-01 | P0 G1 | Shared bus and peripheral rail ownership | Board adapter owns SPI/I2C/expander; no simultaneous bus transfers or unverified pin writes; error path leaves known safe state |
| UI-01 | P1 G3 | Color interface, keyboard, encoder | Readable 480×222 layout, focus/navigation, compose/cancel/send explicitly; wake keystroke cannot transmit |
| PWR-01 | P1 G3 | Fuel gauge, charge status, low-battery warning | Compare gauge with controlled cycle, handle read failure as unknown; one merged battery feature, not duplicate implementations |
| PWR-02 | P1 G3 | Keyboard and display backlight | Configurable timeout, wake behavior, no unintended transmission, current measurements |
| PWR-03 | P1 G3 | Charge and power feedback | Correct state indication; confirm supported power button semantics; no false charging display |
| PWR-04 | P1 G3+ | Sleep and BLE policy | Display off preserves active messaging and sounds; obvious reversible Energy Saver; measure RX/ACK, alerts, current, BLE reconnect if supported; no deep-sleep claim without evidence |
| RF-01 | P0 G4/G5 | Real LR1121 adapter and legal profile | Correct verified RF path, profile and hardware region; repeated RX/TX with authorized test peers; no RF in diagnostic |
| NET-01 | P0 G4 | MeshCore interoperability | Repeat send/receive/ACK beyond first message; test timeout, duplicate and failed send; distinguish accepted vs delivered |
| NET-02 | P0 G5 | Meshtastic interoperability | Known peer exchange, channel identity, native encryption semantics and failure handling |
| NET-03 | P0 G6 | Exclusive network switching | Confirmed release before start; failed stop or failed start cleanup blocks further starts and submissions; explicit recovery; report periods not listening |
| MSG-01 | P1 G6 | Unified inbox and contacts | Network-qualified identities, preserve provenance and status, no silent overwrite; durable history later with retention and privacy |
| CFG-01 | P1 G6 | On-device configuration | Validated settings, separate protocol identities/keys, no credential logs; persist only after storage design |
| FLASH-01 | P0 G7 | Official firmware first | Device/version selection, automatic verified artifact download, explicit USB permission, progress, safe failure, no mandatory upload |
| FLASH-02 | P0 G7 | Restore and rollback | Correct board, signed or otherwise approved provenance, offsets and image layout verified; recovery exercised before release |
| DIAG-01 | P1 G3+ | Recovery help and optional diagnostics | Verified button guide, non-sensitive bounded logs; no remote telemetry default |
| OPT-01 | P2 G8 | GPS/RTC and offline maps | Location opt-in, valid fix/time status, SD failure safe; offline route/maps licensed and resource budgeted |
| OPT-02 | P2 G8 | NFC and IMU | User-initiated NFC, no ambient sensitive capture; motion wake must not lose required RX; verify each driver separately |
| OPT-03 | P3 G8 | Audio and 2.4 GHz | Separate feasibility and interoperability tests, no voice or simultaneous band promise; regional compliance |
| OPT-04 | P3 G8 | OTA, secure boot and power optimization | Signed update, recovery and key custody; irreversible eFuse changes not authorized; measure workload battery and latency |

See [charger prototype](charger-bootstrap.md#implemented-host-contract) and [remaining safety gate](charger-bootstrap.md#remaining-physical-safety-gate).

## Design ownership

Use existing cooperative C++ core and adapter contracts; do not introduce RTOS tasks or generalized HAL hierarchies until a real need. Board-specific PMIC, expander, display and input code stays in board layer. Shared bus ownership in platform/board adapter. UI consumes capabilities and state; it cannot bypass safety or radio arbitration. Protocol adapters preserve native identity, channel, encryption and ACK semantics; no bridge by default. Add only dependencies justified by a physical slice and pin license/version after checking upstream. Keep all logs local by default; avoid message bodies, keys, location or NFC identifiers in diagnostic evidence.

## Installer and distribution

Portal stays 0.1.8 during this source-only knowledge update. Preserve device-first installer and locked empty catalog. Proposed publication contract: verified board identifier and version; explicit install vs update artifact layout; size/hash and approved provenance; separate recovery guidance; release withdrawal; browser compatibility, permission and failure tests. Use a simple local release catalog before MySQL only if justified by real publishing needs. Do not package report corpus or private device evidence in website ZIP. Do not present third-party factory recovery images as Meshable firmware. See [distribution](../decisions/distribution.md#package-boundaries).

Back: [report synthesis](../../../.uai/report-synthesis.uai), [architecture memory](../../../.uai/architecture.uai), [pointer ledger](../../../.uai/long-term-memory.uai).

NET-03 host contract: [radio lifecycle](radio-lifecycle.md#contract-and-failure-paths). Not a completed G6 gate.

See [full capability inventory](../decisions/flagship-capabilities.md#capability-inventory) for the expanded scope beyond the initial requirements; [network acceptance](../decisions/flagship-capabilities.md#cross-network-acceptance) applies at each relevant gate. G7 may deliver a clearly scoped reviewed release before G8, but must not be marketed as complete flagship support.

[Current integration slice](pager-integration.md#implemented-host-contract): G0 still blocked, G1 open, G3 logical application tested without physical display, G6 simulated application flow tested. Full 20-group flagship inventory remains in scope.

Owner-directed [Energy Saver and screen-off messaging](energy-saver.md#product-directive) applies to all gates; see [ENG-01–06](energy-saver.md#physical-integration-and-acceptance).

0.1.18 owner SD-first preference and persistence acceptance: [storage specification](sd-first-state.md#product-directive). Host preference journal only; history, profiles, keys and physical card remain pending.
