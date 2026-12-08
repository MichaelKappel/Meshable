# FAT32 read-only candidate inspection

[Durable ledger](../../../.uai/long-term-memory.uai)

## Implemented contracts

Source 0.1.38, website 0.1.11 unchanged. Existing card_layout.hpp calls fat32_inspect.hpp for plausible direct BPB or single bounded MBR 0Bh/0Ch extent; exFAT 07h behavior retained. Strict subset: 512-byte sectors, power-of-two cluster size 1–64 sectors, FAT32 fields, 65525 or more clusters, bounded FAT capacity and root, hidden-sector equality, active FAT flags, primary/backup BPB agreement and FSInfo signatures with range-checked hints. 3 raw reads direct, 4 MBR (not counting CID/lease operations); FSInfo counts are hints only. Return fat32_candidate, unknown, or unavailable on failed read/lease. Extent describes container, not validated usable capacity. No FAT or root chain scan, volume health, mount, format, or authorization. Valid but unusual/dirty/damaged FAT32 may remain unknown; never infer unformatted. No physical SD owner.

## Research review

R02-S003/S010/S035 newly focused; S011/S012/S033 revised. Report's FAT16 cluster limits corrected using Microsoft FAT specification v1.03, pages 13–15 (2000), [source](https://cscie92.dce.harvard.edu/fall2025/Microsoft%20Extensible%20Firmware%20Initiative%20FAT32%20File%20System%20Specification%2C%20Version%201.03%2C%2020001206.pdf) and [Elm-Chan FAT filesystem reference](https://elm-chan.org/docs/fat_e.html). PDF extracted text available, requested page screenshots failed; no visual PDF claim. FAT32 determined by cluster count; FAT16 4085–65524, FAT32 starts at 65525. BPB/FSInfo backup details consulted. Reject report's automatic SD power-cycle, private flash fallback and unverified zero-cost FAT16 assumption. FatFs R0.16 is report recommendation; exact pinned SDK configuration unverified. 140 focused, 217 triaged. Two dedicated ledger fields added, most values remain pending; merged span and full 79-topic audit not complete. No new original figure review.

## Validation

Targeted portable and SDK-stub tests passed. Direct and MBR cases, threshold, undersized FAT, bounds, backup disagreement, invalid FSInfo, root/hidden-sector mismatch, lease loss at each read, I/O failure and native session closure exercised; exFAT regressions retained. No actual target or physical proof. Exact logs in [execution inventory](evidence/README.md#exact-log-inventory) and outer handoff.

Consolidated Release regression exit 0: 21 C++ tests, 27 portal tests, 44 tooling tests, simulator scenarios, 3 JavaScript checks and handoff verification. UBSan exit 0, 21/21. Initial combined embedded/check_project command was interrupted by execution timeout after host checks; separate final native, Arduino and candidate commands returned 1, 2, 1 respectively before compiler invocation. DNS lookup failed. No firmware artifacts generated. Website unchanged; Chromium not rerun after previous restriction. ASan/TSan not run. Full ordered memory semantic review not completed. Fresh extraction evidence is in outer handoff.
