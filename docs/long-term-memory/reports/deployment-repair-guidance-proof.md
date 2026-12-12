# Deployment repair guidance — Meshable v167

## Implemented contract

Owner reported a deployment identity mismatch after the v166 update and requested that the error name files needing removal. Retaining the retired public `backend/app/static/owner-setup.js` is a reproducible local cause, not a confirmed live finding. The deployment identity inspector now reports reviewed public project-relative names in separate missing, changed, unsafe and unexpected-retired categories. The reviewed canonical list is tested against the manifest. Unknown unexpected names are not exposed publicly; only the count is returned when inventory completes. Missing or unsafe entries may prevent full inventory. Root launcher and portable guard drift are reported separately from legitimate host overlays. No arbitrary server paths, file contents, credentials, raw exceptions or private directory inventory are returned. Review future public removals explicitly in the retired-name registry.

The detailed acceptance API, visible acceptance/setup panel, readiness error, delegated access identity error, owner-access identity error and authenticated build-host identity error carry repair guidance where the application can still execute. Existing fail-closed identity decisions, access scope, token lifecycle, release lock and hosting protections are unchanged. Back up and remove only confirmed obsolete public files in File Manager; restore missing or changed files from the verified ZIP, preserve private state and hosting directives, restart the worker. Never rewrite the expected manifest on the live host. If only the loaded worker disagrees, inspect worker identity and layout rather than deleting files. Missing executable or template files may prevent the application from starting, in which case the site cannot deliver this report.

## Validation

Targeted local tests: 38 passed, including the added mixed-inventory regression and all delegated diagnostic tests. The regression checks a known obsolete JS file, an unlisted file whose name must not escape, missing and changed assets, the actual WSGI diagnostic response, HTML rendering and acceptance recovery after restoration. Source archive checksums and CRC checked on intake. See outer verification for further completed checks. No new live report, provider quota or permission, SDK installation, genuine target build, physical test, deployment, publication or flashing. Same-host build worker remains gated on active host observations and reviewed hosting constraints.

[Durable ledger](../../../.uai/long-term-memory.uai).
