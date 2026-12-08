# Linked sender history navigation — unpublished development 0.1.115

[Durable ledger](../../../.uai/long-term-memory.uai)

## Implemented contract
From a selected inbox sender, Confirm enters exact sender/network/origin scope, then Confirm enters the retained workspace history for that scope. The existing bounded history includes matching received and queued entries; queued is not delivery evidence. No SD reads, writes, RF, queue changes or automatic marking. Back restores the prior scoped inbox cursor and query, then Back leaves scope using the original filter. No clear-all from linked history. A changed workspace revision invalidates the selected entry; explicit browsing reselects. Existing received-only reply opens a new blank draft; queued items cannot reply or replay. A paused/active draft or absent workspace prevents the link. No workspace format change. Python page aliases unchanged. No verified physical implementation.

## Validation
Fresh Clang Release CTest 59/59. Extended controller assertions cover exact network/address isolation, prior cursor/query/unread restoration, stale review and history revision, queued reply rejection, and fresh blank RX draft. Nine executable manual scenarios pass, including new sender history example. Six recorded interface screens and 24 guided checkpoints match simulator. Portal Python 67/67; seven JS suites pass. Backend manifest regenerated for 0.1.115. The pinned native build tool's preflight failed because IDF_PATH and idf.py were unavailable. No target, physical, browser or fresh fuzz evidence; no live host access, publication, deployment or dispatch.

## Next gate
Continue unpublished development towards a flashable candidate. Compile genuinely on an authorized SDK host, validate exact PCB/variant safe boot, power and recovery, then integrate verified peripheral ownership. Do not promote the synthetic diagnostic or unlock the installer without applicable gates. Continue connected host UI improvements where those dependencies block; no routine public check-in.
