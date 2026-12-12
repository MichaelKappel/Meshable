# Diagnostic redemption and deployment identity — Meshable v0.1.157

## Implemented contract

Owner reported successful root runtime file generation, then successful single-use diagnostic report after enabling review. The returned report had nine of ten checks true, release lock true, flashing false, and deployment_files_match false. It reported a running predecessor version but the current file fingerprint matched the v156 archive manifest, which has a newer source version. This is evidence of loaded/disk inconsistency, consistent with a stale worker or mixed deployment; the precise live cause is not independently established. The owner-provided saved deployment page also reported a mismatch. Do not persist any access URLs or tokens. Neither automatic rotation on the live host nor independent upstream logging review was demonstrated by the supplied report.

Owner explicitly requests no trailing newline requirement. The marker now accepts precisely the documented ASCII sentence, optionally followed by one LF or CRLF. Empty, altered, oversized, extra-line, BOM and NUL content still fails. Existing owner, file mode, regular file, no-follow, link count and bounded-read requirements remain. Explicit upstream review, HTTPS and protection probes remain required. No weakening of token generation, expiry, atomic redemption, replay denial, or release policy. Existing marker files remain compatible.

The read-only report now separately identifies the on-disk project version, whether the manifest matches disk, whether loaded version matches disk, and whether loaded identity equals the current observation. The ten smoke checks and failure gate remain unchanged. This helps distinguish stale loaded code from actual file drift without exposing paths or credentials. The public deployment API retains its existing schema. Root and backend Apache guards and application entry points are unchanged. No deployment, native compilation, hardware operation or release authority.

## Next acceptance

Keep one complete screened ZIP and the existing cPanel backend registration. Preserve hosting-managed directives and runtime files. Restart the existing Python app and verify the deployed version, fingerprint and complete report. Never rewrite a manifest on a mixed host. Verify actual live rotation and old-token denial using the owner's browser; return only redacted JSON, not access credentials. The exact remote CI privacy failure and native/physical acceptance remain outstanding. [Durable ledger](../../../.uai/long-term-memory.uai).
