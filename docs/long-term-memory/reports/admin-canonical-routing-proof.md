# Canonical administration page routing — Meshable v0.1.165

## Implemented contract

Owner reported that the deployed v0.1.164 `/admin/` returns `admin_not_configured` while the canonical administration route has a setup page. Owner requires a redirect, not an error. Exact GET/HEAD aliases `/admin/` and `/admin/setup/` now return an empty 308 with a fixed same-origin relative Location and an intact valid query string, before any administration handler or setup side effect. Canonical HTTP safe navigation upgrades directly to the slash-free HTTPS URL. Existing HTTP credential, diagnostic token and mutation rejection remains. HTTPS mutations to aliases are not redirected; malformed query strings are rejected. No generic slash normalization of admin API, download, delegated diagnostic access or doubled-slash routes. Public docs aliases remain unchanged to avoid Apache directory loops. Existing owner authentication and single-use diagnostic rotation remain separate.

Owner-returned v164 diagnostic JSON reported all ten local checks true and matching loaded/disk/source generation, complete project layout, root hosting overlay, Linux x86_64, unprivileged Python 3.13.18, Git/Bash/GCC/G++/Make on PATH, no CMake/Ninja/IDF/Xtensa on PATH, approximately 1,408,852 MiB filesystem free, CPU and address-space limits unlimited. This is owner-provided in-process evidence, not independent TLS, quota, worker lifetime, SDK or hardware proof. No credential or token retained. The one-time URL is intended for owner-authorized sharing and only limited diagnostic access; no broader owner authority.

## Next work

Owner deploys and tests both slash variants, configured or unconfigured, and confirms fresh one-time diagnostics and replay denial. Same-site Flash First remains priority: active hosting subprocess and fixed HTTPS checks, host permission, quotas and private worker isolation before installing a pinned SDK. No actual SDK acquisition, native build, publication, deployment or flashing in this round.

[Durable ledger](../../../.uai/long-term-memory.uai).
