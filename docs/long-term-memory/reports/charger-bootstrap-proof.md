# Charger bootstrap prototype proof — 0.1.10

## Scope

Baseline: inspected 0.1.9 source archive; no .git metadata. Startup order and nested instructions inspected; only root AGENTS.md. Both intake buckets contain only inert placeholders. Original reports, protected anchors, runtime portal, portable core and diagnostic sketch unchanged. Added board-local candidate charger sequence and native test; changed CMake, board guide, current typed memory, durable index/ledger, README and package naming. No credentials copied, deployment, publication, radio operation or physical flashing performed. Human review pending.

## Validation

- Linux, Python 3.13.5, native CMake/compiler and Node available. Arduino CLI, PlatformIO and ESP32 cross compiler not found. `python tools/compile_probe.py` returned blocked (exit 2); no embedded compile or binary.
- Native Release CMake build and CTest: 4/4 passed; simulator ran with fake adapters only. New charger suite tests all register byte values, I/O failure points, write/readback mismatch and simulated reset. Existing Python website tests 18/18; development tools 18/18; both Node scripts passed. Browser not rerun; prior environment restriction. MySQL not used.
- G0 and G1 remain open. The host prototype is not included in the compile-only sketch and cannot be treated as a safe hardware initialization. See [remaining safety gate](../architecture/charger-bootstrap.md#remaining-physical-safety-gate).
- Package validation performed via `python tools/verify_handoff.py` and `python tools/package.py --output` to a separate directory, fresh extraction and checksum comparison. Portal remains 0.1.8, unchanged. No redeployment necessary.

Back: [progress memory](../../../.uai/progress.uai), [test memory](../../../.uai/test-plan.uai), [ledger](../../../.uai/long-term-memory.uai).
