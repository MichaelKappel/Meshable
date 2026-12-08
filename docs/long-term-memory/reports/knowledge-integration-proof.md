# Knowledge integration and hardware readiness proof

## Source preservation

Baseline: Meshable 0.1.8 source archive (no Git metadata). Source 0.1.9; portal 0.1.8 and diagnostic 0.1.6 unchanged. Both conversation attachments preserved byte-for-byte as the prefix of their report copies; only a clearly separated repository metadata/backlink section appended. Embedded base64 figures retained. No external report claim promoted to tested functionality. Original inputs retained outside repository.

- `Device Overview, Architecture, and Use Cases.md`: original SHA-256 `a1b96170b1485e50155885b039218dd92fe32420fdbd6cc89760544b5240dbc5`; [durable copy](pager-feature-report.md#repository-intake-metadata).
- `LilyGO T-LoRa Pager LR1121.md`: original SHA-256 `105b08858253a0f4f851bb991e0c80ca81cc9108f14bc6a5a63b1a1053d2d4a4`; [durable copy](pager-ecosystem-report.md#repository-intake-metadata).

## Changes and boundaries

Added report synthesis, two full reports, evidence review, roadmap, verification matrix and this proof. Compacted historical narrative in typed hot records while retaining existing historical proof bodies and stable IDs. Updated board guide with manufacturer power gate; no code, firmware, website or dependency change. No secrets copied, live deployment, GitHub, USB or physical operation. No new RF or firmware support. Scope expansion is proposed, not accepted feature commitments. Actual compile and physical validation remain blocked. Full external bibliography not audited; manufacturer charger and SDK guidance checked separately.

## Validation

Local execution: 3/3 Release CTest suites; native simulator (simulated messages only); 18/18 portal unittest cases; 18/18 tools unittest cases including three new handoff checks; both Node scripts passed. `python tools/compile_probe.py` returned blocked (exit 2, missing Arduino CLI); no ESP32 build. Browser smoke not rerun due earlier policy restriction; no physical, hosting, database or RF checks. Existing source/website and simulator bytes unchanged, protected anchors byte-identical. Handoff validator checks 34 active records, 269 internal links, 20 checksummed durable pointers, complete durable-body coverage and report source prefix hashes, intake placeholder-only. Source comparison: 8 added, 33 modified, 73 unchanged, 0 removed. No Git status possible. Active .uai record bytes: 55,651 → 47,156 (15.3% reduction), including new synthesis and six durable pointers. Full reports are accessed on demand. Source proof is not a signature or certification.

Back: [pointer ledger](../../../.uai/long-term-memory.uai), [progress](../../../.uai/progress.uai).
