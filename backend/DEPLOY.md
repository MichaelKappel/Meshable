# Spaceship deployment — development preview

The application is a dependency-free Python WSGI app, intended to be mounted at `/` on `meshable.org`. Operator reports domain registration and an earlier working legacy site at `mesh.builttoresist.com`; Operator subsequently reported using the new installer at meshable.org; live version, TLS and configuration are not independently verified. Version 0.1.139 is a local preview. Before updating, preserve your working application files and settings privately. Confirm the hosting plan supports Python WSGI/Passenger and Python 3.10 or later. If it uses a different WSGI entry mechanism, follow the hosting panel instructions.

1. Add meshable.org as a domain in Spaceship, assign the correct DNS records using the hosting panel, and verify HTTPS for the apex domain before deploying. Do not change nameservers or DNS blindly. Keep the working legacy site intact until the new site passes smoke checks.
2. For a website-only ZIP, extract into the Passenger application root. In the unified project, that root is `backend/`. Prefer the domain document root to be `backend/public/`; if the hosting provider uses another root, enforce equivalent host-level access controls before storing any private material. Do not expose source, reports, configuration, logs, or build files as static content. A public GitHub repository does not authorize direct serving of the working tree.
3. In the hosting Python application configuration, select the application directory, root URL `/`, startup file `passenger_wsgi.py` and callable `application` where these options are available. Use the hosting-managed Python environment; no third-party requirements for this milestone.
4. Restart via the hosting panel. Verify `/`, `/install`, `/recovery`, `/releases`, `/tools/file-check`, `/tools/flash-plan`, `/static/flash-plan.js`, `/static/site.css`, `/static/installer.js`, `/static/file-check.js`, `/api/v1/devices`, `/api/v1/releases`, `/api/v1/status` and `/health/ready` over HTTPS. Confirm direct access to source files is blocked. The status API must return `portal_version: 0.1.139` and `kind: development-preview` (JSON strings). The status API also returns documented_source_version: 0.1.139; this is documentation identity, not a firmware release. Verify `/docs`, `/docs/`, `/docs/messaging/`, `/tools/file-check/`, `/learn`, `/status`, `/contribute`, `/disclaimer`, `/terms` and `/privacy`. Known public page routes accept a single trailing slash; the live verifier allows only an exact same-origin page-to-slash redirect with the original build query. All other redirects fail verification. This is not an Apache access-control mechanism. The deployment checker compares exact rendered public pages and deterministic API content as well as static assets. Hosting-injected HTML changes must be investigated rather than ignored. Terms and privacy are explicitly drafts; review legal terms and actual hosting practices before adopting. The release API must return an empty list and `flashing_enabled: false`.
5. In `/install`, select LR1121, complete the checklist, confirm the button stays disabled, switch to Other and confirm variant is reset. Confirm no file input exists on `/install`, and the firmware version selector is disabled with no published releases. Wait for confirmed empty catalog after selecting LR1121; click Refresh releases and confirm the message returns. In a network failure the installer must report that verification failed, not claim the catalog is empty. Open `/tools/file-check` separately. Choose a harmless local test file containing exactly `abc` (three bytes, no newline); expected SHA-256 `ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad`. Confirm the match message is not a compatibility claim; the utility has no flash button. Do not upload a private backup. If update fails, restore previous working files and restart.
6. Use `python run.py` only for local loopback development, not public hosting.

The public preview has no database writes; the optional single-owner admin stores private candidates outside the application. MySQL configuration is intentionally deferred until persistent data is implemented; do not provide or upload MySQL credentials for this version. No firmware is included. Do not attempt flashing.

## HTTP 500 troubleshooting
The entry point adds its own directory to the import path. A supplied host log for the new domain showed a generated Passenger loader recursively loading passenger_wsgi.py itself. Replace the entire startup file with the packaged entry point after creating the Python app; never use a generated loader that imports itself. The user subsequently reported accessing the installer, but the exact deployed fix is unverified. Confirm `app/` and `passenger_wsgi.py` are siblings in the selected private application root and the callable is `application`. Restart via cPanel; if 500 persists, capture the redacted Passenger/stderr traceback from the hosting panel. Never share passwords, tokens or full environment dumps. Keep the complete working tree outside direct HTTP serving; the website-only package is sufficient to update Passenger.

## Domain cutover and rollback
Deploy the Meshable website ZIP only, preferably in a separate private Python application directory (e.g. `meshable-app`) with the existing startup/callable settings and root URL `/`. Confirm availability on the hosting plan. Keep the old application and DNS intact during validation. Use the status endpoint on the new domain, check all routes and private file denial, and verify the installer remains locked. Only after operator approval and successful HTTPS checks, optionally configure a path-preserving permanent redirect from the legacy hostname in the hosting layer, not the Python app. Verify query strings and paths, avoid loops, retain the old host TLS certificate, and keep a reversible configuration backup. If validation fails, do not redirect; restore the previous configuration if changed. `www.meshable.org` is optional and must be separately configured and tested before redirecting. No live DNS or hosting changes are authorized by this package.

## Unified-root route and access checks

A real `docs/` directory can cause Apache to append a slash before Passenger receives the request. Python WSGI is the route authority: the portal accepts both `/docs` and `/docs/`, as well as one trailing slash on every known public page route (including queries); no custom trailing-slash rewrite is needed when Passenger receives the request. This does not add static, API, admin, or filesystem routes. If a request still returns a directory listing, file, or Apache error instead of the intended page, inspect the actual document root and Passenger configuration rather than loosening access rules. Do not disable directory-slash handling globally. Preserve cPanel-generated directives.

Use harmless uniquely named fixtures to verify that direct HTTP GET/HEAD cannot disclose bytes in restricted locations; check ordinary, nested, case/encoded and alternate-host URLs. Remove the fixtures after testing. Do not use secrets or real private records as probes. Run the extracted website's `python verify_deployment.py --url https://meshable.org` to verify served identity and slash aliases; separately verify authorization at the actual web server. Local WSGI rejection does not establish Apache protection.

## Complete image-set preflight

Verify `/tools/flash-plan` loads, the verify button starts disabled, and the Permissions-Policy denies serial. This page reads only operator-selected local files and never sends data to the server. The three-file plan is a private compile-only record, not a release manifest. No binaries, build receipts or signing keys belong in the deploy ZIP. Official upstream links are separate sites; do not proxy or mirror their binaries without review.

## Password-protected admin deployment

Create a private directory **outside both the public document root and the Python application**. For the supplied verifier, upload only `admin.json` to that directory; keep the password text file offline. On POSIX set the directory mode to 700 and the verifier mode to 600. Alternatively use `python setup_admin.py` as described in START-HERE.md to create new credentials. Set the Python application's environment variable `MESHABLE_ADMIN_DIR` to the absolute directory path. Restart the WSGI app. Confirm HTTPS and that the hosting web server passes the HTTP Authorization header to WSGI; Basic authentication requires it. Configure host-level rate limits and a maximum request body of 17 MiB, request timeout and private disk quota. Local HTTP is permitted only on loopback. No forwarded-proto header is trusted by the application; the managed WSGI server must correctly set `wsgi.url_scheme` to `https` for HTTPS requests.

Visit `/admin`, authenticate as `admin`, and select the compile-only `flash-plan.json` and three named `.bin` files. A successful upload stores an authenticated-download-only ZIP in the private directory. The app validates plan fields, offsets, bounds, SHA-256, ESP32-S3 header and partition geometry. It cannot attest provenance, sign, promote or flash a release. Max eight candidate bundles. No deletion API; delete old bundles privately while the app is stopped. An interrupted upload can leave `.upload-lock`; inspect staging files and clear the lock only with the app stopped. Replacing credentials requires a new verifier and restart; Basic auth can cache until browser session closes. Do not use admin credentials over public HTTP. Test unauthenticated routes, direct candidate/config paths, wrong password, cross-origin POST, and that `/api/v1/releases` remains empty and locked. Public site remains free of secrets, source, private files and actual firmware.

## Optional signed candidate review

The admin Inspect button revalidates the stored ZIP and displays its exact SHA-256, plan and offsets. Downloads repeat bundle validation. No approved release is created. The separate review is optional; the base upload/download works without OpenSSL. The existing admin verifier and password remain compatible.

For the optional review workflow, use a maintained OpenSSL 3.x CLI with Ed25519 support on the offline review computer and hosting server (tested locally with OpenSSL 3.5.5). The host must provide a trusted `openssl` executable on the application's PATH; no shell is invoked. Do not install a signing key on the website. In an empty private directory on the offline computer, create a distinct encrypted review key, **not** a production release signing key. Restrict its permissions and retain the passphrase offline. Do not overwrite existing keys.

```sh
umask 077
openssl genpkey -algorithm ED25519 -aes-256-cbc -out review-private.pem
openssl pkey -in review-private.pem -pubout -outform DER -out review-public.der
```

Copy only the 44-byte `review-public.der` to the private `MESHABLE_ADMIN_DIR` with mode 600; confirm its SHA-256 through a separate trusted channel. Stop the application for key changes and archive prior reviews privately. The site does not generate, import or store private signing keys. Review attachments are write-once; no overwrite API. A replaced key or altered bundle invalidates an existing signature. A valid signature means only that the exact ZIP was signed by the configured review key. It does not prove compiler provenance, safety, permission to flash, release approval, key freshness, or rollback resistance.

Download a candidate via the authenticated admin page. Run the following commands from the offline computer, with the website's `review_candidate.py` and its `app/` directory available; substitute absolute paths. Inspect the ZIP and the generated payload before signing. Output files must be new.

```sh
python review_candidate.py prepare candidate.zip review-payload.json
openssl pkeyutl -sign -rawin -inkey review-private.pem -in review-payload.json -out review-signature.bin
python review_candidate.py seal candidate.zip review-signature.bin review-public.der review.json
python review_candidate.py verify candidate.zip review.json review-public.der
```

Choose Inspect beside the matching candidate in `/admin`, select `review.json` and attach. A missing key, failed verifier, changed ZIP or bad signature never produces a valid review. Use only the original downloaded ZIP bytes, not a re-zipped archive. The review is private; deleting a candidate or review requires stopping the app and operator review of the corresponding files. No production signing or USB transport is included. Browser and host configuration still require independent operator verification.

## Prepared ZIP intake

The additional authenticated same-origin POST `/admin/api/bundles` accepts the exact private candidate ZIP from the build-host tool. The ZIP must be bounded, single-disk, uncompressed, contain exactly the expected four files and pass the same plan and image checks. The server preserves exact bytes; compare its SHA-256 with the build-host output. The existing eight-bundle limit applies. The review signature can now be generated offline before upload, provided the exact bytes are retained; attach the review separately. No new credentials or dependencies are needed for ordinary uploads. Never send the source tree, build receipt, compiler log or signing private key to this endpoint. No production promotion or serial access.

## Manual and support smoke checks

Check `/docs` and each chapter (`/docs/getting-started`, `/docs/messaging`, `/docs/controls`, `/docs/storage`, `/docs/developer`), `/devices`, `/support`, `/contribute`, `/status`, `/disclaimer`, `/terms`, `/privacy` and `/static/manual.js`. Check keyboard navigation, skip link, chapter search (inbox, backup, SDK, no match, clear), mobile layout, print layout and no-JavaScript chapter access. Verify the project version matches CMake and the complete ZIP. Terms and privacy are drafts until operator/legal review. Do not expose private application source.

### Capability registry and local support builder
Verify `/api/v1/capabilities` uses the shared project version and `flashing_enabled: false`; compare every evidence row in `/status` with the API, and confirm the suggested tasks in `/contribute` link to those rows. On `/support#report-builder` test incomplete fields, review, preview, changing a field (invalidates review and clears preview), clear, and no-JavaScript template fallback. Use synthetic values only. Confirm no report request is sent to the server and that the GitHub link contains no entered data. Check the scrollable status table with keyboard and small screens. Do not publish real reports during smoke tests.

Check the developer manual's compile contribution runbook and status/contributor links. The repository-root workflow is not part of the deployable WSGI tree. No CI dispatch, upload or firmware release occurs through the website.

## Draft continuity documentation smoke check

Verify `/docs/messaging#pause-draft`, the matching support-center FAQ, current `/status` change history and `/api/v1/capabilities`. The simulator-only instructions must distinguish paused unsent RAM data from a saved SD workspace. Review the full executable manual via `python tools/check_manual_examples.py /path/to/compiled/meshable_pager_simulator` in the firmware source checkout; the website deployment has no simulator binaries.

## Exact deployment version and fingerprint check

Every website-only archive includes `DEPLOYMENT-ID.txt` and `verify_deployment.py`. The fingerprint binds the exact deployable file inventory (app code, templates, scripts, styles and entry points, plus deployment documentation); it is not a signature or firmware release approval. From a freshly extracted local copy run `python verify_deployment.py`. It must report the same project version as the archive filename. Do not generate a new manifest on the live host. Upload the entire app tree, including the manifest, to the configured private Passenger directory; preserve the independent admin storage and back up the old application. Do not overlay arbitrary old files. Restart Passenger.

Open https://meshable.org/deployment and compare the full build fingerprint. Run `python verify_deployment.py --url https://meshable.org` from the freshly extracted local copy. This read-only check compares the version and build headers, status and deployment APIs, all rendered public page routes, every served CSS/JS asset's SHA-256 and the locked release catalog. A failure is a failed deployment check, even if the ZIP filename or the homepage looks correct. Investigate the domain mapping, app directory, stale workers, browser/CDN caches and incomplete uploads. Roll back if necessary; do not bless mixed files by regenerating the manifest. The checker is not a guarantee about all CDN nodes, TLS configuration or source authenticity.

The homepage includes a new product overview, six recorded simulator screens at `/tour`, and task/section navigation at `/docs`. Review mobile, desktop, keyboard navigation, and the installer lock after deployment.

## Offline field guide

Check `/docs/offline` and the download link on `/docs`. Save the HTML and open it with networking disabled; chapters, internal links, recorded practice and print styles must remain usable. The public deployment verifier compares its exact rendered bytes; the guide is not a firmware release.

### Browser-local deployment identity comparison

Open `/tools/deployment-check` after uploading. Select the extracted ZIP’s `DEPLOYMENT-ID.txt` or paste its JSON; paste the public `/api/v1/deployment` response or use the identity embedded in the currently served page. The tool recomputes the declared inventory fingerprint locally and compares the reported version/build and package-match flag. No upload or network request is performed by the tool. A reported match does not verify actual files or pages; run the unchanged local Python verifier against the hosted origin. Never regenerate a manifest on a mixed live deployment.
