# Native diagnostic resource budget and shared presentation scratch

[Durable ledger](../../../.uai/long-term-memory.uai) · [Draft continuity](draft-continuity-proof.md#implemented-contract) · [Native build route](public-native-build-route-proof.md#implemented-contract)

## Implemented contract

Native preflight is still blocked. Compared increasing the configured task stack, moving all storage to external RAM, and splitting diagnostic lifetimes while reusing one frame. Chose bounded, caller-owned presentation scratch, explicit clear before rendering (including blank fast path), and separate detached SDK interface checks. Keep the convenience value-returning wrapper for other callers. The Arduino diagnostic graph and frame are static and presentation uses the same frame for saver, history and blank checks. No assumption of PSRAM or DMA eligibility, no changed stack configuration or physical I/O. Static lifetime is appropriate for the existing single-owner diagnostic, not a reentrant or concurrent rendering API.

Native app_main separates detached interface checks from the portable synthetic graph. The exact native probe now exercises paused draft, Resume row, original network/recipient, Keep-first discard and explicit discard without queue submission. Native component compilation requests GCC stack-usage reports; inspect genuine target reports, linker map, memory placement and task high-water marks separately. No actual target report obtained; reports are not currently bound into the native build receipt.

## Resource observations

GCC x86-64 -O2, same compiler/flags and SDK doubles, before versus after individual emitted frames: native app_main 4704 -> 48 bytes, separate detached_interfaces 1136 bytes and run_with_clock 2400 bytes; Arduino core_self_test 3392 -> 816 bytes. Native render_frame 928 bytes and Arduino render_frame 960 bytes, unchanged from respective value-returning render helper frames. These are individual compiler frames, not additive or worst-case call-chain measurements. Native object data+BSS 26343 -> 26991 bytes; Arduino 44432 -> 46400 bytes. The static storage and code size tradeoff must be reviewed with actual target linker/map evidence. See STACK-FINAL in [log inventory](evidence/README.md#exact-log-inventory). No target stack savings, available RAM, timing or physical reliability claim.

## Research application

Revisited R03-S017 [analytical internal SRAM budget](../research/raw/Meshable%20OS%20Embedded%20Software%20Architecture.md#esp32-s3-internal-sram-budget-512-kib-physical-on-chip) and R03-S020 [memory pressure](../research/raw/Meshable%20OS%20Embedded%20Software%20Architecture.md#memory-pressure-and-fragmentation-control). Reuse bounded scratch, no imported code or new formal research routes. Original research counts, prior route IDs and protected anchors unchanged. Relevant records inspected, full semantic and visual/primary-source audit remains incomplete.

## Validation

Focused exact native entry and invalid clock, portable probe, Arduino stub and pager I/O 5/5; tests cover poisoned scratch, shorter content, independent frame, blank focus/data clearing, wake and wrapper equivalence. Fresh GCC/Clang Release, GCC UBSan, Clang ASan and GCC coverage 59/59 each (295/295); inventory, simulator/inspector and five executable manual workflows per profile. Host 3223/3315, simulator 1057/1075 compiled lines. Portal 36/36 and five JS suites. Both seeded Clang fuzzers completed 20000 runs each, all five local fixture oracles, four targeted TSan invocations and 93 tooling tests passed. Initial vault oracle optional inspect argument pointed at an executable instead of a directory; corrected fixed-vector check passed. Both fuzzers linked with .eh_frame_hdr diagnostics, exited successfully and completed all runs. See exact logs. Native SDK/export absent, direct Git DNS failed, Arduino absent; OpenSSL runtime and package verification differ; browser localhost blocked by administrator. No remote, hosted run, hardware or publication. G0/G1 open, installer locked. Website developer guide, status and capability registry reflect these limits, with synchronized project version.

## Next gate

Obtain actual pinned SDK execution and vetted crypto provider on authorized device-free host or authorized manual hosted CI. Review target .su, map, stack/heap budgets and placement, not just single host frames; no physical boot until independently approved. Preserve full flagship features and existing contracts.
