# Contributing to Meshable OS

Meshable is a multi-platform, standalone communications operating system. We welcome contributions to the shared project, including device drivers, native protocols, accessibility, power management, security, recovery, documentation and tests. The initial flagship is the LILYGO T-LoRa Pager LR1121; additional devices should extend the ecosystem without reducing existing device capabilities.

Start with the [repository-root contributor guide](../CONTRIBUTING.md) in the combined export or the [public contributor hub](https://meshable.org/contribute). The selected public source-review tree does not include private engineering records; the following full-handoff instructions apply only to maintainers who have those records.

## Development workflow

1. Read [AGENTS.md](AGENTS.md), [.uai/startup-packet.uai](.uai/startup-packet.uai), and the active records in [.uai/index.uai](.uai/index.uai) in exact order. Inspect the affected implementation, tests and original evidence.
2. Discuss substantial changes before implementation; use a focused branch and submit a pull request against the maintainer-selected integration branch.
3. Include a clear problem statement, implementation rationale, tests, limitations, dependency/license notices and applicable research IDs. Avoid copying third-party code until licensing is reviewed.
4. Run `python tools/check_project.py` and `python tools/verify_handoff.py` locally. Record actual failures and blockers; do not fabricate firmware or hardware results.
5. Do not modify protected Totem, Taboo or Talisman without explicit artifact-and-operation owner authorization. Preserve the original reports, stable IDs, memory routes and existing historical evidence.
6. Never commit secrets, personal messages, identity keys, private admin data or signing keys. Do not flash, operate RF, deploy, format, modify eFuses or publish without separate authorization.

Contributors should confirm they have the right to submit their changes under the selected project software license. Do not imply a copyright assignment or contributor license agreement that has not actually been adopted. Private forks and experiments are permitted by the applicable license; upstream contribution is encouraged, not a condition of GPL rights. Maintainers may decline changes inconsistent with the product or verified safety boundaries.
