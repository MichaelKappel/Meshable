# SD final-release recovery and lifecycle diagnostics

[Durable ledger](../../../.uai/long-term-memory.uai)

## Implemented contracts

Source 0.1.37; portal 0.1.11 unchanged. The existing session calls board relinquish before final SpiGate release. Previously a fault between successful external finish and final gate release reached IdfOfflineSdBoard but IdfPreparedSdPlatform ignored recovery in closed state. Recovery now propagates once from held or closed to PreparedSdOwner; the physical owner must inhibit external clients even after finish, and no other client may resume before session commit in the serialized dispatcher. This is not a new electrical owner, lock or interrupt binding. Session and board expose last attempted lifecycle stages on fault. Successful nested identity checks restore the outer inspection stage. Stage is not completion evidence or permission to free a handle, power-cycle or reset. Keep the graph alive until reviewed recovery.

## Research review

R02-S029/S031/S032 and R03-S033/S042/S044 received focused dispositions against actual report text and code; 137 focused, 220 triaged. Reject automatic reset/power-cycle, private flash fallback, unverified rail changes and claiming lossless live RF during offline maintenance. FatFs R0.16, 8 KiB DMA, HIL and memory budgets remain proposed or unverified. No new figure review, independent datasheet validation or exhaustive semantic review. Original reports unchanged; ledger remains heading-owned and merged sections, separate version/requirement fields and all 79 topic semantic audit still incomplete.

## Validation

Release C++ targeted run passed 21/21 including stub injections at SPI start, host start/stop, bus free, attach, card init, raw read, platform finish, and final gate release after electrical finish. The latter simulates radio_pending during owner finish and checks exact-once external latch, all fault states, retained gate inhibition and no retry. No SDK driver or electrical proof; actual owner still absent. Native build, Arduino probe and preparation blocked before compiler by missing SDK/CLI; no candidate. See [exact execution inventory](evidence/README.md#exact-log-inventory) and outer verification. Browser unchanged and not rerun after prior policy restriction; no unauthorized physical actions or publication. Comprehensive semantic review remains incomplete.

Consolidated local execution completed with exit 0: 21/21 Release C++ tests, simulator scenarios, 27/27 portal tests, 44/44 tooling tests, three JavaScript checks and handoff verification. Debug UBSan 21/21. ASan/TSan and browser not rerun. Exact logs archived. Fresh extraction results belong to the outer handoff.
