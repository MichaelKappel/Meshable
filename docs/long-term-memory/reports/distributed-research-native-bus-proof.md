# Distributed research and native bus/media development evidence

[Durable ledger](../../../.uai/long-term-memory.uai) · [Research coverage](../research/distributed-research-map.md#coverage-registry) · [Prior native migration](native-migration-proof.md#validation)

## Implemented contracts

- 79 curated topic dispositions across ten active records, direct links to original report headings, reciprocal registry, minimum-topic coverage and exact report/owner/disposition agreement; original Markdown bytes and inline figures unchanged. Mechanical coverage is not an exhaustive source audit.
- `SpiGate`: serialized dispatcher admission, single outstanding transaction, radio-pending priority, explicit maximum chunk and deadline, monotonic clock, generation token, no forced release on failure. Pending radio indication comes from the future dispatcher; ISR never calls this contract. No actual scheduler or physical mutex.
- `IdfSpi`: detached native SDK queue/get-result candidate for one preconfigured full-duplex device at a time. Copies at most 512 bytes; no caller buffer lifetime dependency; descriptor remains owned until exact return, deadline failure latches gate. Zero-tick calls are not proof of bounded hardware latency; DMA memory, device configuration, task ownership and recovery still require target/bench evidence. No SD protocol or panel command/data sequencing implemented. Host test double is not SDK.
- `inspect_exfat`: positive boot-region evidence for a previously verified, bounded volume extent; 24 sector reads maximum, 512-byte scratch, both boot checksums, header/geometry consistency, lease checks before/after reads. Rejects ambiguity, corruption, wrong sector size and removal. Not partition discovery, complete filesystem verification, whole-card empty proof, or direct initialization authorization. No writer, formatter or mount.
- Native receipt verifier validates exact current inventory, target/SDK/size/header/config/log/hash consistency. Synthetic fixtures are not genuine compilation; independent signed provenance and repeat build remain open.

## Primary references

- [ESP-IDF v5.5.6 SPI master API](https://docs.espressif.com/projects/esp-idf/en/v5.5.6/esp32s3/api-reference/peripherals/spi_master.html): queue/get-result, descriptor lifetime, zero-wait result polling, and device-task ownership. Unlike queue/get-result, bus acquire requires unbounded wait in this version; no such call used.
- [ESP-IDF v5.5.6 SD SPI host API](https://docs.espressif.com/projects/esp-idf/en/v5.5.6/esp32s3/api-reference/peripherals/sdspi_host.html): separate SDSPI host on shared SPI; physical SD path not implemented.
- [Microsoft exFAT specification](https://learn.microsoft.com/en-us/windows/win32/fileio/exfat-specification), section 3 boot geometry, extended boot signatures and checksums (skip mutable VolumeFlags/PercentInUse). Conservative detection only; no exFAT implementation or licensing conclusion.

## Validation

Baseline archive SHA256SUMS passed before extraction. SDK and Arduino CLI not installed/exported; both compile attempts blocked before compiler invocation. Xtensa compiler/container runtime absent; GitHub/Espressif host lookup unsuccessful. No actual build receipt, board I/O, physical boot, flash, format, deployment, publication or release approval. G0/G1 open. Installer and website preview unchanged. Regression commands and results:

| Check | Result |
|---|---|
| `python tools/check_project.py` | PASS: Release CTest 16/16, simulator integration (screen-off/Saver, SD workspace/backup/initialization), portal 18/18, tools 37/37, two Node installer/file scripts, handoff verification |
| Debug CMake with `-fsanitize=undefined -fno-sanitize-recover=all` and UBSan linker flags, `ctest --output-on-failure` | PASS: 16/16 |
| `python tools/build_native_idf.py --evidence-dir` with new empty private directory | BLOCKED: ESP-IDF not installed/exported |
| `python tools/compile_probe.py` | BLOCKED: Arduino CLI not installed |
| `python tools/check_browser.py` | BLOCKED: Chromium `net::ERR_BLOCKED_BY_ADMINISTRATOR` on local `/install`; not a browser pass |
| Protected anchors and original research | PASS: exact prior archive and user-upload comparisons; 8 reports, 30 inline PNG figures |
| Previous durable docs | PASS: byte-identical except updated docs index |

79 topic routes in ten owning records; 34 active records; 52 checksummed durable pointers. No physical operations. Test doubles, fixture checksums and synthetic native receipt fixtures are not compiler output or hardware evidence.
