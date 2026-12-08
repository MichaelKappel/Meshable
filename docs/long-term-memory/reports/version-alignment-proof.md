# Meshable OS v0.1.60 — version alignment and verification

[Durable ledger](../../../.uai/long-term-memory.uai)

## Implemented contract

Owner requested that every continuation advance its actual version and deliver a version ZIP plus the next recursive prompt. Selected 0.1.60 after 0.1.59, using a normal patch increment rather than 0.59.1. Source version in CMake, README, Arduino diagnostic banner, compile library metadata, test expectations, separate source archive name and active memory is synchronized. Website remains 0.1.11 preview, unchanged. The outbox functionality and previous firmware behavior are unchanged; this is a private version-alignment and QA guard update, not release promotion.

`tools/verify_handoff.py` now checks an explicit `version_predecessor` reference in the active prompt, requiring an archived recursive prompt under the research directory and a numeric source version strictly greater than that predecessor. Tests accept the advance and reject equality, backward movement, missing metadata and unsafe paths. This check does not prove the selected predecessor is the immediate incoming archive: verify byte identity on pickup and rotate the pointer each round. Owner instructions now require normal patch +1, synchronized version surfaces, archived exact incoming prompt, identical embedded and standalone next prompts, version-named ZIP and full copyable final prompt. Protected Totem, Taboo and Talisman are untouched.

## Validation

Fresh GCC Release, Clang Release, GCC UBSan, Clang ASan and GCC coverage each passed 32/32 required CTest cases, inventory and simulator scenarios. Host compiled-line coverage 2138/2202 (97.09%), not branch or target coverage. Portal 27/27, final tooling 63/63, all three JavaScript suites and storage libFuzzer 20,000 runs passed. Component commands run separately across profiles, shared suites once; tooling rerun after new guard. Browser blocked by administrator policy; native and Arduino stopped before compilation (ESP-IDF and arduino-cli unavailable). No target binary or physical proof. G0/G1 open; installer locked.

Incoming outbox ZIP CRC and all 1030 SHA-256 entries passed. Two inherited historical manifests: 23 and 17 matching present paths; 15 and 14 missing respectively; no present mismatch. Both intake buckets contained only placeholders. All 26 formal research originals, two earlier reports, previous execution evidence and website retained unchanged. No new research claim, figure or semantic adjudication; retained coverage is R 357 spans /154 focused, H 405 spans /55 focused, N 285 spans /32 routes. Existing 257 focused routes retained. [Exact logs](evidence/README.md#exact-log-inventory). No public upload, deployment, flash, boot, RF, formatting or eFuse changes.
