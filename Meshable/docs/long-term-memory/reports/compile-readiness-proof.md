# Compile readiness and incoming inbox proof
## Scope
Baseline: extracted v0.1.2 source ZIP; no Git metadata. Both intake buckets contain only empty .gitkeep. No credential values needed or copied. Prior site working per operator; current deployed version unknown. Protected UAIX anchors unchanged. No third-party dependencies, upstream source imports, live deployment, flash or publication.
## Implementation
- Fixed LR1121 compile configuration sourced from the tagged [Espressif boards definition](https://raw.githubusercontent.com/espressif/arduino-esp32/3.3.0/boards.txt) and [vendor guide](https://wiki.lilygo.cc/products/t-lora-series/t-lora-pager/quick-start.html). Added compile-only wrapper and explicit board guard; no upload or persistent artifact.
- Portable inbox, 16 fixed entries, FIFO, reject full, validates network and text; simulator demonstrates a fake incoming reply. No RF, authentication or storage.
- Installer clarifies serial access denied by policy, releases page explains outstanding gates; no enablement path.
## Validation
- Linux x86_64, Python 3.13.5, GCC 14.2.0, CMake 3.31.6, Node 22.16.0. Native build, three CTest suites, simulator, 15 Python portal tests, four compiler-wrapper tests and two Node scripts passed.
- Host compiler rejects SX1262-only configuration with LR1121 guard. Wrapper mock tests cover correct command, wrong installed core, missing CLI and compile failure. Actual `python tools/compile_probe.py` exits 2: Arduino CLI absent. No embedded compile, memory report or board proof.
- Chromium loopback navigation failed with ERR_BLOCKED_BY_ADMINISTRATOR. No full browser or USB test. MySQL and hosting untested; no binary, signatures, release or real protocol adapters.
- Handoff/package verification and fresh archive extraction are separate local checks; archive hashes are distributed alongside the ZIPs. Human review pending.
## Next action
Install Arduino CLI and Espressif core 3.3.0 on a development computer, run the compile-only wrapper and retain redacted compile output; confirm recovery baseline before any separately authorized physical test. Back to [ledger](../../../.uai/long-term-memory.uai).
