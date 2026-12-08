# Official release first installer

## Decision and implementation
Operator requested an installer like MeshCore and Meshtastic, not a manual file upload. The actual prior portal contained a local checksum file picker on /install. Reviewed https://meshcore.io/flasher (embedded flasher at https://flasher.meshcore.io/), https://flasher.meshtastic.org/ and https://meshtastic.org/docs/getting-started/flashing-firmware/; selection by device, firmware/role/version and optional custom files informs the new workflow. Meshable live URL was inaccessible to web retrieval; operator reported using the page. No upstream code or firmware imported.

Changed [installer](../../../backend/app/templates/install.html), [HTTP adapter](../../../backend/app/interfaces/http.py), CSS, JS, tests and [deployment guide](../../../backend/DEPLOY.md). File picker moved to [optional utility](../../../backend/app/templates/file-check.html) at /tools/file-check. Current release state is empty, source and portal 0.1.7; diagnostic and core unchanged (diagnostic 0.1.6). No USB permission or writes; no fake firmware releases. External links are for the original projects, not Meshable firmware.

The earlier supplied server log showed a self-importing Passenger startup file; the packaged entry point already loads the app factory directly. Do not include raw log or host account path in packages.

## Validation
18 Python portal tests, 13 Python tool tests, 3 native Release CTest suites and both Node scripts passed. Browser attempt returned ERR_BLOCKED_BY_ADMINISTRATOR at loopback; no layout/USB proof. No embedded compiler, physical testing, firmware binary, hosting changes or publication. Intake buckets placeholder-only; no Git metadata in source archive. Human review pending.

Back: [pointer ledger](../../../.uai/long-term-memory.uai), [durable index](../index.md).
