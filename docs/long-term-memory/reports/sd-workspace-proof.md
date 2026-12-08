# SD workspace integration proof — 0.1.19

Authority: local source and executed tests; no embedded, physical or deployment approval. Human review pending. [Durable ledger](../../../.uai/long-term-memory.uai). [Contract](../architecture/sd-workspace.md#implemented-host-contract).

## Validation

Baseline: source v0.1.18 SHA256SUMS verified and archive freshly extracted. AGENTS, startup packet and all 33 ordered records read; Content/Improvement contain only inert placeholders. Protected anchors and original reports preserved. No Git metadata. Native C++ Release tests include archive codec corruption (one bit in each of 5,087 bytes), valid-CRC malformed fields, distinct network contacts, explicit draft restoration without queueing, generation collision/exhaustion, changed media-content guard, torn write recovery, detached FS, overflow without lost mandatory alerts, and existing energy/power/radio regressions. Native simulator scenarios include process restart, both preference and workspace recovery, backup/restore with exact bytes, no auto transmission, screen-off incoming archive and notification request. Backup tests verify exact bytes, tamper, manifest traversal, nonempty destination, oversized source, symlink and unexpected file rejection. Host test result details below. No tests with real messages or keys.

## Boundaries and blockers

Arduino CLI missing; compile-only probe exit 2; download host lookup returned no address. No external authorized SDK machine available. No actual ESP32 binary or flash/RAM report, board revision/schematic or safe charger/recovery evidence, card/media identity, physical SD mount, power interruption/reflash, radio, sound, or measured energy savings. Browser not rerun (website unchanged and prior policy block). No deployment, publishing or flashing. No imported production libraries. No automatic profile activation, native protocol configuration, encrypted state, autosave, physical display workspace UI, or migration implementation. Old preference format remains intact; the new workspace format is distinct. Actual FAT32 durability and shared SPI performance must be measured. Candidate SD pin map and shared SPI sequence researched; no physical binding. [Physical SD owner](../architecture/sd-workspace.md#physical-sd-owner-and-acceptance).

## Initialization offer validation

Owner requested firmware offer SD initialization if wrong format. Implemented synthetic classification/review/confirmation policy and terminal integration. Native test covers all ineligible media states, eligible unformatted/unsupported, no lease, confirmation without review, wrong phrase, asleep, no exclusive-ready, cancellation, changed media lease/classification, removal/reinsert and one-shot consumption. Integration scenario additionally covers active-network denial, explicit screen-off cancellation and one accepted synthetic request while offline. No real classification, filesystem format, data deletion or physical SD action. Future SD-06 acceptance pending. [Policy and physical requirements](../architecture/sd-workspace.md#owner-directed-sd-initialization).

## Executed local baseline

Release CTest 13/13; Debug UndefinedBehaviorSanitizer CTest 13/13; 18 portal Python tests, 28 development-tool tests, two Node checks and six native application scenarios (messaging, screen-off, preference persistence, workspace persistence, backup recovery, initialization offer) passed. UAIX verification: 34 active records, 39 durable hashes, intact original report bodies. Actual compile probe exit 2 (Arduino CLI absent). Browser not rerun; no physical data.
