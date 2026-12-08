# Build evidence verification proof
## Scope
0.1.5 development-only handoff derived from the inspected 0.1.4 source archive; no Git metadata. Actual portal and diagnostic source stay 0.1.4. The prior website and protected anchors are unchanged. No release unlock, live deployment, upstream code import or physical access. The exact LR1121 target remains a candidate until real SDK compilation and hardware review.
## Validation
- Native Release build with CMake and three CTest suites passed; simulator printed simulated-only traffic.
- 16 Python website tests and 13 tools unittest tests passed (seven prior wrapper tests plus six new receipt verifier tests).
- Both Node scripts passed. Receipt tests cover exact source identity, metadata, duplicate JSON keys, size limits, stale/missing/extra source entries, optional local application size/hash mismatch, and safe CLI rejection. Fixtures are synthetic, not firmware.
- `python tools/compile_probe.py` returned 2: Arduino CLI absent. No actual SDK build, device access, recovery evidence, browser test, MySQL, live host or RF verification. No actual compile receipt was received.
- The verifier checks consistency only, not authenticity or provenance. App size/hash is unchecked without separately supplied bytes. No untrusted receipt-provided path is read. The wrapper still discards temporary output.
- Packaging and handoff verification are required after this report is written; see accompanying checksums and fresh-extraction checks. Intake contains only inert placeholders; no credential values accessed or copied. Human review remains pending.
## Next action
On an authorized development computer follow the [board guide](../../../firmware/boards/lilygo/tlora-pager-lr1121/README.md) and run the real compile-only command. Verify the receipt locally and return redacted build log plus receipt; do not flash. Avoid further simulator milestones until real compiler evidence is available.
Back to [ledger](../../../.uai/long-term-memory.uai).
