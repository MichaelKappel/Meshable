# Mounted VFS shared recovery boundary

[Durable ledger](../../../.uai/long-term-memory.uai)

## Implemented contracts

Source 0.1.39; portal 0.1.11 unchanged. Native VfsJournalSlots now accepts SessionAccess rather than arbitrary MediaAccess. Settings and workspace share the same mounted owner and generation. Unverified missing, failed open/stat/read/write/sync/close or loss of identity marks session invalid; subsequent claims fail, including sibling journals and newly constructed slots sharing it. Positive missing and observed invalid contents remain separate. Session invalidates on stale CID, observation/release failure or abandonment, rejects all-zero and all-FF CID; exact-once logical recovery callback must inhibit clients even after relinquish. A held VFS or session destructor latches recovery without logical/physical release. Owner must outlive the graph. Descriptor close is attempted once for housekeeping; may itself flush buffered writes, no physical cancellation guarantee. No actual mount, native hardware owner, automatic cleanup/reset/format or cryptographic protection. Arduino diagnostic VFS counterpart unchanged. No schema migration; CRC detects corruption, not authenticity.

## Research adjudication

R02-S017 and R07-S026 newly focused; R02-S009/S018 revised and dedicated fields populated. Original report suggests CRC32C, TLV and GCM; actual fixed IEEE CRC32 schema is not that design. Preserve existing records until explicit authenticated migration. Report claim that commit marker placement ensures power-loss safety not established; Espressif [v5.5.6 filesystem considerations](https://docs.espressif.com/projects/esp-idf/en/v5.5.6/esp32s3/api-guides/file-system-considerations.html#fatfs) describes FAT sudden-power-off vulnerability. Exact pinned FAT VFS reference page could not be retrieved. No guarantee of crypto erase from unlinking or overwriting a file; no 100% identity recovery claim. 142 focused, 215 triaged; no new figure inspection, merged span review and full semantic audit incomplete.

## Validation

Targeted native-probe executable passed before final abandonment addition; initial CTest filter selected no tests, preserved in log. Final consolidated regression exit 0: 21 C++ Release tests, 27 portal tests, 44 tooling tests, simulator, three JavaScript checks and handoff verification. UBSan 21/21 including abandonment. Fresh extraction evidence belongs in outer handoff. Native, Arduino and candidate commands exit 1, 2, 1 before target compiler; DNS exit 2. No target or physical proof. Host tests exercise failed write-open, unverified missing, invalid directory, stale identity and release fault. Short-read/write, fsync/close failures not directly injected; code latches these outcomes. [Exact execution inventory](evidence/README.md#exact-log-inventory).
