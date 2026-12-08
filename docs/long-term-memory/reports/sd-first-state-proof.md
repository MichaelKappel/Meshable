# SD-first preference integration proof — 0.1.18

Back to [durable memory ledger](../../../.uai/long-term-memory.uai). Baseline: complete 0.1.17 archive; owner directive to prefer SD persistent state.

## Validation

Release CTest 11/11 passed after adding the settings and journal contract. Tested every single bit of the 16-byte preference record, alternate slots, interrupted writes, corrupt/uncertain/conflicting records, generation exhaustion, unchanged saves, card swap, detached Arduino FS stub. Existing runtime tests verify all eight network/screen/Saver combinations and explicit mute suppresses PCM session while RX remains accepted; unmute restores PCM. Real host directory subprocess restore verified settings and offline network state. Consolidated `python tools/check_project.py` passed: 11 C++ suites, both original simulator scenarios, the new separate-process SD-surrogate save/restore and truncated-slot recovery scenario, 18 Python website tests, 22 development-tool tests, two Node scripts and UAIX verification. Debug UBSan (`-fsanitize=undefined -fno-sanitize-recover=undefined`) passed all 11 CTest suites. One initial I/O test failure occurred because a fault was injected when the raster cache did not require a transfer; explicitly blanking the screen forces the intended failing panel operation. Corrected test then passed; no hidden physical support implied.

## Boundary

Arduino CLI absent (compile probe exit 2); no authorized SDK-equipped host available. No physical SD, reflash, current draw, panel, audio, RF or charger validation. Candidate Arduino FS binding detached; actual card ownership and SPI latency need bench evidence. No new production dependencies or website changes. Full browser test not rerun because unchanged portal and prior policy block. Git metadata absent. Historical reports and protected anchors preserved. [Storage specification](../architecture/sd-first-state.md#physical-acceptance).
