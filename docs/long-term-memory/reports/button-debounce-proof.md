# Rotary pushbutton debounce candidate

[Durable ledger](../../../.uai/long-term-memory.uai)

## Implemented contract

[ButtonDebounce](../../../firmware/boards/lilygo/tlora-pager-lr1121/input/button_debounce.hpp) integrates through existing [Events](../../../firmware/boards/lilygo/tlora-pager-lr1121/input/key_events.hpp) and Controller. Verified released attachment and nonzero caller-selected stability and maximum-gap intervals required; normalized Boolean samples with boot-relative monotonic milliseconds. A changed candidate needs repeated observation at least the stability interval later; repeated timestamp cannot advance elapsed time. A missing timestamp, backward timestamp or gap greater than the maximum invalidates input; no fabricated release or automatic recovery. An unrelated input revision during pending press suppresses it until a qualified release; a previously admitted held press can still release after a revision. Dispatch rebases on its own revision. Raw attachment blocks the legacy already-debounced synthetic button entry; attach also rejects a held legacy button. Recovery requires verified all-released and invalidates both raw decoders, requiring fresh attachment. First press while asleep only wakes after qualification; existing gate consumes held keys until release. No auto-repeat or long-press action, GPIO binding, hardware timing, ISR, actual polarity, or sleep/wake proof. No RF, rail, charging, destructive operations or power-off semantics. Sampling cannot establish absence of edges between observations; actual uninterrupted capture and parameters require verified owner.

## Research application

Revisited [R04-S021](../research/raw/T-LoRa%20Pager%20Hardware%20Engineering.md#84-keyboard-matrix-and-mechanical-rotary-encoder-tca8418-and-gpio40417) and [R01-S013](../research/raw/Meshable%20OS%20Handheld%20UI%20Design.md#safeguards-against-accidental-messages-pocket-typing-and-destructive-actions). Retain short button select/wake only; do not adopt proposed GPIO, hold-to-power-off, direct send or destructive gestures without review. No new route promotion or independent physical/primary-source/figure verification.

## Validation

[Button tests](../../../firmware/tests/test_button_debounce.cpp) compare all 4096 twelve-sample binary streams at four stability thresholds (196608 observations) against a separate run-length oracle. Additional tests cover invalid attach, bounce, exact threshold, revision interruption, held release, missing/rollback/gap faults and uint64 boundary. Existing [pager I/O test](../../../firmware/tests/test_pager_io.cpp) covers wake-only, legacy bypass, stale gesture discard, verified recovery. Native probe exercises synthetic samples only. GCC Release 32/32 passed after an initial fixture warning. GCC and Clang Release, UBSan and ASan each CTest 32/32 passed. Initial GCC fixture maybe-uninitialized warning corrected; first coverage command interrupted after application checks before final exit, complete rerun exited 0. Consolidated Release and clean coverage each exited 0: 32 CTest, 27 portal, 56 tooling, simulator/JS/structural. Instrumented host production lines 2115/2179 (97.06%), not full/branch/target coverage. Storage libFuzzer 20000 executions exit 0. Native and direct Arduino before/final blocked exit 1/2 before compiler. No target binary, physical, hosted, browser or TSan proof. See [exact execution logs](evidence/README.md#exact-log-inventory) for remaining profiles and final outcome.

## Remaining work

Genuine native compile and actual board identity, input continuity, clock/ISR sampling and measured bounce/gap policy, physical hardware acceptance and owner authorization. No device testing needed yet.
