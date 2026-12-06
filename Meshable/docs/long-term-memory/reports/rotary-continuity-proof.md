# Rotary phase continuity candidate

[Durable ledger](../../../.uai/long-term-memory.uai)

## Implemented contract

The existing [Events](../../../firmware/boards/lilygo/tlora-pager-lr1121/input/key_events.hpp) now requires caller-verified phase/orientation, an attachment timestamp and a nonzero maximum sampling gap. Every attached raw phase sample checks optional time, monotonic order and elapsed gap before decoding. Missing time, rollback or gap strictly greater than the configured limit invalidates both input decoders and the controller input domain. Equal timestamps and the exact maximum gap are accepted; unsigned subtraction occurs only after ordering check. No automatic recovery, stale detent or inferred edge. Legacy synthetic detent requests are rejected while raw capture is attached; internal decoded detents still pass through Controller. The pure [Quadrature](../../../firmware/boards/lilygo/tlora-pager-lr1121/input/quadrature.hpp) algorithm and exhaustive phase oracle remain unchanged. Independent raw button and encoder clocks are checked per stream, not a proof of common time or uninterrupted physical capture. The native probe uses deliberately synthetic phase timestamps, not physical GPIO. No unverified pins, ISR, sleep, transmit or device operations.

## Research application

Revisited [R04-S021](../research/raw/T-LoRa%20Pager%20Hardware%20Engineering.md#84-keyboard-matrix-and-mechanical-rotary-encoder-tca8418-and-gpio40417) and [R01-S013](../research/raw/Meshable%20OS%20Handheld%20UI%20Design.md#safeguards-against-accidental-messages-pocket-typing-and-destructive-actions). Preserve full net quarter-step navigation, wake-only key and explicit send confirmation. Sample continuity is an additional conservative engineering guard, not a verified physical timing value from these reports. No new route promotion, figure inspection or primary-source review. Full semantic audit incomplete.

## Validation

[Pager I/O contract](../../../firmware/tests/test_pager_io.cpp) tests legacy bypass, missing/rollback/excess-gap at all four phase positions (12 fault cases), cross-decoder quarantine, verified recovery and exact gap at UINT64_MAX. Existing 917504 phase oracle and 196608 button comparisons retained. GCC and Clang Release, UBSan and ASan each 32/32. Initial parallel sanitizer commands interrupted; resumed builds passed. Consolidated Release and coverage each exit zero, 32 CTest, 27 portal, 56 tooling, simulator/JS/structural checks. Coverage 2121/2185 (97.07%) instrumented production lines only. Storage libFuzzer 20000 executions exit zero. Native and Arduino before/final blocked before compiler exit 1/2. Browser, TSan, hosted CI and physical acceptance not run. Fresh extraction results in final plain verification. See [exact execution evidence](evidence/README.md#exact-log-inventory) for all completed, interrupted and blocked checks. No physical or target proof.

## Remaining work

Genuine pinned SDK compile, actual GPIO/clock/ISR ownership, verified phase and measured sample intervals, cross-stream ordering and uninterrupted physical capture. No hardware test requested yet.
