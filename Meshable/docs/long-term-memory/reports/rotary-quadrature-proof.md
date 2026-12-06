# Rotary quadrature candidate

[Durable ledger](../../../.uai/long-term-memory.uai)

## Implemented contract

The existing [Events](../../../firmware/boards/lilygo/tlora-pager-lr1121/input/key_events.hpp) uses a bounded [Quadrature](../../../firmware/boards/lilygo/tlora-pager-lr1121/input/quadrature.hpp) decoder for raw, serialized two-bit phase observations. A caller must verify the mechanical detent phase and orientation before attach. Four legal net quarter-steps returning to that anchor produce exactly one logical detent. Equal samples have no effect, backtracking cancels, and diagonal transitions discard the partial path and require a new observed anchor. Input revision changes discard partial movement, including sleep/wake/other input. A full detent passes through the existing Controller navigation gate; rotation does not wake or confirm. After dispatch rebase the decoder on the current revision at the same anchor. Out-of-range phase invalidates Events; external loss invalidates the decoder, and recovery requires verified all-released and a fresh encoder attach. No GPIO/ISR, actual wiring, physical detent phase, sampling/debounce timing, edge loss detection beyond observable invalid transitions, or physical acceptance. Repeated or aliased physical transitions cannot be reconstructed from samples. This is not a physical worker or a guarantee of lossless motion.

## Research application

Revisited [R04-S021](../research/raw/T-LoRa%20Pager%20Hardware%20Engineering.md#84-keyboard-matrix-and-mechanical-rotary-encoder-tca8418-and-gpio40417) and [R01-S013](../research/raw/Meshable%20OS%20Handheld%20UI%20Design.md#safeguards-against-accidental-messages-pocket-typing-and-destructive-actions). Adopt the four-state net-quarter-step direction only; actual GPIO40/41/7, hardware phase, FN mapping, gestures and debounce remain unverified. Do not adopt automatic power-off, direct-send or wake by rotation; existing wake-only key and explicit send/destructive confirmations remain. No new figure or primary-source review or route promotions. Preserve original evidence.

## Validation

[Quadrature contract](../../../firmware/tests/test_quadrature.cpp) compares 917,504 observations against a separate path/backtrack oracle: every seven-sample sequence, four anchors, both orientations. Also tests interruption at all four partial positions per anchor/orientation, invalid sample and fresh attach. [I/O integration](../../../firmware/tests/test_pager_io.cpp) tests consecutive detents, rocking, sleep, wake, reverse and recovery. The [native probe](../../../firmware/native-idf/main/native_probe.hpp) exercises the same synthetic raw input while asleep. Targeted GCC Release 3/3 passed. Required CTest inventory expands to 31. See exact [execution evidence](evidence/README.md#exact-log-inventory). GCC and Clang Release, UBSan and ASan each passed 31/31 CTest. Consolidated Release and clean GCC coverage each exited 0 with 31 CTest, 27 portal, 56 tooling, simulator/JS/structural. Instrumented compiled production lines 2079/2143 (97.01%), not full/branch/target coverage. Storage libFuzzer 20,000 executions exit 0. Native and direct Arduino before/final blocked before compiler exit 1/2. No native binary, physical, browser, TSan or hosted CI verification. Fresh-extraction evidence is retained separately in plain handoff files; verify actual outcome.

## Remaining work

Obtain genuine target compile and board evidence. Verify actual quadrature topology and polarity, phase at mechanical detents, sampling/edge capture and timing, encoder button debounce and independent worker/dispatcher. Do not bind physical pins or enable device operations without separate authority.
