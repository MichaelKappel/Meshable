# Workspace UI and media lease validation (0.1.20)

## Validation

Baseline: verified 0.1.19 SHA256SUMS, fresh extraction; root AGENTS, startup packet and 33 ordered records read, both handoff buckets placeholder-only. Reviewed existing workspace, settings, FS, input, runtime, presentation and diagnostic source, tests and prior specs. Native Release CTest 13/13 passed; expanded existing workspace and settings suites rather than adding empty suites. New checks cover native history/contacts/draft routing, visible plaintext warning, save-request failure retention, no queue replay, lease acquisition denied, busy exclusion, uncertain failed open, release failure and stale lease denial. Native initialization UI tests cover matching lease, card change, screen off and failed exclusive access; only one request consumed. The diagnostic exercises the history renderer using synthetic data without attaching hardware. Consolidated simulator checks passed: eight scenario groups including separate-process persistence, no replay, backup/recovery, old synthetic initialization policy, and two new native UI scenario groups. See source for assertions.

Consolidated local baseline passed: 13 Release C++ suites, 18 portal unit tests, 28 tool unit tests, two Node scripts and all eight simulator scenario groups. Independent Debug UndefinedBehaviorSanitizer build passed all 13 CTest suites.

## Blockers and scope

`python tools/compile_probe.py` returned 2 (Arduino CLI absent); `command -v` for Arduino CLI, PlatformIO and Xtensa compiler returned no paths; Arduino download hostname lookup returned no address. No authorized external SDK machine available. No actual ESP32 compilation, firmware binary, flash/RAM report, RF, charger, physical LCD/audio, SD mount/format or reflash evidence. No Git metadata. The website is unchanged; full browser not rerun. No vendor source imported. Candidate FS is not an actual physical owner; synchronous FS latency, hardware identity and positive absence classification must be implemented and tested. Current archive remains plaintext, bounded, and explicitly saved, with no native contact editing or network profile migration. No hardware operations or deployment authorized or performed.

[Durable ledger](../../../.uai/long-term-memory.uai) · [Specification](../architecture/workspace-ui-media-lease.md#implemented-host-contract)
