# Meshable OS v0.1.62 — fixed-text view boundary

[Durable ledger](../../../.uai/long-term-memory.uai)

## Implemented contract

FixedText::view returns an empty view for an out-of-capacity raw length; valid_nonempty explicitly rejects zero, oversize and embedded-NUL logical data before adapter publication. Invalid received sender/body faults the adapter, invokes uncertainty handling and attempts shutdown without publishing caller output. This is defensive metadata validation, not repair, secure erase, authentication, or a guarantee against arbitrary memory corruption.

Source: [FixedText](../../../firmware/core/include/dualmesh/messaging.hpp), [MessagingService](../../../firmware/core/src/messaging.cpp), [tests](../../../firmware/tests/test_messaging.cpp).

## Research disposition

R07-S036 exact original lines 340–347 reviewed narrowly for bounds checks before access. Existing routes preserved. Cryptographic wipe, authentication, secret placement, compiler and physical safety remain open. No independent external claim or figure review. R01–R08 focused/total: 21/22, 28/36, 19/46, 9/48, 16/46, 25/58, 16/59, 20/42. H01–H10: 5/39, 4/42, 4/42, 4/50, 4/47, 4/43, 4/29, 4/47, 4/48, 18/18. N01–N08 focused routes/total: 4/43, 4/51, 4/32, 4/25, 4/30, 4/35, 4/29, 4/40. Inherited structural counts only. Existing board, RF and battery-model conflicts remain open.

## Validation

Fresh GCC Release, Clang Release, GCC UBSan, Clang ASan and GCC coverage each passed 32/32 required CTest cases, inventory and simulator scenarios. Host compiled-line coverage 2142/2206 (97.10%), not branch or target coverage. Portal 27/27, tooling 63/63, all three JavaScript suites and storage libFuzzer 20,000 runs passed. Component commands run separately across profiles, shared suites once. Browser blocked by administrator policy; native and Arduino stopped before compilation (ESP-IDF and arduino-cli unavailable). No target binary or physical proof. G0/G1 open; installer locked. Incoming ZIP CRC and 1062 checksums passed; historical manifests matched 23 and 17 available paths, missing 15 and 14 respectively. Protected anchors, 26 formal research originals plus earlier two reports and website unchanged. R07-S036 reviewed narrowly for safe bounded view and decoded text validation; no new route promotion, figure audit or complete semantic audit. See fixed-text-view-proof.md and exact logs.

Targeted host cases: 240 embedded-NUL positions plus zero, cap+1 and SIZE_MAX lengths for each of two fields (246 cases total). Verify exact unchanged caller sender/body/network, uncertainty callback and confirmed synthetic shutdown. This does not alter valid text, FIFO or wire semantics. Empty defensive view alone is not validation of optional fields. Both intake buckets contain only placeholders. Exact incoming prompt preserved. Full ordered semantic adjudication remains incomplete; this round inspected task-relevant original and owner material rather than claiming complete review. No dependencies added, no device or remote operations. [Exact logs](evidence/README.md#exact-log-inventory).
