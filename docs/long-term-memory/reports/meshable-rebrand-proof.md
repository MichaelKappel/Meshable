# Meshable v0.1.6 rebrand and domain cutover

## Decision and scope
Operator reports meshable.org registered and selected Meshable as the new project strategy. Primary target is https://meshable.org at `/` on existing Spaceship Python hosting. Legacy https://mesh.builttoresist.com was reported working; neither current DNS/TLS nor deployment is independently verified. Public brand Meshable, firmware Meshable OS, portable engine Meshable Core, installer Meshable Flash. Keep Built to Resist attribution. Extra product/protocol names are future concepts only.

Changed portal titles, shell, hero, installer/recovery wording, console banner, version API/footer, CMake project identity, diagnostic serial banner and temporary Arduino library metadata. New distribution root `meshable-os`; deployment archive stays flat. Stable C++ namespace, header paths, Arduino library name, CMake target names and UAIX IDs remain legacy names for compatibility, preserving historical reports and links. No runtime dependency, protocol, hardware or API contract changes except portal version. Because the diagnostic sketch changed, previously generated receipts for the old source cannot validate against it. No real receipt has been received.

## Validation
Local Release CMake build and 3/3 CTest suites passed; native simulator printed simulated messages only. Python website 17/17 tests (including all seven public pages' brand, version/footer, no legacy brand/domain in rendered pages, security lock and private paths). Tools 13/13 tests (including staged metadata new domain/version); both Node scripts passed. Arduino CLI absent; actual embedded compilation, physical tests, browser smoke, DNS/TLS, live deployment, Git history, MySQL and trademark checks not performed. No credentials accessed; active intake contained only inert placeholders. All original historical reports and protected anchors preserved. The new website may be deployed by the operator following [deployment guide](../../../backend/DEPLOY.md#domain-cutover-and-rollback); keep old host intact until new HTTPS routes pass and a redirect is separately authorized.

Back: [pointer ledger](../../../.uai/long-term-memory.uai).
