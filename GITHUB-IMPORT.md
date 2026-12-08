# Meshable v0.1.112 — root-layout GitHub review candidate

Owner direction for the root-layout restructuring (2026-12-07): one public GitHub repository rooted directly at the project, with canonical website in `backend/`, `.uai/` at root, and shareable project memory, research reports and sanitized evidence included for human and agent pickup. No redundant `Meshable/` or `Meshable-Web/` wrapper in the Git working tree. A separate website-only deployment export remains useful. This supersedes earlier private-repository and two-root GitHub import directions for the working tree; older evidence and legacy selected-source review format are historical/compatibility context, not authorization to recreate duplicate tracked trees. Exclude account-specific deployment records, credentials, private manuscripts, restricted third-party material, local state, SDK/build output and sensitive logs. Owner direction is not third-party rights clearance, automatic publication or live hosting permission. Review the public candidate and rights before pushing; no native/physical gate changes. Source and portal remain 0.1.112 for this infrastructure-only repack.

## Replace the working tree safely

Keep `.git` and a backup outside the repository. If a merge is in progress, abort it in GitHub Desktop before replacing files. Extract into a clean working tree without deleting Git metadata. Review incoming remote commits and reconcile any unique changes before merging. Do not force-push or assume deleting current files erases remote history.

The archive contains root `.uai/`, `backend/`, `docs/`, `firmware/`, `simulator/`, `tools/`, `.github/`, and the existing handoff intake placeholders. No duplicate website tree. The local packaging tool now generates the root ZIP and external SHA256SUMS.txt; default mode also generates a separate website ZIP.

## Review boundaries

The owner-supplied creative-method PDF is intentionally withheld; the original private archive retains its exact bytes. The engineering summary is included. Default public-root verification requires the original to remain absent. Explicit `--archival` verification requires its exact hash in an authorized separate archival copy. Third-party rights for original reports, embedded figures and historical evidence have not been independently cleared. Review those materials before making a public commit. The archive is a review candidate, not a verified release or a safe web document root. Do not extract into a served directory before verifying access controls. Local tooling and portal tests passed; no firmware compile, live deployment or remote merge was performed.

Read [AGENTS.md](AGENTS.md), [LICENSING.md](LICENSING.md) and [THIRD_PARTY_NOTICES.md](THIRD_PARTY_NOTICES.md). Project version stays 0.1.112. The protected anchors and firmware/website bytes are unchanged.
