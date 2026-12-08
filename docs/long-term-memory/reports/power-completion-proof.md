# Power observation completion guard

[Durable ledger](../../../.uai/long-term-memory.uai)

## Implemented contract

[Monitor](../../../firmware/boards/lilygo/tlora-pager-lr1121/power/power_monitor.hpp) now exposes `poll_checked` with an explicit post-read observation. A completed pair is staged until the clock observation after the last read. Missing or backward time latches local clock failure; elapsed age at or beyond 1000 ms discards both outcomes and reports sample timeout. Time remains millisecond-based, boot-relative when sourced by IdfClock. No arithmetic wrapping, retry within a capture, partial publication or charge authorization. The legacy one-instant `poll` is a synthetic convenience only.

[Runtime](../../../firmware/boards/lilygo/tlora-pager-lr1121/app/runtime.hpp) checks local tick time before countdown/energy changes, services logical messaging and audio, then samples again before optional power I/O; after a read it checks the fresh completion observation. Local clock fault invalidates controller and monitor domains, without suppressing independently owned synthetic services. The native compile-only probe calls `tick_checked` with its SDK-facing sampler and obtains fresh presentation time. This supersedes the tick-entry-only timing assumption; the detached probe still performs no physical power read. A synchronous I2C call may still block past its deadline; detecting late completion is not cancellation, a measured latency bound or proof of physical bus ownership. No new RF, charge, GPIO, rail, sleep, format or device operations.

## Research application

Revisited [R03-S008](../research/raw/Meshable%20OS%20Embedded%20Software%20Architecture.md#6-runtime-scheduling-model) and [R05-S015](../research/raw/Meshable%20OS%20Power%20Management%20Research.md#state-transition-guard-matrix). Retain mandatory independent logical services and guarded observations. Do not adopt an unverified actor layout, GPIO/wake/rail sequence or flash WAL; no new source or figure review, no route promotions. Actual physical scheduling and ownership are open.

## Validation

[Monitor tests](../../../firmware/tests/test_power_monitor.cpp) inject missing, backward and exactly late completion at each of 15 read positions (45 cases), and accept a final observation one millisecond inside the window. [Runtime tests](../../../firmware/tests/test_energy_runtime.cpp) check mandatory service before pre/post observations, timeout, missing pre/post time, rollback and subsequent inhibition. The existing native portable contract tests the compile-only probe. Clang Release, UBSan and resumed ASan passed 30/30 each. The ASan initial build was interrupted. The consolidated Release log reached its success message (30 CTest, 27 portal, 56 tooling, simulator/JS/structural), but the enclosing execution timed out before its exit code was recorded. Clean GCC coverage profile passed with exit 0, same counts, 2042/2106 instrumented production lines (96.96%); not full, branch or target coverage. Storage libFuzzer 20,000 executions exit 0. Actual native and direct Arduino final commands blocked exit 1/2 before compiler; initial consolidated embedded attempt interrupted before Arduino stage. Exact results are in [execution evidence](evidence/README.md) and the final plain verification record. Native/Arduino toolchains unavailable; no installable firmware, actual I2C timing or physical acceptance. Full semantic rereview remains incomplete.

## Remaining work

Obtain authentic native compile first. Implement actual serialized peripheral owner and bounded worker, verify handle continuity and physical clock/SDK behavior, measure timing and safety, then native protocol engines and secure SD persistence. Never flash the compile-only probe.
