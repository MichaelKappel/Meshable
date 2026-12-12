# Owner onboarding and canonical HTTPS navigation

## Implemented contract

Owner reported `/admin` displayed a setup page with a link to itself and HTTP build readiness did not upgrade. The unconfigured setup page now clearly states that owner authentication is not configured; gives a private File Manager/application setting procedure; and can locally generate an ASCII random 256-bit password, 128-bit salt and PBKDF2-SHA256 600000-iteration verifier using browser Web Crypto. It sends no credentials or requests, and does not create server files or grant authority. Store only the verifier outside the document root and application with existing private permissions, configure MESHABLE_ADMIN_DIR and restart. Existing Basic authentication remains unchanged. Configured setup shows the real sign-in link; unconfigured owner APIs remain denied. Deployment mismatch suppresses credential generation. Delegated diagnostic access remains read-only and distinct.

Canonical HTTP GET/HEAD navigation reaching WSGI redirects to HTTPS with fixed authority and path/query preservation. Insecure authenticated requests, admin diagnostic URLs and mutations are rejected, not replayed. Forwarded-proto client headers do not override the managed WSGI scheme. Loopback development and unknown hosts are not redirected by this policy. The portable Apache guard and hosting registration remain unchanged; upstream HTTP listeners that do not route to WSGI require the owner's hosting-managed HTTPS redirect. No live host, TLS, browser, SDK, worker or hardware acceptance claim. No installation, release or publication.

Verification details are in the outer verification report. [Durable ledger](../../../.uai/long-term-memory.uai).
