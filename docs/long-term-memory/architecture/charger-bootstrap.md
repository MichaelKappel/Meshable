# Pager charger bootstrap prototype

## Evidence and scope

Source: [LILYGO Pager hardware documentation](https://github.com/Xinyuan-LilyGO/LilyGoLib/blob/master/docs/hardware/lilygo-t-lora-pager.md) (750 mA ceiling; uninitialized charger defaults near 2 A), [TI BQ25896 SLUSC76C datasheet](https://www.ti.com/lit/ds/symlink/bq25896.pdf), revision C, sections 9.4.4–5, 9.4.7 and 9.4.21, reviewed 2026-12-04. TI specifies 64 mA increments, 2048 mA default, and ±5% charge-current regulation accuracy under specified conditions. 640 mA is a conservative proposed register setting (672 mA at +5% nominal tolerance); not a measured battery current or guarantee for all conditions. No upstream code imported. The original reports remain unchanged; see [hardware safety review](../research/pager-evidence-review.md#hardware-safety).

## Implemented host contract

[Board-local prototype](../../../firmware/boards/lilygo/tlora-pager-lr1121/power/charger_probe.hpp) uses a narrow register I/O port. The configuration routine is not invoked by the diagnostic or any physical transport. Verify documented chip part and revision in REG14; reject reset or unexpected identity before any write. Inhibit charge, OTG and battery load in REG03, preserve low nibble, avoid issuing watchdog reset; require exact readback before setting REG04 to code 10 with pulse control disabled. Read identity, controls and current back again. Return an explicit I/O or mismatch result on failure, not permission to run. Inspect is read-only. The prototype never enables charging, radio, or other peripherals. Failure may leave the physical charger in an unknown state; no physical safe-state guarantee is made. No automatic retry or watchdog reconfiguration. A reset or watchdog expiry can restore defaults, so a successful instantaneous readback is insufficient.

[Test suite](../../../firmware/tests/test_charger_probe.cpp) checks all 256 identity/control/current byte values, ordering, eight independent I/O failures, ignored writes and reset regression. This is a local test of logic, not evidence of charger behavior on a board.

## Remaining physical safety gate

G0: real SDK build of current compile-only diagnostic, no device access. G1 remains open: exact PCB/SKU and battery datasheet, vendor-reviewed power initialization and bus ownership, actual I2C binding, charger /CE and pre-host boot state, reset/watchdog persistence, charge voltage, input limits, thermal and timer protection, fault recovery and measurement plan. Do not choose watchdog policy by guesswork or disable protection to pass a test. Establish hardware current limitation and verified recovery path before powering new firmware; subsequent bench testing requires separate approval and qualified oversight. Confirm charger and current with instrumentation across reset, power cycle, USB insertion/removal, bus faults and watchdog expiry. A chip identity byte is not hardware attestation. No physical boot of the current sketch, no release approval, no flasher unlock. See [stage gates](pager-roadmap.md#stage-gates).

Back: [architecture memory](../../../.uai/architecture.uai), [risk memory](../../../.uai/risk-register.uai), [ledger](../../../.uai/long-term-memory.uai).

Current 0.1.15: diagnostic includes charger observation via a detached read-only Wire adapter; the configuration sequence remains uncalled and data writes denied. [Integration safety boundary](pager-integration.md#board-transport-and-safety). G1 remains open.
