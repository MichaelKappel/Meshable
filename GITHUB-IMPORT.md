# Import the complete repository into GitHub (private)

Target: https://github.com/MichaelKappel/Meshable. Create or verify a **private** repository before uploading. The supplied GitHub import archive contains the repository folder `Meshable/` and a separate `Meshable-Web/` website source tree. Import only the contents of `Meshable/` into the OS repository; do not import the sibling website tree or outer checksum file. Verify the outer SHA256SUMS.txt before importing. The full website source is already in `backend/`.

## New empty private repository

Extract the complete archive, including hidden files. From the `Meshable/` directory run the following locally only after verifying the target and privacy settings:

```sh
git init -b main
git add -A
git status --short
git ls-files .uai
git diff --cached --stat
git commit -m "Import Meshable OS v0.1.62 private development baseline"
git remote add origin https://github.com/MichaelKappel/Meshable.git
git push -u origin main
```

If the repository already has commits, clone it first, use a new import branch and review differences before merging. Do not force-push, overwrite existing history, or upload files through a web interface that silently drops hidden files. Git authentication stays with the operator; never paste tokens into the repository. Verify that `.uai/` and `backend/` are present after import. Use `.gitattributes` to preserve exact research bytes.

## Local checks

Run `python tools/verify_handoff.py` and `python tools/check_project.py` from the root. See [AGENTS.md](AGENTS.md) for the mandatory agent startup. The latest recursive prompt is included as `HANDOFF-PROMPT.md` and `.uai/next-recursive-prompt.uai`.

The root `LICENSE` is the full GNU GPL v3 text for the intended project-owned software licensing direction; read [LICENSING.md](LICENSING.md) and [THIRD_PARTY_NOTICES.md](THIRD_PARTY_NOTICES.md). Private engineering memory and third-party research remain subject to review before public publication. Do not change repository visibility or publish release binaries without separate owner authorization. The separate website tree is a preview, not authorization to deploy it. No physical hardware or RF operation is authorized.

Preserve the exact setup and update URL: https://uaix.org/en-us/tools/ai-memory-package-wizard/?memory=docs-folder&file-handoff=1&loops=1

Owner-required GitHub export: a single ZIP with `Meshable/` and `Meshable-Web/` directly at root, no nested archives. Retain integrated backend, hidden memory and unpacked verification evidence; the previous nested handoff layout is historical. No publication authority.
