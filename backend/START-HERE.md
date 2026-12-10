# Meshable website — local or Spaceship hosting

This ZIP contains the complete Python WSGI website (no third-party Python dependencies). It is not the private firmware source or a firmware image.

## Run on your own computer

1. Extract this entire ZIP to a folder. Install Python 3.10 or later if necessary.
2. Open a terminal in that folder and run `python run.py` (on Windows, `py -3 run.py` also works if Python Launcher is installed).
3. Open http://127.0.0.1:8000/ in desktop Chrome or Edge. Keep the terminal open. Ctrl+C stops the local server. Localhost is appropriate for development; public hosting must use HTTPS.

## Install existing firmware using its original project

The Installer page links to the official LILYGO Flash Lab, MeshCore and Meshtastic flashers. They are separate sites requiring internet, USB permission, a compatible browser and the correct hardware variant. Verify the LR1121 marking and exact PCB, back up needed data and know the vendor recovery process before choosing an image. No third-party binaries are bundled or relabeled as Meshable.

## Meshable firmware status

No compiled, approved Meshable firmware or browser serial transport is included. The installer is locked. It does not ask for USB permission. The advanced local file check accepts a private `flash-plan.json` plus the three binary parts generated from a genuine native compile by the separately supplied private source tools. It checks sizes, ranges, headers and SHA-256 locally; it is not release authentication or a flash button. Never use compile-only probe artifacts as a production OS.

## Spaceship / cPanel

Read DEPLOY.md. Upload this website ZIP to the configured Passenger application directory (`backend/` for the unified project). Never put private material in a served document root. See DEPLOY.md for route and access verification. Keep the previous deployment for rollback. No hosting changes were performed on your behalf.

## Private firmware admin

The `/admin` page is password protected and disabled until configured. Use the separate owner password file and verifier provided privately, or generate a new pair:

```sh
python setup_admin.py /absolute/private/meshable-admin /absolute/private/meshable-admin-password.txt
```

Choose locations outside the application and public document root; the first directory must not exist yet. Set the environment variable `MESHABLE_ADMIN_DIR` to the absolute verifier directory, and restart. For local testing on Linux/macOS:

```sh
export MESHABLE_ADMIN_DIR=/absolute/private/meshable-admin
python run.py
```

Open http://127.0.0.1:8000/admin and use username `admin` with the generated password. On Windows use PowerShell `$env:MESHABLE_ADMIN_DIR = 'C:\private\meshable-admin'` and `py -3 run.py` (ensure private ACLs). The admin accepts the plan and exactly three compile-only binary files; validates them on the server; stores a private downloadable ZIP. It does not publish releases or enable device writes. On a hosted site use HTTPS and hosting-managed throttling, pass the Authorization header to WSGI, and allow request bodies up to 17 MiB. No password file belongs on the server or in the web ZIP.

## Inspect and optionally sign a candidate

Use Inspect next to a stored candidate to view the verified plan, exact ZIP hash and review status. The server rechecks ZIP contents before each download. For an independently signed compile-only review, follow DEPLOY.md's Optional signed candidate review section. It requires a trusted OpenSSL CLI on the offline review computer and host, plus a separately configured public key. The existing admin login is unchanged. This is not a release-promotion or flashing interface.

## One-file candidate upload

On your authorized SDK computer, use the **private source** (not this website ZIP): create a new empty private directory (mode 700 on POSIX), then run `python tools/prepare_native_candidate.py /absolute/private/candidate-work` from its source root. To reuse a matching existing build receipt, add `--evidence /absolute/private/native-evidence`. The tool builds (unless reusing evidence), verifies the receipt and stages one `meshable-candidate.zip`. Upload it under **Upload a prepared candidate ZIP** in `/admin`; compare the displayed SHA-256 with the build-host result. The ZIP is not a firmware image and cannot flash a device. The old four-file form still works. No private keys, logs or receipts are included in the ZIP.

## Website documentation maintenance
The owner deploys this tree from the public repository. The canonical files are exported from Meshable/backend. Check /docs, /status, /contribute, /disclaimer, /terms and /privacy after deployment; review draft legal pages and actual hosting privacy practices before adoption.

## Verify the deployed version, not just the filename

Run `python verify_deployment.py` from the extracted website folder. The version and full build fingerprint must match `DEPLOYMENT-ID.txt`. After deploying and restarting Passenger, open https://meshable.org/deployment and run `python verify_deployment.py --url https://meshable.org` from the unchanged local extracted folder. If the check fails, do not treat the site as updated. Check the correct app path, restart and cache configuration; see DEPLOY.md. Never regenerate the manifest on the live host to silence a mismatch.

## Share one read-only diagnostic report

For an authorized reader, the optional private `admin-access.txt` contains a 15-minute, single-use HTTPS URL. Follow the complete **One-time diagnostic access** section of DEPLOY.md first: private POSIX directory, hosting log-query redaction and rate limits are mandatory. Provision with `python setup_diagnostics.py /absolute/private/meshable-diagnostics`, configure the reviewed environment settings, and retrieve the current URL in your hosting file manager. The file rotates after redemption; use `--refresh-expired` when expired or `--rotate` to revoke. This is not an owner login: it only returns read-only smoke tests and optional public GitHub status. Never share permanent credentials. The native compile-only workflow and release gates are separate.
