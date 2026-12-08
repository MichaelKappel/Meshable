# Fuel-gauge implementation evidence — 0.1.13

## Validation

Baseline: SHA-256-verified 0.1.12 source archive, extracted into separate staging; no Git metadata or unprocessed intake. Implemented board-local read-only BQ27220 reader and Release CTest suite, no diagnostic or portal runtime changes. Native Release build: five of five CTest suites passed; simulator ran with fake adapters. Gauge tests cover command sequence, all 12 individual read failures, every 16-bit signed current word, 256 SOC values, invalid readings, initialization/configuration/calibration checks, removal and status changes, warning bits, zero and unavailable time. Portal unittest 18/18, development tools 18/18, both Node scripts passed. `python tools/compile_probe.py` exited 2 (Arduino CLI absent). No embedded build, hardware measurement, live deployment, browser test or flashing. No new dependency. See [contract](../architecture/fuel-gauge.md#implemented-host-contract).

## Remaining evidence

CAP-04 is partially implemented in host logic only. No physical transport or actual battery data, no UI or network integration. Readiness checks do not prove safety or freshness. G0 and G1 unchanged; physical diagnostic remains prohibited. Totem and other protected anchors retained. Full browser test not rerun due to previously documented environment restriction. Website source unchanged.

Back: [progress](../../../.uai/progress.uai), [ledger](../../../.uai/long-term-memory.uai).
