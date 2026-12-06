# Meshable OS v0.1.64 — workspace encode/decode semantic parity

[Durable ledger](../../../.uai/long-term-memory.uai)

## Implemented contract

Workspace encoding now rejects invalid history kinds and network values, nonprintable contact/draft fields, duplicate network-qualified contact identities and out-of-capacity counts before journal replacement. Shared printable/history-kind predicates keep public mutation and encoding rules aligned. History text retains its existing nonempty bounded non-NUL contract (including newline); optional draft fields may remain empty. Invalid save invalidates the observation without dispatch or commit uncertainty. No schema change, cryptographic guarantee or physical durability proof; failed scratch is discarded.

Source: [workspace](../../../firmware/boards/lilygo/tlora-pager-lr1121/app/workspace.hpp), [codec](../../../firmware/boards/lilygo/tlora-pager-lr1121/storage/sd_workspace.hpp), [tests](../../../firmware/tests/test_workspace.cpp). Eight synthetic live-value mutation cases test encoder rejection and no write to either slot, no uncertainty flag, and required fresh observation. A valid history containing newline still round-trips. No new dependency or record schema. Not a general memory corruption guard; private object invariants and accessible buffers still required.

## Research disposition

R07-S036 and N06-S021 were revisited for bounded validation and pre-write safety; no external claim promoted, new routes or figure audit. Full ordered semantic audit remains incomplete.

R01–R08 focused/total: 21/22, 28/36, 19/46, 9/48, 16/46, 25/58, 16/59, 20/42. H01–H10: 5/39, 4/42, 4/42, 4/50, 4/47, 4/43, 4/29, 4/47, 4/48, 18/18. N01–N08: 4/43, 4/51, 4/32, 4/25, 4/30, 4/35, 4/29, 4/40. Inherited structural counts only; 26 originals, two earlier reports, 147 figures, 1047 spans, 257 focused routes. Hardware conflicts and physical acceptance remain unresolved. Scope: startup records read programmatically and task-relevant excerpts inspected; not full semantic adjudication.

## Validation

Fresh host profiles with 32/32 CTest, verified inventory and simulator: GCC, CLANG, UBSAN, ASAN, COVERAGE. Host line coverage: 2155/2219 (97.12%); not branch or target coverage. Portal 27/27 passed; tooling 63/63 passed; JavaScript all three suites passed; storage fuzz 20,000 runs passed. Components executed separately. Initial GCC and Clang runs failed the bringup banner assertion because its expected version was stale; corrected the assertion to the new version and forced recompilation of the stale GCC bringup object, retaining failed logs. ESP-IDF and Arduino CLI unavailable; browser blocked by administrator policy. Incoming CRC and 1093 SHA-256 entries passed; historical manifests matched 23 and 17 available paths, missing 15 and 14. G0/G1 open; installer locked. No device or remote operations. R07-S036 and N06-S021 were revisited for bounded validation and pre-write safety; no external claim promoted, new routes or figure audit. Full ordered semantic audit remains incomplete.

[Exact logs](evidence/README.md#exact-log-inventory).
