# Security policy

Meshable OS is an intentionally public pre-alpha development project, not a production-secure firmware release. Native identity encryption, complete protocol integration, target compilation and physical acceptance remain outstanding. Treat diagnostic and simulator data as synthetic only.

Report suspected vulnerabilities privately to the repository owner through an approved private channel. Do not disclose credentials, keys, personal message contents, exploitable live endpoints or user state in public issues. Include affected version, environment, reproduction with synthetic data, expected behavior and possible impact. No public security reporting service or response-time commitment is assumed.

Do not test live installations or physical hardware without explicit authorization. The installer remains locked; no firmware should be represented as official until the applicable gates are closed. Keep private admin storage, environment files, signing keys and real SD state outside the checkout. A host test, candidate review or signature is not hardware approval.

The Linux PKI fixture diagnostic uses intentionally public deterministic identities. Never use fixture inputs as actual credentials or treat test sender labels as real peer identity. The receive-only fixture path has no production cryptographic or RF authority. [Fixture proof](docs/long-term-memory/reports/mt-pki-fixture-ingress-proof.md#implemented-contract).

The public fixture replay file is an unkeyed, append-only integrity log for trusted private host directories, not encrypted storage, peer authentication or anti-rollback. Never use real credentials or packets; valid-prefix truncation and older backups can bypass restart replay checks. [Replay proof](docs/long-term-memory/reports/persistent-pki-fixture-replay-proof.md#implemented-contract).

Optional one-use diagnostic URLs are narrowly scoped bearer credentials, not administrator sessions. Keep `admin-access.txt` and any `.access-*` temporary state outside every served root and checkout. They contain sensitive runtime data even though the scope is read-only. Host-level query/request-target log redaction, no caching, HTTPS and rate limits must be verified before enabling; the code cannot guarantee intermediary behavior. No actual token should enter evidence, source or permanent memory. Review DEPLOY.md. A recognized prefetch request is denied, but an ordinary GET from a scanner may still consume a link. Use owner rotation/revocation and disable the feature if protection is uncertain.
