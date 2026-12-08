# v0.1.21 journal transaction and memory audit

## Validation

Targeted Release native build: 13/13 CTest suites passed. New cases assert exactly one acquire/release per journal operation, direct slot access rejected, identity loss before destructive open causes no write, failed release never publishes a loaded workspace or reports a successful save, and stale sessions cannot continue. Additional tests reject a preference save before loading a fresh session and reject a changed latest record until reload. Both SDK-facing storage templates are explicitly instantiated in the diagnostic; the host stub compiles them without I/O. Existing tests cover preference/workspace recovery, no replay and energy semantics. Final source regression: Release and Debug UBSan CTest 13/13 each, 18 Python portal tests, 29 tool tests (including stale-version rejection), two Node scripts, eight native simulator scenario groups; consolidated local check exit 0. Required embedded check ran the local suite then stopped with compile probe exit 2 (overall exit 1). Evidence directory stayed empty. No actual compiler output, app binary or receipt.

## Memory audit

Inspected AGENTS.md, startup packet, all 33 ordered records, protected anchors and both intake buckets (placeholders only). Replaced dated startup/status/recursive summaries; corrected obsolete no-persistence and settings-pending claims and stale ledger source identity. Prior full reports and original user research retained. Version consistency checker cannot establish semantic correctness; source-based review remains required. No completed new research reports received.

## Blockers and scope

Actual compile probe exit 2, Arduino CLI absent; PIO and Xtensa compiler absent, download hostname lookup no result. No authorized remote build machine or Git metadata. No actual SDK build, hardware boot, SD mount/format, radio, physical energy measurement or deployment. Full browser test not rerun for unchanged website. No new production dependencies. Physical G0/G1 remain open.

[Durable ledger](../../../.uai/long-term-memory.uai).
