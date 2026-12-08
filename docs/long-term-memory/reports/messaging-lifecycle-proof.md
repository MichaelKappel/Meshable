# Messaging lifecycle uncertainty proof

[Durable ledger](../../../.uai/long-term-memory.uai)

## Implemented contract

Portable MessagingService now notifies tx_uncertain on failed start (including partial start) before checked shutdown, and on the first failed stop before release_pending. The callback must be idempotent and latch physical authorization uncertainty; repeated failed release attempts do not repeatedly notify. Busy admission with an epoch changed by admit_tx is rejected immediately rather than retained. Uncertain and unknown admission results remain uncertain even when the epoch changes. Normal confirmed switch behavior remains unchanged. Synthetic adapters may explicitly model non-RF authorization; no native RF gate or physical emission is enabled.

## Research and limitations

Revisited R06-S017/S018/S023: report proposes owner lifecycle and verified shutdown, and freeze/restore; retain explicit checked release and no automatic physical resets. The report's proposed automatic power-cycle recovery is not authorized. Existing queue semantics on deliberate confirmed switch remain a separate open design question; restored work never replays. No new regulatory or protocol claims, no new figure review, no target or physical proof. See [source](../../../firmware/core/src/messaging.cpp), [contract](../../../firmware/core/include/dualmesh/messaging.hpp), [test](../../../firmware/tests/test_messaging.cpp).

## Validation

Targeted messaging contract passed; tests use synthetic adapters that disarm on failure, verify stale queued authorization, repeated stop failures, unaffected other network, busy revocation and uncertain admission with epoch change. Complete regression evidence is inventoried in [execution evidence](evidence/README.md).
