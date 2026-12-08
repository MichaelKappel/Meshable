# Bounded logical display strip presentation

[Prior resource proof](native-resource-budget-proof.md#implemented-contract) · [Durable ledger](../../../.uai/long-term-memory.uai)

## Implemented contract

Actual ESP-IDF remains absent; public CI requires owner authorization. Compare retaining the full 16-scanline scratch, a full framebuffer or external PSRAM, and smaller synchronous stripes reusing the existing presenter. Select four scanlines: a 480-pixel RGB565 buffer is 3840 bytes instead of 15360 bytes (75% less pixel scratch). A full stable refresh now takes 56 pixel writes instead of 14, plus existing visibility/brightness calls. The port consumes/copies synchronously before returning; no SPI/DMA eligibility, elapsed time or task deadline is asserted. This is a resource and work-per-service bound, not a physical driver.

Capture one row of text and its trusted focus at the first strip, finish all four strips from that capture, and only then commit the row to the cache. A newer frame remains eligible for later redraw; rotation among rows avoids restarting the same row indefinitely. Already visible frames may show intermediate rows; no atomic full-screen refresh. Sleep hides the panel, cancels partial work, invalidates all cache and bottom-fill state, and makes no pixel writes while blank. Wake keeps the panel hidden until a stable current frame has been completed. A changing frame can delay visibility; measure wake latency on target. A failed port write latches a fault and attempts to hide; physical state cannot be guaranteed if hiding also fails. The existing presentation loop runs messaging, timers, power and audio before optional display work. The full-tile helper remains for host use; the presenter no longer stores a full tile. Arduino compile-only diagnostic uses the new bounded strip contract. Native SDK panel binding, scheduling, physical key/display coherence and safe electrical ownership are pending.

## Resource and equivalence observations

Actual GCC x86-64 sizeof(Presenter): 16208 -> 4776 bytes (11432 bytes saved, 70.5% lower). Pixel buffer: 15360 -> 3840 bytes. This is not target RAM placement, runtime latency or cumulative stack proof. [Size experiment](evidence/v0.1.100/SIZE.txt). Old and new independently compiled raster helpers produced byte-identical RGB565 output across 1530 byte/style/focus combinations and the full prior reference PPM matched exactly. [Raster comparison](evidence/v0.1.100/RASTER-ORACLE.txt). Targeted tests cover captured-row coherence, blank cancellation, hidden refresh, all replacement glyphs, semantic focus, fault latch, and existing messaging/audio/Saver combinations; [focused tests](evidence/v0.1.100/FOCUSED.txt).

## Research and next gate

Revisited R03-S017 and R03-S020 SRAM and fixed-capacity memory passages from the original embedded software architecture report. The original budget and DMA recommendations remain research rather than measured target values. No imported code, new research route or comprehensive semantic/figure/primary audit. The next priority remains actual native compilation, vetted provider, safe physical board bootstrap and native protocols. Keep installer locked; no remote, CI dispatch, hardware or deployment authority. Website controls/developer manual/status/capability and all version surfaces synchronized.

## Validation

Fresh GCC/Clang Release, GCC UBSan, Clang ASan and GCC coverage: 59/59 each (295/295); inventory, simulator/inspector and five extracted manual scenarios per profile passed. Host coverage 3243/3335, simulator 1057/1075 compiled lines. Portal 38/38 and five JS suites passed. Five local oracles, both seeded 20000-run fuzzers and four targeted ThreadSanitizer checks passed. Fuzzer linker diagnostics about .eh_frame retained despite successful runs. Native preflight blocked by absent ESP-IDF/export, direct Git DNS failed, Arduino absent; OpenSSL runtime/package discrepancy persists. Chromium localhost navigation blocked by administrator policy. Exact current logs in [evidence inventory](evidence/README.md#exact-log-inventory). No target, physical, hosted execution, remote changes or deployment.
