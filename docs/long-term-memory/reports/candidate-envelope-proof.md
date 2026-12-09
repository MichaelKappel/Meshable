# Compile-candidate envelope proof

Unpublished Meshable source/diagnostic and website 0.1.142. This is a source checkpoint, not firmware or flash authority.

## Implemented contract

Native build inspection, receipt/staging and private raw/ZIP intake now share a bounded unsigned ESP32-S3 envelope parser checking segment extents, zero padding, XOR checksum, optional appended SHA-256 and exact EOF. Browser preflight checks the same image structure and partition layout; it does not recompute partition MD5, which the private server checks when present. Synthetic rehashed malformed files are rejected. No actual SDK, executable-code, secure-boot, physical or release proof.

The old 24-byte header-only fixtures were replaced with explicitly synthetic structurally valid envelopes, not executable code. Python uses the existing shared domain boundary; the browser has a bounded independent implementation and honest MD5 limitation (Web Crypto does not provide MD5). Both allow absence of the optional appended image digest; outer SHA-256 remains required. The profile intentionally excludes signed/trailing formats and does not validate entry point, segment memory map, actual silicon revision, bootloader behavior, flash parameters against physical hardware or authenticity. Real SDK compatibility requires pinned image-info comparison. Browser JSON parsing is not duplicate-key enforcement; the private server rejects duplicate JSON keys and is authoritative. Existing invalid stored candidates fail revalidation, not automatic deletion or migration. No release promotion path or USB access was added.

Reference: [Espressif ESP32-S3 image format](https://docs.espressif.com/projects/esptool/en/latest/esp32s3/advanced-topics/firmware-image-format.html), header/segment/footer specification; [pinned ESP-IDF partition tables](https://docs.espressif.com/projects/esp-idf/en/v5.5.6/esp32s3/api-guides/partition-tables.html). Reviewed public documentation, not a local pinned SDK run. No vendor code copied.

## Owner amendment

Owner expressly authorized extending Totem with deep work, quality and largest feasible connected chunks toward safe website flashing. Exact predecessor anchor is preserved as a byte prefix; Taboo and Talisman unchanged. Prior Totem SHA-256: 858eb84318559f441a83aabea9ad9b39e5b6aa9579c887c4f3414cfaf28486f5; amended SHA-256: e7b5b2b5bfb00c47d77376930b1b72fd121079012dce7be523732cb432677122. No policy loosening, profile or role change.

## Validation

Tooling 122/122 passed after replacing a previously malformed repeat-comparison mutation with a valid different image; initial structural handoff check found a missing new proof backlink, corrected. Fresh GCC and Clang Release each passed 59/59 CTest (118 executions); 22 executable manual examples, six screens and 40 guided checkpoints passed on GCC Release. Portal 94/94 and seven JavaScript suites passed; exact loopback website identity and locked release API passed. Initial GCC run failed one stale diagnostic version assertion; corrected and reran all 59. Native preflight blocked by missing IDF_PATH/idf.py; pinned SDK lookup failed DNS. Real Chromium navigation blocked by administrator policy. ASan/UBSan, coverage, seeded fuzzers, TSan and independent fixture oracles were not rerun in this round; predecessor results are historical. No genuine target compilation, physical acceptance, remote identity recheck or comprehensive startup/research semantic and rights review.

See [execution evidence](evidence/README.md#exact-log-inventory). Local admin tests rehash malformed image/partition inputs and submit both raw and ZIP formats; no rejected files retained. Browser JS tests exercise matching-hash malformed header/segments/padding/checksum/digest/tail and partition mismatch. Tool tests check all truncated prefixes and optional digest path. No device action or new native receipt.

## Next gate

G0 remains blocked. Acquire exact ESP-IDF 5.5.6 on authorized device-free build host; compile twice, compare receipts, inspect map/stack and pinned image-info. G1 exact hardware and recovery remains open. Do not turn structural checks into flash authorization. Advance actual external electrical and scheduler ownership and protocol/authenticated storage only with verified dependencies. No owner device flash requested.

Back: [durable memory ledger](../../../.uai/long-term-memory.uai).
