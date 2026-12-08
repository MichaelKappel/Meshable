# Public page route and deployment verification proof

## Implemented contract

Meshable source and portal v0.1.113. The owner reported the published predecessor's `/docs/` returned JSON not_found, while `/docs/messaging` and `/tools/file-check` worked. The canonical router matched `/docs` exactly. Physical `docs/` might cause Apache DirectorySlash; this was not observed independently. A single trailing slash is now accepted only on enumerated public page routes, including offline handbook, documentation chapters and tool pages. GET and HEAD preserve exact page content and headers; POST remains 405. Unknown paths, repeated slashes, private file paths, static paths, API paths and admin boundaries are not broadened. No Apache configuration is changed or certified.

The deployment verifier checks both route forms against the same exact local response. It permits only a single 301/302/307/308 from a known non-root page to its exact same-origin slash form with the original build query, and rejects unrelated redirects and wrong alias content. Existing identity, public API and locked release checks remain. The status page, deployment guide, root README and package identity are updated; one shared version is maintained. Firmware algorithms and peripheral behavior unchanged; version identifiers advance, making older build receipts inapplicable to this source.

## Validation

Fresh Clang Release host regression: 59/59 CTest cases passed, simulator and wire inspector checks, seven manual workflows, 26 tour/lesson checkpoint comparisons, 64 website Python tests, 114 tooling Python tests, seven JavaScript suites and public handoff checks passed. Loopback tests cover exact GET/HEAD aliases, method rejection, disallowed paths, simulated directory redirect, unrelated redirect rejection and wrong alias content. The remaining compiler/sanitizer/coverage profiles, browser, fuzz, genuine native SDK and physical tests were not rerun for this revision. Prior fuzz and host evidence is retained separately. Prior exact test-only [host verification addendum](v112-host-verification-addendum.txt) belongs to the predecessor and is not target evidence. Published predecessor [commit a294110](https://github.com/MichaelKappel/Meshable/commit/a29411010c8db532b05515ddf1157f8e84cd9b84bfa0ca02c668ea25ef54e4fc); [CI run](https://github.com/MichaelKappel/Meshable/actions/runs/47968836942) privacy failed in two seconds (owner screenshot); GitHub API returned an empty step list and unavailable job log, so the underlying failure is undetermined. No arbitrary change to CI gate.

## Remaining work

Verify the deployed site after owner update, actual host access rules with harmless fixtures, and genuine CI/SDK evidence. G0/G1 open, installer locked; no flashing, public firmware release, or device access. No external deployment or push performed. Third-party rights review and full semantic source adjudication remain incomplete.

Back: [durable memory](../../../.uai/long-term-memory.uai).
