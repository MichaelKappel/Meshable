# Outbox last-attempt visibility — development evidence

[Durable ledger](../../../.uai/long-term-memory.uai) · [Style](../../../.uai/style.uai) · [Test plan](../../../.uai/test-plan.uai)

## Implemented contract

Private source/diagnostic 0.1.59, outbox-attempt revision; website 0.1.11 preview unchanged. `firmware/boards/lilygo/tlora-pager-lr1121/app/frame.hpp` uses the existing `Shell::status().last_tx_attempt` snapshot and `frame_delivery` mapping on row 12 of the outbox. The footer identifies the global last attempt by exact volatile local ID, even if the selected pending item differs or the queue is empty. Fresh sessions explicitly report none; no persistent receipt, selected-item status, new adapter call, network selection, RF activity, queue mutation or replay. The existing cancellation review and shortcut rows are unchanged. Only the outbox replaces the generic independent-messaging footer; screen-off behavior and other screens remain unchanged. Labels distinguish deferred/not accepted, submitted/not delivered (adapter acceptance only), rejected and uncertain/not retried. This is not a seven-state native delivery engine; no confirmed on-air transmission or recipient ACK can be inferred. The fixed 60-column logical frame remains unmeasured on hardware.

`test_pager_io.cpp` exercises both network choices: fresh session; deferred head; cancellation without rewriting historical attempt; different selected network/ID; synthetic acceptance, rejection, uncertain terminal outcome; empty queue; blank frame. Verifies complete expected text, no focus, preserved other queued item and no automatic recovery on uncertainty. Existing composer byte limits, cancellation, audio, energy, SD and RF contracts unchanged.

## Research disposition

N01-S013 (lines 125–140, [seven-state delivery honesty](../../research-reports/Meshable%20OS%20Handheld%20UX%20Design.md#63-state-driven-7-state-delivery-honesty-model)) proposes explicit evidence-bound states. This slice adopts improved visibility only, not its proposed SD-journaled reducer, exact protocol ACK semantics, RF completion, automatic drafts or hardware states. Existing N01-Q02 owner route retained. All R/H/N counts and routes unchanged; no new primary-source or figure audit. Prior composer and SDK metadata proof remains [historical](composer-byte-budget-proof.md#implemented-contract). No full semantic audit or claim of native interoperability.

## Validation

Fresh GCC Release, Clang Release, GCC UBSan, Clang ASan and GCC coverage each passed 32/32 required CTest cases, inventory checks and simulator scenarios; GCC host production-line coverage 2138/2202 (97.09%) after simulator, not branch or target coverage. Portal 27/27, tooling 62/62, all three JavaScript suites and storage libFuzzer 20,000 runs passed. Browser failed with administrator-policy block; native and Arduino stopped before compiler (missing ESP-IDF and arduino-cli). Ran component commands separately across profiles rather than five redundant consolidated check_project invocations; tooling/portal/JS shared once. No new target binary or device/public actions. G0/G1 open.

Incoming composer-budget flat archive CRC and 1015 checksums passed. Two historical manifests matched 23 and 17 present paths; 15 and 14 paths unavailable respectively, with no present mismatch. All protected anchors, 26 formal originals, two earlier reports and standalone website unchanged. Both intake buckets placeholder-only. [Exact logs](evidence/README.md#exact-log-inventory). No flashing, boot, RF, formatting, eFuse, publication or deployment. G0/G1 open; installer locked.
