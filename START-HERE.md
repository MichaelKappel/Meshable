# Meshable — GitHub update package (OS v0.1.50 / Web v0.1.11)

This is a packaging-only redistribution of the verified private v0.1.50 development handoff, not a new firmware release. The two root directories are the independent import trees:

- `Meshable/`: all 631 OS repository files, including hidden `.uai/`, CI, full website source in `backend/`, original research, licensing, tests, and memory. Keep `backend/`: existing OS verification and website packaging depend on it.
- `Meshable-Web/`: all 31 standalone website files, identical to the existing v0.1.11 preview ZIP. No new site changes or deployment authorization.

The root original handoff ZIP is included intact to retain the exact original manifest, current verification and outer-only logs. Do not copy it, this readme, or the root checksum manifest into either Git repository. For this packaging layout use this readme rather than the older archive-layout example in `Meshable/GITHUB-IMPORT.md`. Every existing repository file is unchanged, including both recursive prompts.

## Import safely

Verify SHA256SUMS.txt in the extracted package (for example `sha256sum -c SHA256SUMS.txt`). Use separate existing checkouts, review local changes, copy the contents of each folder including hidden files without overwriting `.git`, and review the diff on a new development branch. Do not force push or automatically deploy. Check `git ls-files .uai` in the OS checkout. Confirm private visibility before any upload: the GitHub metadata lookup reported MichaelKappel/Meshable public, and MichaelKappel/Meshable-Web was not accessible (404). No remote changes made.

Existing host-test evidence is preserved, not rerun by this packaging operation. Native compilation, hosted CI, and physical acceptance remain unverified. Public installer remains locked. Run `python tools/verify_handoff.py` and `python tools/check_project.py` in the OS checkout for local verification. No credentials, device flashing, RF emission, or deployment authorized.

For the next actual development round follow `Meshable/HANDOFF-PROMPT.md`; retain the complete handoff evidence. Requested GitHub export layout: `Meshable/` and `Meshable-Web/` at the archive root.

Setup: https://uaix.org/en-us/tools/ai-memory-package-wizard/?memory=docs-folder&file-handoff=1&loops=1
