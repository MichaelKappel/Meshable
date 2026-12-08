# Radio lifecycle validation — 0.1.11

## Scope

Baseline: 0.1.10 source archive extracted separately. Read root AGENTS and startup order; no nested instructions or Git metadata. Both intake buckets contain only inert placeholders. Changed core lifecycle contract, simulator, diagnostic sketch and corresponding tests; aligned diagnostic/build metadata and source package version. Preserved charger prototype, original research and earlier proof reports, portal runtime and protected anchors. No upstream code, dependency, credentials, hardware or live hosting access. Human review pending.

## Validation

- Release CMake build and CTest: 4/4 passed; native simulator executed with fake adapters. Messaging suite now exercises failed stop, partial start, failed cleanup, blocked submission and switching, repeated explicit recovery and queue order. Existing charger/inbox/host sketch suites pass.
- Python 3.13.5: 18 website tests, 18 tools tests passed. Both Node test scripts passed. Browser not rerun (previous environmental restriction); MySQL unused.
- Arduino CLI and PlatformIO absent. `python tools/compile_probe.py` returned exit 2 (blocked). No embedded compile, hardware safety or RF evidence. New diagnostic source is compile-only and not safe to boot on physical Pager. Vendor pin documentation reviewed; schematic inaccessible, no verified exact PCB or recovery.
- Handoff validator: 34 records, 337 local links, 24 checksummed durable pointers. SHA-256 manifest and both ZIP integrity checks passed. Fresh source extraction reran all 4 native suites, 18 portal tests, 18 tool tests, both Node scripts and handoff validation successfully. Compared to 0.1.10 source ZIP: 2 added, 36 modified, 82 byte-identical, 0 removed; protected anchors and original reports byte-identical. Website archive byte-identical to 0.1.10 distribution; no site redeploy required. See [contract](../architecture/radio-lifecycle.md#contract-and-failure-paths) and [remaining safety gate](../architecture/charger-bootstrap.md#remaining-physical-safety-gate).

Back: [progress](../../../.uai/progress.uai), [test memory](../../../.uai/test-plan.uai), [ledger](../../../.uai/long-term-memory.uai).
