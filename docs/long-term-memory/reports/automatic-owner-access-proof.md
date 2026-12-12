# Automatic owner access — Meshable v168

## Implemented contract

The owner reported that a clean redeployment removed the extra manual admin enablement state and requested that the step be removed. Owner login now depends on the automatically generated private owner file, not the delegated query-review marker. The owner URL stores the secret in a fragment, which ordinary HTTP access logs do not receive. The browser clears the fragment and sends an exact 64-character token via same-origin POST with a fixed operation header. Query-bearing owner links are rejected; recognized legacy private owner state is rotated after fresh proof. Existing TLS origin, exact deployment acceptance, private file permissions, pending-protection lock, proof-before-rotation, expiry, replay rejection, session lifetime and logout are retained. A delegated token cannot elevate. Delegated query-link sharing retains independent review, including the explicit disable setting, without preventing owner login. The general automatic access disable switch still applies. JavaScript is required; body and cookie log protections, upstream aliases and actual browser/host acceptance are not certified. No automatic deletion, SDK setup, native build or firmware release.

## Validation

All 38 diagnostic tests passed, including marker-free owner login, scope separation, replay, logout, legacy migration and recovery revocation. Node script contract passed. Broader portal invocation did not return a completed result; no full regression or live acceptance claim. See outer verification for actual final package checks.

[Durable ledger](../../../.uai/long-term-memory.uai).
