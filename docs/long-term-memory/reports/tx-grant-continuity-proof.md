# TX grant continuity

Durable pointer: [ledger](../../../.uai/long-term-memory.uai).

## Implemented contract

Owner activated v136 continuation. Preserve all four products and all 20 [flagship capability destinations](../decisions/flagship-capabilities.md#capability-inventory). Capture both network TX authorization epochs in resume review and revalidate the active grant after submission. Changed epoch retires the exact affected ID: reported acceptance becomes uncertain, definitive rejection remains failed, and busy cannot retry under a changed grant. Request checked shutdown; failed release remains quarantined. Preserve no replay and independent RX/alerts. No RF, ACK or delivery proof; actual serialized authority must capture transient loss.
Both active and inactive adapter grants bind resume review; zero means unknown and must not be reused as an authorized grant. A change after submission triggers checked shutdown even if the callback reports a definitive refusal. Busy is retired as a failure, not retried. Existing admission and release contracts remain; no new wire acknowledgements or physical RF authorization. Simulator fault injection is synthetic only.

## Research and alternatives

Focused native P04/P05 protocol event and ownership sections support distinguishing admission, acceptance and delivery. Actual native delivery events remain unimplemented. Binding just the active network would leave stale approval when an inactive grant changes; a pre-call check alone misses callback drift. Reuse current queue review, retirement and release boundaries rather than introduce a second submission path. Full startup semantic, visual and rights adjudication incomplete; no vendor code imported.

## Verification

Five final host profiles (GCC and Clang Release, Clang ASan/UBSan, GCC coverage) passed 59/59 each, 295 executions. Each passed full simulator and wire inspector, 21 executable manual workflows, six recorded screens and 40 guided checkpoints. Both seeded fuzzers completed 20000 runs each; four instrumented TSan contracts and five local fixture oracles passed. Portal 89/89 and seven JS suites passed; exact loopback website identity and installer lock passed. Compiled production host lines 4253/4343 (97.93%); simulator 1083/1101 (98.37%); not branch or target coverage. Native preflight blocked by absent IDF_PATH/idf.py; pinned Git lookup failed DNS, no Docker/Podman. Chromium blocked by administrator policy. Tooling and final archive results recorded separately. Prior results historical.
Focused tests cover both networks, five callback dispositions, both release outcomes, stale review and independent screen-off RX/alerts. Actual synthetic regional admission ledger retains its charged airtime across reconfiguration and rejects rearming uncertain acceptance. New executable manual exercises stale review, one uncertain acceptance, and no replay. Connected GitHub returned earlier v124 and failed run 48175193861; exact remote identity unknown. No push, dispatch, deployment, hardware operation, installer unlock or firmware release. Logs in [execution inventory](evidence/README.md#exact-log-inventory).
