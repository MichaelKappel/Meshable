# Checked presentation and native keyboard completion

Back: [durable pointer ledger](../../../.uai/long-term-memory.uai).

## Implemented contract

The research on single-owner services and bounded publication identified two existing gaps. The shared PresentationLoop previously supplied the pre-service clock to the renderer after runtime work; a native caller advancing the monitor could feed a stale observation back into the power domain. Presentation now samples after mandatory services and validates it against the shared monotonic power domain. On missing or backward time, the controller and monitor latch their clock fault and display unknown battery data without inventing a timestamp. RX, protocol processing, queue pumping and independent audio alerts continue according to their existing contracts. Synthetic callers retain the fixed virtual-time API. The native synthetic probe uses the shared checked rendering helper. The renderer's optional observation is used only for the power snapshot; no RF timing is inferred.

The existing native TCA8418 candidate now requires a monotonic caller-supplied observation before and after each synchronous I2C register read, and an explicit positive read budget. Missing, backward or late completion, changed input revision or failed SDK call quarantines the capture before dispatch. Only one register read per step; a late SDK return is not canceled and consumed FIFO bytes are not replayed. No real handle or keyboard map is supplied by main. The SDK double tests every one of the fourteen pre/post observations with missing or backward samples and seven late post-read samples, plus zero-budget denial and preserved RX/alert service. All preexisting FIFO overflow, duplicate edge, wake consumption, stale review and read fault checks remain.

The optional presentation/power path is not a production FreeRTOS owner task. No real radio, GPIO, DMA, I2C, rail, mount or flash action occurred. Time budgets are candidate inputs, not measured target deadlines. Source-level electrical claims remain gated.

## Evidence and next work

See [new research reconciliation](../research/native-research-reconciliation.md#critical-findings). The new UI and keyboard changes are a connected source-level prerequisite to verified board runtime integration. The next blocker is a genuine pinned SDK compiler and actual map/stack evidence; then safe board identification and reviewed ownership. The SDK is not installed in this environment, and no target binary is claimed. Preserve all earlier storage and network safety requirements.

## Final local verification

Final Clang Release: all 59 CTest cases passed. Portal: all 74 Python tests passed. Tooling: all 117 tests passed, including three new exact research integrity tests. All seven JavaScript suites, fourteen manual workflows, six interface frames and twenty-eight guided checkpoints passed. Full synthetic simulator scenarios and frame inspector passed. A stale predecessor version reference in the active prompt and an incorrect frame-inspector executable name in a verification invocation were corrected. No final GCC, full sanitizer, fuzz, coverage, browser, TSan or independent oracle reruns this round. Native preflight remained blocked.
