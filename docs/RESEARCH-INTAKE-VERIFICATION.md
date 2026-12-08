# Research intake verification — December 6, 2026

Private source/diagnostic 0.1.59; website 0.1.11 preview unchanged. Research and tooling update only.

## Fresh evidence

- All five host build/CTest profiles (GCC Release, Clang Release, UBSan, ASan, GCC coverage) passed 32/32, and required inventories and simulator scenarios passed in all profiles. Coverage after simulator 2131/2195 (97.08%), compiled production lines only; the initial CTest-only coverage was 2081/2195 (94.81%).
- 27 portal tests, 62 tooling tests (six new research verifier tests), all three JavaScript checks and 20,000 storage fuzz executions passed separately.
- Consolidated Release rerun was interrupted by execution timeout during portal tests; no consolidated pass claimed. Optional Chromium failed with ERR_BLOCKED_BY_ADMINISTRATOR for loopback URL; full browser proof absent.
- Native compile attempted; ESP-IDF missing/not exported. Arduino compile attempted; arduino-cli missing. No target binary, boot, RF, hardware, eFuse, formatting, deployment or publication performed.
- Incoming outer archive CRC and 970 SHA256 entries passed. Historical manifests in docs/github-import/v050-outer-handoff and handoff-evidence have 15 and 14 missing historical paths respectively, retained unchanged. No current checksum mismatch.
- Original R/H corpora preserved; eight exact N reports and 44 inline image payloads preserved, 285 ordered heading spans inventoried, 32 focused strategies in 10 owners. Structural verification is not comprehensive semantic or figure review. Two public SDK documentation checks only; independent verification of other claims remains pending.

[Current integration](long-term-memory/research/returned-reports-integration.md#focused-owner-routes) · [Exact logs](long-term-memory/reports/evidence/README.md#exact-log-inventory) · [Progress](../.uai/progress.uai)
