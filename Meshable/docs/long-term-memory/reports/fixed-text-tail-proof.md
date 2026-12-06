# Meshable OS v0.1.61 — bounded-text normalization

[Durable ledger](../../../.uai/long-term-memory.uai)

## Implemented contract

Successful FixedText assignment validates before mutation, copies the logical bytes before clearing every unused byte (including self-subviews), and preserves the whole field on rejection. Valid decoded adapter sender/body fields are normalized before publication; malformed input still faults under the existing contract. Ordinary buffer normalization only: not secure zeroization, cryptographic key custody, or a guarantee for arbitrary direct writes to public fields.

Source: [FixedText](../../../firmware/core/include/dualmesh/messaging.hpp), [MessagingService](../../../firmware/core/src/messaging.cpp), [messaging contract tests](../../../firmware/tests/test_messaging.cpp). The change is allocation-free and bounded by existing field capacities. Copy-before-clear preserves aliasing within the field; no change to length limits, wire encoding, queue behavior or TX admission. Normalization cannot remove other copies, padding, stack remnants, storage or secret buffers; no promise of optimizer-resistant wipe or physical timing.

## Research disposition

Revisited R07-S036 (embedded C/C++ secure coding) from the exact original: bounds checking and explicit memory handling support the narrow normalization rule. Constant-time cryptographic verification, secure wipe, secret placement, compiler hardening and static analysis are separate unresolved work. No new route or figure review; no independent primary-source verification of external claims. R01–R08 focused/total: 21/22, 28/36, 19/46, 9/48, 16/46, 25/58, 16/59, 20/42. H01–H10: 5/39, 4/42, 4/42, 4/50, 4/47, 4/43, 4/29, 4/47, 4/48, 18/18. N01–N08 focused routes/total: 4/43, 4/51, 4/32, 4/25, 4/30, 4/35, 4/29, 4/40. These are inherited structural counts, not comprehensive review. Existing board, regional RF and model conflicts remain open.

## Validation

Fresh GCC Release, Clang Release, GCC UBSan, Clang ASan and GCC coverage each passed 32/32 required CTest cases, inventory and simulator scenarios. Host compiled-line coverage 2141/2205 (97.10%), not branch or target coverage. Portal 27/27, tooling 63/63, all three JavaScript suites and storage libFuzzer 20,000 runs passed. Component commands run separately across profiles, shared suites once. Browser blocked by administrator policy; native and Arduino stopped before compilation (ESP-IDF and arduino-cli unavailable). No target binary or physical proof. G0/G1 open; installer locked. Incoming ZIP CRC and 1047 checksums passed; historical manifests matched 23 and 17 available paths, missing 15 and 14 respectively. Protected anchors, all 26 formal research originals plus earlier two reports and website unchanged. R07-S036 reviewed narrowly for fixed-text handling; no new route promotion, figure audit or complete semantic audit. See fixed-text-tail-proof.md and exact logs.

Incoming v0.1.60 flat CRC and 1047 checksums passed; historical manifests 23 and 17 present matches, 15 and 14 missing respectively. Both intake buckets placeholder-only. Exact incoming prompt archived and source version advanced by one patch. Corrected stale GitHub import instructions to reflect the flat two-tree archive and current version. No new dependency or device action. No physical, release or cryptographic proof. Full semantic audit, full ordered human review and primary-source/figure review remain pending. [Exact logs](evidence/README.md#exact-log-inventory).
