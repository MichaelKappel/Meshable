# Private signed candidate review

[Durable ledger](../../../.uai/long-term-memory.uai)

## Implemented contracts

Portal 0.1.10 retains admin credentials and all prior upload/official flasher links. Inspect and download revalidate exact stored ZIP bytes: bounded regular file, no symlink, exactly four names, ZIP_STORED only, extent/CRC and existing plan/image/partition checks. Optional separate Ed25519 review envelope binds schema, compile-only purpose, ZIP SHA-256, ZIP byte count and target. Review key is a pinned external 44-byte DER public key per [RFC 8410](https://www.rfc-editor.org/rfc/rfc8410); [OpenSSL pkeyutl](https://docs.openssl.org/3.5/man1/openssl-pkeyutl/) verification uses fixed arguments, no shell, timeout, private temporary files. Tested OpenSSL 3.5.5, no Python crypto dependency. Offline tool prepares canonical payload, seals verified signature and rechecks it; key stays offline. Attach is authenticated and same-origin, write-once via hard link; failed verifier/key or byte mutation never reports valid. Review is not an approval, build provenance, release manifest or serial transport. No production key created. Public release API locked; serial permission denied. See [operator setup](../../../backend/DEPLOY.md#optional-signed-candidate-review).

## Validation

Local WSGI tests cover real ephemeral Ed25519 signing and verification, duplicate review, invalid purpose, same-origin/auth, ZIP corruption and changed bytes/key removal, locked catalog. No actual hosting or physical browser/USB test; target compile blocked. See [execution inventory](evidence/README.md#exact-log-inventory). Source is private. No firmware functionality change this round beyond version metadata; previous portable and SDK-stub components retained.
