# Section coverage and raw SD development evidence

[Durable ledger](../../../.uai/long-term-memory.uai) · [Section ledger](../research/section-coverage-ledger.md#section-registry) · [Previous proof](distributed-research-native-bus-proof.md#validation)

## Implemented contracts

- Existing v0.1.23 code, research, and memory retained. New read-only `card_layout.hpp` supports direct exFAT boot regions or a single in-bounds primary MBR type 07h extent; 25 reads maximum, no write. Rejects malformed or out-of-range entries, ambiguous/multiple partitions, GPT and other layouts from the candidate path. A valid candidate is not proof of safe whole-card initialization. No path into InitializeOffer or format.
- Detached `IdfRawReader` uses `sdmmc_read_sectors` with one 512-byte sector, checked geometry, exclusive offline authority, valid raw media lease, serialized SpiGate grant and caller-provided monotonic clock. Output unchanged on error/removal/late result; uncertain completion faults gate. SDK call remains synchronous, not cancellable or bounded by software deadline; no active-RX use. Real card owner, command timeout, DMA-capability/memory and actual SDK build are not proven.
- Section ledger inventories 357 heading-owned ranges across eight original reports (including bibliography and figures); 29 focused dispositions, 328 not fully reviewed. The focused spans also have remaining claims. All 79 prior curated routes reconciled mechanically to section entries, not an exhaustive semantic re-audit. 30 inline PNGs decoded and overview-inspected; R05 images 4–6 formula content not transcribed; R02/R08 external visual placeholders missing. All originals preserved. No complete ingestion claim.
- Coverage verifier checks unique section identity, normalized hash/span, source anchor, existing owning record, topic routes, dispositions, and actual referenced component/test paths. Does not establish accuracy. Packaging now rejects unclassified files and unexpected symlinks rather than silently dropping assets. Review new assets and explicitly allow only safe ones.

## Primary references

- [Microsoft exFAT specification](https://learn.microsoft.com/en-us/windows/win32/fileio/exfat-specification): section 10.1 recommends MBR type 07h; type alone does not prove exFAT. Existing boot-region parser reused.
- [UEFI legacy and protective MBR specification](https://uefi.org/specs/UEFI/2.9_A/05_GUID_Partition_Table_Format.html): protective 0xEE and partition boundaries; no GPT parser or GPT erase inference in this round.
- [Espressif SDMMC v5.5.6 API](https://docs.espressif.com/projects/esp-idf/en/v5.5.6/esp32/api-reference/storage/sdmmc.html): card CSD sector size and read sector count. [Shared SPI SD startup](https://docs.espressif.com/projects/esp-idf/en/v5.5.4/esp32/api-reference/peripherals/sdspi_share.html): establish CS levels and initialize SD before other device traffic; future native owner must validate against selected SDK and actual board. No upstream library or new license imported.
- Prior [decision record](../research/native-migration-decisions.md#decision-dispositions) remains current for SDK, QSPI, typed expander mapping, inhibited charger candidate, cryptography and licensing gates. No new physical evidence or final cryptographic/legal decision.

## Validation

Incoming complete handoff checksums all six passed. Targeted raw media and SDK-stub tests passed. Actual native build command blocked before compiler invocation: ESP-IDF not installed/exported (IDF_PATH and idf.py required). Arduino probe blocked: arduino-cli not installed. Xtensa, Docker and Podman unavailable; GitHub and Espressif DNS lookups returned no addresses. UBSan CTest 17/17 passed in both development and final source builds. Physical operations and publication prohibited. G0/G1 remain open and installer locked.

Final local `python tools/check_project.py`: Release CTest 17/17; simulator integration, restart recovery, backup/restore and synthetic initialization passed; portal 18/18; tools 41/41; both Node checks and handoff verification passed. Debug UBSan with `-fsanitize=undefined -fno-sanitize-recover=all` CTest 17/17. Full browser test not rerun (prior administrator navigation block, unchanged website). Actual embedded attempts above blocked; no compiler outputs. Fresh extraction and final archive evidence recorded in outer VERIFICATION.md.
