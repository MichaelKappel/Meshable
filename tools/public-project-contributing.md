# Contributing to Meshable

Welcome! Meshable is an intentional public community project. The first milestone is genuine ESP32-S3 compilation and a reviewed physical recovery/bring-up plan, not a flash-ready release.

## Pick a path

| Contributor | First useful task | Evidence to include |
| --- | --- | --- |
| Host tester | Run the simulator and reproduce a manual workflow | Source version, environment, synthetic commands and expected/actual result |
| Embedded developer | Inspect pinned SDK build prerequisites or run compile-only on an authorized device-free host | SDK version, first redacted error or reviewed receipt summary |
| Pager owner | Identify model/radio revision and volunteer | Model and revision only; no serial numbers or credentials |
| Website/documentation | Reproduce a tour/manual example, test keyboard/mobile navigation or version alignment | Page path, browser and source/build version |
| Security reviewer | Review a bounded contract or threat model using synthetic inputs | Minimal redacted finding via the reporting route below |

Start with the [recruitment issue](https://github.com/MichaelKappel/Meshable.org/issues/1), [project status](https://meshable.org/status) or [contributor hub](https://meshable.org/contribute). Discuss substantial changes before implementation. Fork or branch, keep changes focused, and open a pull request with rationale, tests, limitations and rights/dependency information.

## Check your change

Follow the [README](README.md) quick start. Run `python tools/check_public_source.py` from `Meshable/` on a selected-source checkout. In the complete engineering checkout, maintainers additionally use `python tools/check_project.py` and `python tools/verify_handoff.py`. Never claim a test passed unless it ran. If you lack the SDK or browser, record the blocker. Update the matching user manual, status, compatibility and version identity when behavior changes. The canonical website is `Meshable/backend/`; maintainers export `Meshable-Web/` and verify actual HTTP identity.

Before integrating a selected-source archive, review both trees against a clean local Git checkout using `python tools/review_public_overlay.py /absolute/checkout /absolute/review.zip --sha256 EXPECTED_SHA256` and the [native build readiness workshop](https://meshable.org/build-readiness). Retained tracked paths and history require independent rights and privacy review. Keep the path report private; no remote mutation occurs.

Do not post real keys, personal messages, private logs, device identifiers or signing material. Do not attach hardware, flash, format storage or operate RF as part of this pre-alpha contribution workflow. No automatic hosted CI or release publication is authorized. Report sensitive findings via [SECURITY.md](SECURITY.md), not a public issue. Use the [local support report builder](https://meshable.org/support#report-builder) for non-sensitive reproducible bugs.

By contributing, confirm you have the rights to submit your changes under the selected project software license; see [licensing scope](Meshable/LICENSING.md). No copyright assignment or CLA is implied. Upstream contributions are encouraged, not a restriction on lawful GPL forks. Respect the [code of conduct](Meshable/CODE_OF_CONDUCT.md).
