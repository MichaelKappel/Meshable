# Storage lease continuity and parser mutation proof

[Durable ledger](../../../.uai/long-term-memory.uai)

## Implemented contract

Both SdSettings::write and SdWorkspace::save now invalidate their exact two-slot observation when begin() fails, including a no-op save. The boolean interface cannot distinguish benign contention from uncertain media continuity. No write is attempted on failed begin; a later acquired save without a verified reload is rejected, with no replacement. This is deliberately conservative and may require a reload after ordinary contention. A reload is not physical identity proof, and callers must reconcile RAM changes before replacing them. Existing shared native uncertainty, format gates and schemas remain unchanged. No automatic retry or repair.

New required CTest storage_record_mutation_contract runs 4,000 fixed-seed synthetic mutation inputs, 768 exhaustive settings brightness/volume/flag values and one 255-valued mutation at each non-CRC workspace byte (5,083). Some mutations are CRC-repaired to exercise deeper parser validation, rather than all failing at checksums. Accepted settings and workspace records must re-encode byte-identically; rejected settings decoding preserves output. Workspace decode scratch may be partial on failure and remains caller-owned; this is not a live-state parser transaction. Separate Linux Clang libFuzzer target exercises same structured mutation harness with ASan and UBSan, bounded input size and run count; no user data or device. Private CI includes the storage-fuzz job. No raw FAT or native packet fuzzing yet. Test oracle is partial, not a proof of semantic validity or authenticity.

## Research and limits

R02-S018 and R08-S014 original spans revisited (A/B transaction and test hierarchy). The proposed CRC32C/64-bit/TLV format is not adopted; existing IEEE CRC32 and fixed records remain synthetic plaintext. The report's HIL/release stages do not grant physical or publication authority. No new primary-source, regulatory or figure review. No change in focused route counts. Comprehensive semantic audit unfinished.

## Validation

Incoming 40 outer checksums and both nested CRCs passed; supplied and packaged prompts byte-identical. Native and Arduino commands before and after changes blocked before compiler by missing SDK/CLI. Targeted Clang tests passed 3/3. First libFuzzer build linked successfully despite a linker diagnostic about .eh_frame_hdr; run 20,000 inputs with seed 1701, exit 0, no sanitizer/invariant report. Exact execution logs retained. Full profiles and fresh extraction status in outer verification and exact logs; no hardware, RF, format, deployment, signing or publication. Hosted CI unrun.

Final local verification: GCC Release, Clang Release, UBSan, ASan each 28/28 CTest. Final rebuilt fuzzer 20,000 runs exit 0; first run separately retained. Full clean Release and coverage consolidated profiles passed (each 28 CTest, 27 portal, 54 tooling, simulator, JavaScript and handoff). GCC unique instrumented production lines 1959/2023 (96.84%); no full repository, branch or target coverage claim. Workflow YAML/shell syntax passed; no hosted execution. Intermediate prompt equality check failed before standalone regeneration; corrected, exact failure retained. Fresh extraction is an outer-only verification step; see final report/log.
