# Meshable OS v0.1.65 — fail-closed journal slot status

[Durable ledger](../../../.uai/long-term-memory.uai)

## Implemented contract

Both SD journals now classify every unrecognized SlotState as unavailable, not as a positively invalid record. Unknown reads suppress recovered publication, preserve caller output and invalidate the observation; no replacement or no-op is allowed until a fresh verified read. An unrecognized peer status during the post-replacement scan invokes existing commit-uncertainty handling. Known invalid-record recovery remains unchanged. No record-format change, physical media proof, automatic repair or new authority.

Source: [settings journal](../../../firmware/boards/lilygo/tlora-pager-lr1121/storage/sd_settings.hpp), [workspace journal](../../../firmware/boards/lilygo/tlora-pager-lr1121/storage/sd_workspace.hpp), [settings tests](../../../firmware/tests/test_sd_settings.cpp), [workspace tests](../../../firmware/tests/test_workspace.cpp).

## Research disposition

N06-S021 (180–195) inspected for separate hardware uncertainty vs positively corrupt records and commit inhibition after dispatch. R07-S036 (340–347) reviewed for defensive boundaries; no new source or figure adjudication. No physical, cryptographic or regulatory claims accepted. Full ordered semantic audit remains incomplete.

R01–R08 focused/total: 21/22, 28/36, 19/46, 9/48, 16/46, 25/58, 16/59, 20/42. H01–H10: 5/39, 4/42, 4/42, 4/50, 4/47, 4/43, 4/29, 4/47, 4/48, 18/18. N01–N08: 4/43, 4/51, 4/32, 4/25, 4/30, 4/35, 4/29, 4/40. Inherited structural counts, not semantic coverage. 26 formal originals, two earlier reports, 147 figures, 1047 spans, 257 routes.

## Validation

Fresh GCC Release, Clang Release, GCC UBSan, Clang ASan and GCC coverage each passed 32/32 required CTest cases, inventory and simulator scenarios. Host production-line coverage 2157/2221 (97.12%), not branch, whole-codebase or target coverage. Portal 27/27, tooling 63/63, all three JavaScript suites and storage libFuzzer 20,000 runs passed. Regression components executed separately across profiles, shared suites once rather than five consolidated invocations. Chromium blocked by administrator policy; native and Arduino stopped before compilation (ESP-IDF and arduino-cli unavailable). Incoming CRC and 1113 SHA-256 entries passed; historical manifests matched 23 and 17 available paths, missing 15 and 14 with no present-file mismatches. Protected anchors, 26 formal research originals, two earlier reports, integrated backend and standalone website unchanged. G0/G1 open; installer locked. Both intake buckets placeholder-only. No device or remote operations. N06-S021 and R07-S036 inspected narrowly for uncertainty and defensive boundaries; no new routes, external claim promotion or figure audit. Full ordered semantic audit remains incomplete. See slot-state-uncertainty-proof.md and exact logs.

Tests: Four unrecognized enum values (-1, 4, 99, INT_MAX on this host) for both slot positions in each journal (16 cases), checking unavailable result and unchanged live output, no replacement before reobservation, then allowed known-state no-op. A separate post-dispatch unknown-peer injection per journal triggers commit_uncertain once and prevents retry. Prior known-invalid recovery regression still passes. Port contract only; no assertion of complete arbitrary memory fault handling. No added dependencies. Startup records retrieved in index order; task-relevant owner/source material inspected, full semantic adjudication not completed. [Exact logs](evidence/README.md#exact-log-inventory).
