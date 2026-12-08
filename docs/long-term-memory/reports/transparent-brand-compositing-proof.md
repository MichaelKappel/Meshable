# Transparent brand compositing

[Durable ledger](../../../.uai/long-term-memory.uai) · [Original branding proof](owner-brand-assets-proof.md#implemented-contract)

## Implemented contract

Owner requested the logo match the background using SVG or transparent PNG. The already generated transparent RGBA image is resized to 96, 32 and 16 pixels; the source alpha channel is retained and dark neutral connectors recolored light neutral to match the supplied dark hero. Invisible RGB cleared. Web PNG sizes 8416, 1788 and 742 bytes; hero unchanged at 85204 bytes. Remove CSS white tile and radius. Existing named asset allowlist, URL fingerprint, exact HTTP binary checks and offline guide retained. Actual RGBA IHDR verified; derivation checks transparent corner and nonempty opaque pixels. No large source image shipped. Header, footer and favicon remain consistent. No additional third-party rights claim.

The tiny 13×13 existing index map retains its geometry; code zero now returns the supplied underlying pixel, rather than white. 110 of 169 cells are transparent; the former black connector palette is light neutral. Payload unchanged: 85-byte nibble map + 12-byte palette = 97 bytes. No PNG decode, alpha buffer, heap, new framebuffer or additional display transaction; existing footer and strip schedule retained. Test exact composite fingerprint 0x97d81af1, surrounding background, arbitrary underlay, and end-to-end host SDK-double transfer. Hardware target size/timing not measured. The standalone PNG preview uses actual palette and alpha; display snapshot is host-only.

## Verification and limitations

See [execution inventory](evidence/README.md). This is the requested visual correction, not native bring-up. Native SDK and browser availability checked separately; no new public push, CI, deployment or physical operations. Full research semantic review incomplete.

Five fresh profiles 59/59 each (295/295), seven manual workflows and 26 recordings per profile, 59 portal tests, 112 tooling, seven JS, five local oracles, both 20000-run seeded fuzzers, four TSan checks passed. Host compiled lines 3425/3514; simulator 1057/1075. Initial sanitizer builds interrupted to increase build parallelism, resumed same fresh directories and passed; original logs retained. Native SDK absent, provider discrepancy persists, Git/live DNS failed and Chromium administrator blocked localhost. Exact canonical HTTP verification passed. No new publication/deployment/hardware.
